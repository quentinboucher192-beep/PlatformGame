// 2.121 (docs/TAS.md « Conseiller l'IA »): the advice understands more — a typo (never under 4 letters, never between two
// meanings, shown corrected), the forms of a word (sautez, glissé, jumped…), numbers in words and durations (« 12f »,
// « 100 ms », « 0,1 s »), the last press, speedrun jargon (DJ, tap, full hop, coyote…); negations, relative amounts, the
// same maneuver kept and orders really change what the tool tries (adviceVariations), an order it cannot play is said
// in orange and never sent; words learned on this computer (bounded, validated) are used by the parser; the bubble's help
// (« Voulais-tu dire… », « Apprendre ce mot ») and « Mots compris » fit at 1280 × 720 and 1920 × 1080, in French and in
// English, nothing over anything.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "game/tas/TasAdvice.h"
#include "game/tas/TasCurve.h"
#include "game/tas/TasProgress.h"
#include "game/tas/TasTraining.h"
#include "tests/TestFramework.h"
#include "tools/tas/Advice.h"
#include "tools/tas/Sim.h"
#include "tools/tas/Trajectory.h"
#include "ui/screens/AdminTas.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

// The powers the words can name; the triple jump is not in this level (understood, never sent).
const std::vector<TasAdvicePower> kPowers = {{"dash", {"Dash", "dash"}, true},
                                             {"wave", {"Onde énergétique", "Energy Wave", "wave"}, true},
                                             {"triple_jump", {"Triple saut", "Triple Jump"}, false}};

TasAdviceParse parse(const std::string& t, const std::vector<TasLearnedWord>& learned = {}, const std::vector<std::string>& asTyped = {}) {
    return tasParseAdvice(t, kPowers, {}, {}, learned, asTyped);
}

bool hasFix(const TasAdviceParse& r, const std::string& typed, const std::string& word) {
    for (const TasAdviceFix& f : r.fixes)
        if (f.typed == typed && f.word == word) return true;
    return false;
}
bool hasNote(const TasAdviceParse& r, const std::string& prefix) {
    for (const std::string& n : r.notes)
        if (n.rfind(prefix, 0) == 0) return true;
    return false;
}
bool hasChip(const std::vector<TasAdviceChip>& chips, const std::string& label) {
    for (const TasAdviceChip& c : chips)
        if (c.label == label) return true;
    return false;
}

const std::vector<std::pair<int8_t, std::string>> kKeys = {{static_cast<int8_t>(Action::Dash), "dash"}, {static_cast<int8_t>(Action::Wave), "wave"}};

}  // namespace

TEST_CASE("tas advice words: a typo is corrected when it can only mean one word; never under 4 letters, never between two meanings") {
    {
        const TasAdviceParse r = parse("essaie le doubel saut");
        CHECK(r.advice.jump == TasAdvice::Jump::Double && r.unknown.empty() && hasFix(r, "doubel", "double"));
    }
    {
        const TasAdviceParse r = parse("glisade plus tôt");
        CHECK(r.advice.slide && r.advice.when == TasAdvice::When::Earlier && hasFix(r, "glisade", "glissade") && r.unknown.empty());
        // The label shows the correction; a click keeps the word as typed (parsed again: not understood, never sent).
        const auto chips = tasAdviceChips(r.advice, r.unknown, "", kPowers, {}, r.fixes, r.notes);
        CHECK(hasChip(chips, "« glisade » → glissade"));
        const TasAdviceParse kept = parse("glisade plus tôt", {}, {"glisade"});
        CHECK(!kept.advice.slide && kept.fixes.empty() && kept.unknown == std::vector<std::string>{"glisade"});
    }
    {
        // Two letters for a word of 8 letters or more (« lngtemps »: one missing; « logntemps »: swapped).
        const TasAdviceParse r = parse("saut maintenu lngtmps");
        CHECK(r.advice.hold1 == TasAdvice::Hold::Long && hasFix(r, "lngtmps", "longtemps"));
        const TasAdviceParse en = parse("try a jupm, slidde before it");
        CHECK(en.advice.jump == TasAdvice::Jump::Single && en.advice.slide && hasFix(en, "jupm", "jump") && hasFix(en, "slidde", "slide"));
    }
    {
        // Under 4 letters: never (« sat », « jmp » stay as typed).
        const TasAdviceParse r = parse("sat jmp");
        CHECK(r.advice.jump == TasAdvice::Jump::Any && r.fixes.empty() && r.unknown.size() == 2u);
    }
    {
        // Between two meanings: never (« lats »: last or late; « sait »: saut or fait; « tart »: tard or part).
        for (const char* w : {"lats", "sait", "tart"}) {
            const TasAdviceParse r = parse(std::string("double saut ") + w);
            CHECK(r.fixes.empty() && r.unknown == std::vector<std::string>{w});
            if (!r.fixes.empty()) std::printf("  « %s » corrigé en « %s »\n", w, r.fixes[0].word.c_str());
        }
        // Common words never turned into the vocabulary (« sauf » is no « saut »).
        const TasAdviceParse sauf = parse("tout sauf un double saut");
        CHECK(sauf.fixes.empty() && sauf.advice.jump == TasAdvice::Jump::Double);
    }
    {
        // A word that existed already is never corrected (the enemies' and the arenas' words too).
        const TasAdviceParse r = parse("fais un saut acrobatique");
        CHECK(r.advice.jump == TasAdvice::Jump::Single && r.unknown == std::vector<std::string>{"acrobatique"} && r.fixes.empty());
    }
}

TEST_CASE("tas advice words: the forms of a word, numbers in words, durations in frames, ms or seconds, the last press") {
    CHECK(parse("sautez").advice.jump == TasAdvice::Jump::Single);
    CHECK(parse("sautant au dernier moment").advice.when == TasAdvice::When::Later);
    CHECK(parse("glissez puis sautez").advice.slide && parse("glissez puis sautez").advice.jump == TasAdvice::Jump::Single);
    CHECK(parse("glissé").advice.slide && parse("glissées").advice.slide);
    CHECK(parse("he jumped").advice.jump == TasAdvice::Jump::Single && parse("he jumped").unknown == std::vector<std::string>{"he"});
    CHECK(parse("slid then jumped").advice.slide && parse("sliding").advice.slide);
    CHECK(parse("tapped").advice.hold1 == TasAdvice::Hold::Short);
    CHECK(parse("dashing").advice.powers == std::vector<std::string>{"dash"});
    struct Case {
        const char* text;
        int frames;
    };
    for (const Case& c : {Case{"saut tenu 12 images", 12}, Case{"saut tenu douze images", 12}, Case{"saut tenu 12f", 12}, Case{"saut tenu 100 ms", 12}, Case{"saut tenu 100ms", 12},
                          Case{"saut tenu 0,1 s", 12}, Case{"jump held 0.25 s", 30}, Case{"saut tenu dix-sept images", 17}, Case{"jump held twelve frames", 12},
                          Case{"saut tenu une image", 1}, Case{"saut tenu 5 secondes", 120}, Case{"saut tenu 3 ms", 1}}) {
        const TasAdviceParse r = parse(c.text);
        CHECK(r.advice.hold1 == TasAdvice::Hold::Exact && r.advice.exact1 == c.frames && r.unknown.empty());
        if (r.advice.exact1 != c.frames || !r.unknown.empty()) std::printf("  « %s » : %d images (attendu %d), %zu mot(s) pas compris\n", c.text, r.advice.exact1, c.frames, r.unknown.size());
    }
    // « 12 images après »: a gap, never understood as a hold.
    CHECK(parse("deuxième appui 12 images après").advice.hold2 == TasAdvice::Hold::Any);
    // The last press: the second of a double jump, else the first; a third: never played (said in orange).
    const TasAdviceParse last = parse("double saut, court sur le dernier");
    CHECK(last.advice.jump == TasAdvice::Jump::Double && last.advice.hold2 == TasAdvice::Hold::Short && last.advice.hold1 == TasAdvice::Hold::Any);
    const TasAdviceParse lastEn = parse("double jump, long on the last");
    CHECK(lastEn.advice.hold2 == TasAdvice::Hold::Long);
    CHECK(parse("saut long sur le dernier").advice.hold1 == TasAdvice::Hold::Long);
    for (const char* t : {"troisième appui court", "3e appui court", "third press short"}) CHECK(hasNote(parse(t), "3e appui"));
}

TEST_CASE("tas advice words: synonyms and speedrun jargon, the powers of the level only") {
    for (const char* t : {"DJ", "2e saut", "deuxième saut", "air jump", "second jump", "double"}) {
        CHECK(parse(t).advice.jump == TasAdvice::Jump::Double);
        if (parse(t).advice.jump != TasAdvice::Jump::Double) std::printf("  « %s » : pas un double saut\n", t);
    }
    for (const char* t : {"tap", "petit saut", "short hop", "saut léger", "saut bref"}) {
        const TasAdviceParse r = parse(t);
        CHECK(r.advice.hold1 == TasAdvice::Hold::Short && r.advice.jump == TasAdvice::Jump::Single);
    }
    for (const char* t : {"full hop", "saut à fond", "grand saut", "jump max", "big jump"}) {
        const TasAdviceParse r = parse(t);
        CHECK(r.advice.hold1 == TasAdvice::Hold::Long && r.advice.jump == TasAdvice::Jump::Single);
    }
    for (const char* t : {"saute en avance", "jump early"}) CHECK(parse(t).advice.when == TasAdvice::When::Earlier);
    for (const char* t : {"saute en retard", "saute au dernier moment", "saut au bord", "coyote jump", "jump at the edge", "jump late"})
        CHECK(parse(t).advice.when == TasAdvice::When::Later);
    // The dash: the level's dash power; a power the level never gives: understood, said, never sent.
    CHECK(parse("dash pendant le saut").advice.powers == std::vector<std::string>{"dash"});
    const TasAdviceParse triple = parse("triple saut ici");
    CHECK(triple.advice.powers.empty() && hasNote(triple, "« Triple saut » : pas dans ce niveau") && triple.unknown.empty());
}

TEST_CASE("tas advice words: negations, relative amounts, the same maneuver kept, orders (and what cannot be played)") {
    // Negations, French and English.
    CHECK(parse("pas de glissade").advice.noSlide && parse("no slide").advice.noSlide && parse("ne glisse pas").advice.noSlide);
    CHECK(parse("sans glisser, saut long").advice.noSlide && parse("sans glisser, saut long").advice.hold1 == TasAdvice::Hold::Long);
    for (const char* t : {"sans dash", "n'utilise pas le dash", "don't use the dash", "without the dash", "jamais de dash", "ne fais jamais de dash"}) {
        const TasAdviceParse r = parse(t);
        CHECK(r.advice.noPowers == std::vector<std::string>{"dash"} && r.advice.powers.empty() && r.unknown.empty());
        if (r.advice.noPowers.empty() || !r.unknown.empty()) std::printf("  « %s » : %zu pouvoir(s) refusé(s), %zu pas compris\n", t, r.advice.noPowers.size(), r.unknown.size());
    }
    CHECK(parse("without the energy wave").advice.noPowers == std::vector<std::string>{"wave"});
    for (const char* t : {"jamais de double saut", "pas de double saut", "no double jump", "never double jump"}) CHECK(parse(t).advice.noDouble);
    for (const char* t : {"ne saute pas", "sans saut", "never jump", "don't jump"}) CHECK(parse(t).advice.jump == TasAdvice::Jump::None);
    // « pas longtemps » stays a short press (no negation of a step).
    CHECK(parse("saut pas longtemps").advice.hold1 == TasAdvice::Hold::Short && !parse("saut pas longtemps").advice.noSlide);
    // What contradicts itself: neither is sent, said in orange.
    const TasAdviceParse both = parse("glissade, pas de glissade");
    CHECK(!both.advice.slide && !both.advice.noSlide && hasNote(both, "Glissade et sans glissade"));
    const TasAdviceParse dd = parse("double saut, jamais de double saut");
    CHECK(dd.advice.jump == TasAdvice::Jump::Any && !dd.advice.noDouble && hasNote(dd, "Double saut et jamais de double saut"));
    // Relative amounts: from the best run's press at that spot.
    struct Shift {
        const char* text;
        TasAdvice::When when;
        int lo, hi;
    };
    for (const Shift& s : {Shift{"un peu plus tôt", TasAdvice::When::Earlier, 1, 4}, Shift{"beaucoup plus tard", TasAdvice::When::Later, 5, 20},
                           Shift{"3 images plus tôt", TasAdvice::When::Earlier, 3, 3}, Shift{"trois images plus tard", TasAdvice::When::Later, 3, 3},
                           Shift{"plus tôt de 2 images", TasAdvice::When::Earlier, 2, 2}, Shift{"slightly later", TasAdvice::When::Later, 1, 4},
                           Shift{"much earlier", TasAdvice::When::Earlier, 5, 20}, Shift{"earlier by 3 frames", TasAdvice::When::Earlier, 3, 3},
                           Shift{"100 ms plus tard", TasAdvice::When::Later, 12, 12}, Shift{"a bit earlier", TasAdvice::When::Earlier, 1, 4},
                           Shift{"un petit peu plus tard", TasAdvice::When::Later, 1, 4}, Shift{"plus tôt", TasAdvice::When::Earlier, 0, 0}}) {
        const TasAdviceParse r = parse(s.text);
        CHECK(r.advice.when == s.when && r.advice.shiftLo == s.lo && r.advice.shiftHi == s.hi && r.unknown.empty());
        if (r.advice.shiftLo != s.lo || r.advice.shiftHi != s.hi || !r.unknown.empty())
            std::printf("  « %s » : %d à %d (attendu %d à %d), %zu pas compris\n", s.text, r.advice.shiftLo, r.advice.shiftHi, s.lo, s.hi, r.unknown.size());
    }
    // « un peu » alone (no « plus tôt »): a short press, as before.
    CHECK(parse("saut un peu").advice.hold1 == TasAdvice::Hold::Short && parse("saut un peu").advice.shiftHi == 0);
    // The same maneuver kept, a shift on it.
    const TasAdviceParse keep = parse("garde le même saut, 3 images plus tôt");
    CHECK(keep.advice.keep && keep.advice.jump == TasAdvice::Jump::Any && keep.advice.shiftLo == 3 && keep.unknown.empty());
    CHECK(parse("keep the same jump, slightly later").advice.keep);
    // Orders.
    const TasAdviceParse sd = parse("glissade puis double saut");
    CHECK(sd.advice.slide && sd.advice.jump == TasAdvice::Jump::Double && sd.advice.order == std::vector<std::string>({"slide", "jump"}) && sd.notes.empty());
    const TasAdviceParse during = parse("dash pendant le saut");
    CHECK(during.advice.order == std::vector<std::string>({"jump", "power"}) && during.advice.during && during.advice.powers == std::vector<std::string>{"dash"});
    const TasAdviceParse after = parse("dash après le saut");
    CHECK(after.advice.order == std::vector<std::string>({"jump", "power"}) && !after.advice.during);
    const TasAdviceParse before = parse("dash avant le saut");
    CHECK(before.advice.order == std::vector<std::string>({"power", "jump"}));
    const TasAdviceParse then = parse("double jump, then dash");
    CHECK(then.advice.order == std::vector<std::string>({"double", "power"}));
    const TasAdviceParse slideFirst = parse("slide before the double jump");
    CHECK(slideFirst.advice.order == std::vector<std::string>({"slide", "jump"}));
    // What cannot be played: said in orange, never sent.
    const TasAdviceParse air = parse("double saut puis glissade");
    CHECK(air.advice.order.empty() && hasNote(air, "Ordre impossible : la glissade se fait au sol, avant le saut"));
    const TasAdviceParse two = parse("dash puis onde");
    CHECK(two.advice.order.empty() && hasNote(two, "Ordre impossible : un seul pouvoir par essai"));
    const TasAdviceParse notPower = parse("glissade pendant le saut");
    CHECK(notPower.advice.order.empty() && hasNote(notPower, "Ordre impossible : « pendant »"));
    // The labels.
    TasAdvice a = parse("garde le même saut, pas de glissade, jamais de double saut, sans dash, 3 images plus tôt").advice;
    auto chips = tasAdviceChips(a, {}, "", kPowers);
    CHECK(hasChip(chips, "Sans glissade") && hasChip(chips, "Jamais de double saut") && hasChip(chips, "Sans pouvoir : Dash") && hasChip(chips, "Saut 3 images plus tôt"));
    CHECK(hasChip(chips, "Même saut que la meilleure course") && hasChip(chips, "Saut : comme la meilleure course"));
    CHECK(hasChip(tasAdviceChips(sd.advice, {}, "", kPowers), "Ordre : glissade → double saut"));
    CHECK(hasChip(tasAdviceChips(during.advice, {}, "", kPowers), "Ordre : Dash pendant le saut"));
    CHECK(hasChip(tasAdviceChips(parse("un peu plus tard").advice, {}, "", kPowers), "Saut 1 à 4 images plus tard"));
    // A click takes a negation, an order away; a slide clicked away takes its order with it.
    std::vector<std::string> none;
    for (const TasAdviceChip& c : chips)
        if (c.kind == TasAdviceChip::Kind::NoSlide) tasAdviceCycle(a, none, c);
    CHECK(!a.noSlide);
    TasAdvice o = sd.advice;
    for (const TasAdviceChip& c : tasAdviceChips(o, {}, "", kPowers))
        if (c.kind == TasAdviceChip::Kind::Slide) tasAdviceCycle(o, none, c);
    CHECK(!o.slide && o.order.empty());
    // The examples of the user's request, French and English.
    {
        const TasAdviceParse r = parse("Garde le même saut mais un peu plus tôt, sans dash, puis pas de glissade");
        CHECK(r.advice.keep && r.advice.shiftLo == 1 && r.advice.shiftHi == 4 && r.advice.noPowers == std::vector<std::string>{"dash"} && r.advice.noSlide && r.unknown.empty());
        const TasAdviceParse e = parse("short hop, then air dash... no wait, just dash during the jump");
        CHECK(e.advice.powers == std::vector<std::string>{"dash"});
    }
}

TEST_CASE("tas advice words: the new fields go through the file and back; old files load; nothing out of bounds is read") {
    TasAdvice a = parse("garde le même saut, glissade puis saut, un peu plus tôt, jamais de double saut, sans dash").advice;
    a.id = 7;
    a.x0 = 100, a.y0 = 200, a.x1 = 300, a.y1 = 400;
    CHECK(a.keep && a.noDouble && a.shiftHi == 4 && a.order.size() == 2u);
    const auto back = TasAdvice::fromJson(a.toJson());
    CHECK(back.has_value());
    if (back) {
        CHECK(back->keep && back->noDouble && back->noPowers == a.noPowers && back->shiftLo == 1 && back->shiftHi == 4 && back->order == a.order && !back->during);
        CHECK(back->slide && back->when == TasAdvice::When::Earlier);
    }
    // An advice of 2.104 (none of the new fields): read as before.
    const Json old = Json::parse(R"({"id": 1, "kind": "trajectory", "rect": [4560, 640, 4900, 860], "section": 3, "jump": "double", "hold1": "long", "hold2": "short",
                                     "slide": false, "when": "any", "powers": ["dash"], "minutes": 10, "text": "essaie le double saut"})");
    const auto o = TasAdvice::fromJson(old);
    CHECK(o && !o->keep && !o->noSlide && o->order.empty() && o->shiftHi == 0 && o->powers == std::vector<std::string>{"dash"});
    // Out of bounds: refused.
    for (const char* bad : {R"({"shift": [0, 3]})", R"({"shift": [5, 2]})", R"({"shift": [1, 999]})", R"({"shift": "3"})", R"({"order": ["slide", "fly"]})",
                            R"({"order": ["jump", "slide"]})", R"({"order": ["slide", "jump", "double", "power", "slide"]})", R"({"noPowers": ["../x"]})",
                            R"({"order": ["power", "jump"], "during": true})"}) {
        Json j = a.toJson();
        const Json extra = Json::parse(bad);
        for (const auto& [k, v] : extra.items()) j[k] = v;
        CHECK(!TasAdvice::fromJson(j));
        if (TasAdvice::fromJson(j)) std::printf("  accepté : %s\n", bad);
    }
    // A shift without « plus tôt / plus tard »: ignored (the press anywhere, as said).
    Json j = a.toJson();
    j["when"] = "any";
    const auto any = TasAdvice::fromJson(j);
    CHECK(any && any->shiftHi == 0);
}

TEST_CASE("tas advice words: negations, relative amounts, the same maneuver and orders really restrict the variations tried") {
    TasAdvice base;
    base.kind = TasAdvice::Kind::Trajectory;
    // Jump « any »: singles and doubles; « jamais de double saut »: singles only, fewer.
    const auto all = tas::adviceVariations(base, 1, 40, {}, 72);
    TasAdvice nd = base;
    nd.noDouble = true;
    const auto singles = tas::adviceVariations(nd, 1, 40, {}, 72);
    int doubles = 0;
    for (const auto& m : all) doubles += m.secondAt() >= 0 ? 1 : 0;
    CHECK(doubles > 0 && !singles.empty() && singles.size() < all.size());
    for (const auto& m : singles) CHECK(m.secondAt() < 0 && m.pressAt >= 0);
    // The best run's maneuver at the spot: a slide 10 frames before its press at 40, held 20, a dash 6 frames after the press.
    tas::Maneuver run;
    run.dir = 1, run.slideAt = 30, run.pressAt = 40, run.hold = 20, run.key = static_cast<int8_t>(Action::Dash), run.keyAt = 46, run.keyHold = 1, run.keyX = 1;
    // « garde le même saut »: exactly it (its slide, its press, its hold, its dash).
    TasAdvice keep = base;
    keep.keep = true;
    const auto same = tas::adviceVariations(keep, 1, 41, kKeys, 72, &run);
    CHECK(same.size() == 1u && same[0] == run);
    // ... « sans glissade »: never a slide; « sans dash »: never its key.
    TasAdvice keepNo = keep;
    keepNo.noSlide = true;
    keepNo.noPowers = {"dash"};
    const auto bare = tas::adviceVariations(keepNo, 1, 41, kKeys, 72, &run);
    CHECK(bare.size() == 1u && bare[0].slideAt < 0 && bare[0].key < 0 && bare[0].pressAt == 40 && bare[0].hold == 20);
    // « 3 images plus tôt »: exactly 3 frames before the best run's press there (its slide and dash moved with it).
    TasAdvice three = keep;
    three.when = TasAdvice::When::Earlier, three.shiftLo = three.shiftHi = 3;
    const auto t3 = tas::adviceVariations(three, 1, 41, kKeys, 72, &run);
    CHECK(t3.size() == 1u && t3[0].pressAt == 37 && t3[0].hold == 20 && t3[0].slideAt == 27 && t3[0].keyAt == 43);
    // « un peu plus tard »: 1 to 4 frames after it; « beaucoup plus tôt »: 5 to 20 before (any jump).
    TasAdvice bit = base;
    bit.when = TasAdvice::When::Later, bit.shiftLo = TasAdvice::kBitLo, bit.shiftHi = TasAdvice::kBitHi;
    const auto later = tas::adviceVariations(bit, 1, 41, {}, 72, &run);
    CHECK(!later.empty());
    for (const auto& m : later) CHECK(m.pressAt >= 41 && m.pressAt <= 44);
    TasAdvice lot = base;
    lot.when = TasAdvice::When::Earlier, lot.shiftLo = TasAdvice::kLotLo, lot.shiftHi = TasAdvice::kLotHi;
    const auto earlier = tas::adviceVariations(lot, 1, 41, {}, 72, &run);
    CHECK(!earlier.empty());
    for (const auto& m : earlier) CHECK(m.pressAt >= 20 && m.pressAt <= 35);
    // Without the best run's maneuver: from the takeoff there.
    const auto fromEvent = tas::adviceVariations(bit, 1, 30, {}, 72);
    for (const auto& m : fromEvent) CHECK(m.pressAt >= 31 && m.pressAt <= 34);
    // Orders: a power before the jump, during it, after the second press; a slide before the jump.
    TasAdvice pb = base;
    pb.jump = TasAdvice::Jump::Single, pb.powers = {"dash"}, pb.order = {"power", "jump"};
    const auto vb = tas::adviceVariations(pb, 1, 40, kKeys, 72);
    CHECK(!vb.empty());
    for (const auto& m : vb) CHECK(m.key >= 0 && m.keyAt < m.pressAt);
    TasAdvice pd = pb;
    pd.order = {"jump", "power"}, pd.during = true;
    const auto vd = tas::adviceVariations(pd, 1, 40, kKeys, 72);
    CHECK(!vd.empty());
    for (const auto& m : vd) CHECK(m.keyAt > m.pressAt && m.keyAt <= m.pressAt + std::min<int>(m.hold, 46) + 12);
    TasAdvice pa = pb;
    pa.jump = TasAdvice::Jump::Double, pa.order = {"double", "power"};
    const auto va = tas::adviceVariations(pa, 1, 40, kKeys, 72);
    CHECK(!va.empty());
    for (const auto& m : va) CHECK(m.secondAt() >= 0 && m.keyAt > m.secondAt());
    TasAdvice sj = base;
    sj.slide = true, sj.jump = TasAdvice::Jump::Double, sj.order = {"slide", "jump"};
    const auto vs = tas::adviceVariations(sj, 1, 40, {}, 72);
    CHECK(!vs.empty());
    for (const auto& m : vs) CHECK(m.slideAt >= 0 && m.slideAt < m.pressAt && m.secondAt() > m.pressAt);
    // A power refused among two asked: only the other one's key.
    TasAdvice two = base;
    two.jump = TasAdvice::Jump::Single, two.powers = {"dash", "wave"}, two.noPowers = {"wave"};
    for (const auto& m : tas::adviceVariations(two, 1, 40, kKeys, 72)) CHECK(m.key == static_cast<int8_t>(Action::Dash));
    // The parser and the tool agree: « glissade puis double saut, sans dash » from the words.
    const TasAdvice words = parse("glissade puis double saut, sans dash, un peu plus tard").advice;
    const auto vw = tas::adviceVariations(words, 1, 40, kKeys, 72, &run);
    CHECK(!vw.empty());
    for (const auto& m : vw) CHECK(m.slideAt >= 0 && m.slideAt < m.pressAt && m.secondAt() >= 0 && m.key < 0 && m.pressAt >= 41 && m.pressAt <= 44 && tas::adviceAllows(words, m, kKeys));
}

TEST_CASE("tas advice words: the best run's own maneuver at a spot, read from its inputs") {
    std::vector<InputFrame> run(120);
    const uint32_t right = tas::keyBit(Action::MoveRight), jump = tas::keyBit(Action::Jump), down = tas::keyBit(Action::MoveDown), dash = tas::keyBit(Action::Dash);
    for (auto& f : run) f.held = right;
    run[20].held |= down;                                    // a slide at 20 (on the ground)
    for (int k = 30; k < 42; ++k) run[static_cast<size_t>(k)].held |= jump;  // the press at 30, held 12
    for (int k = 50; k < 55; ++k) run[static_cast<size_t>(k)].held |= jump;  // the second at 50 (gap 8), held 5
    run[60].held |= dash;                                    // the dash at 60
    uint32_t prev = 0;
    for (auto& f : run) f.pressed = f.held & ~prev, f.released = prev & ~f.held, prev = f.held;
    std::vector<uint8_t> grounded(run.size() + 1, 0);
    for (size_t i = 0; i < 31; ++i) grounded[i] = 1;
    const tas::Maneuver m = tas::spotManeuver(run, grounded, 0, run.size(), 1);
    CHECK(m.slideAt == 20 && m.pressAt == 30 && m.hold == 12 && m.gap == 8 && m.hold2 == 5 && m.key == static_cast<int8_t>(Action::Dash) && m.keyAt == 60 && m.keyX == 1);
    // From a later start: what is left of it.
    const tas::Maneuver later = tas::spotManeuver(run, grounded, 45, run.size(), 1);
    CHECK(later.pressAt == 5 && later.hold == 5 && later.gap < 0 && later.slideAt < 0 && later.keyAt == 15);
}

TEST_CASE("tas advice words: words learned on this computer — bounded, validated, used by the parser; the words to add counted") {
    TasAdviceWords w;
    std::string why;
    CHECK(w.learn("Zoup", "slide", &why) && w.learned.size() == 1u && w.learned[0].word == "zoup");
    CHECK(!w.learn("glissade", "slide", &why) && !why.empty());  // already a word
    CHECK(!w.learn("a", "slide") && !w.learn("deux mots", "slide") && !w.learn(std::string(30, 'z'), "slide"));
    CHECK(!w.learn("blop", "nothing") && !w.learn("blop", "third") && !w.learn("blop", "power:../x"));
    CHECK(w.learn("zoom", "power:dash") && w.learn("hopla", "double"));
    // Used by the parser: « zoup » a slide, « zoom » the dash, « hopla » a double jump, « zoom » after « pendant ».
    const TasAdviceParse r = parse("zoup puis hopla, zoom pendant le saut", w.learned);
    CHECK(r.advice.slide && r.advice.jump == TasAdvice::Jump::Double && r.advice.powers == std::vector<std::string>{"dash"} && r.unknown.empty());
    // Bounded: 64 words at most; the file read again keeps only what is valid.
    for (int i = 0; i < 80; ++i) w.learn("mot" + std::to_string(i), "jump");
    CHECK(w.learned.size() == TasAdviceWords::kMaxLearned);
    Json j = w.toJson();
    j["learned"].push_back({{"word", "saut"}, {"means", "slide"}});  // a word of the vocabulary
    j["learned"].push_back({{"word", "x y"}, {"means", "slide"}});   // not a word
    j["learned"][0]["means"] = "rm -rf";                             // not a notion
    const TasAdviceWords back = TasAdviceWords::parse(j.dump());
    CHECK(back.learned.size() == TasAdviceWords::kMaxLearned - 1 && back.learned[0].word != "zoup");
    CHECK(TasAdviceWords::parse("{oops").learned.empty() && TasAdviceWords::parse(R"({"format": "other", "learned": [{"word": "zz", "means": "jump"}]})").learned.empty());
    // The words sent not understood: counted, the most frequent first, at most 24; a word learned leaves the list.
    TasAdviceWords c;
    for (int k = 0; k < 3; ++k) c.countOrange({"vite", "acrobatique"});
    c.countOrange({"vite", "Vite"});
    for (int i = 0; i < 40; ++i) c.countOrange({"rare" + std::to_string(i)});
    CHECK(c.orange.size() == TasAdviceWords::kMaxOrange && c.orange[0].first == "vite" && c.orange[0].second == 4 && c.orange[1].first == "acrobatique");
    CHECK(c.learn("acrobatique", "jump"));
    bool still = false;
    for (const auto& o : c.orange) still = still || o.first == "acrobatique";
    CHECK(!still);
    const TasAdviceWords cb = TasAdviceWords::parse(c.toJson().dump());
    CHECK(cb.orange == c.orange && cb.learned == c.learned);
    // « Voulais-tu dire… »: the closest words understood, three at most, the closest first.
    const auto s = tasAdviceSuggest("glisaed", kPowers);
    CHECK(!s.empty() && s.size() <= 3u && parse(s[0]).advice.slide);  // (the closest: a slide — « glisser », « glissade »)
    CHECK(!tasAdviceSuggest("dahs", kPowers).empty() && tasAdviceFold(tasAdviceSuggest("dahs", kPowers)[0]) == "dash");
    CHECK(tasAdviceSuggest("xqzwv", kPowers).empty());
    // The dictionary: every notion has its words in both languages and an example in each.
    for (const TasAdviceNotion& n : tasAdviceNotions()) {
        CHECK(n.category >= 0 && n.category < static_cast<int>(tasAdviceCategories().size()) && !n.label.empty() && !n.exampleFr.empty() && !n.exampleEn.empty());
        if (n.id != "power") CHECK(!n.fr.empty() && !n.en.empty());
        // Its example understood (the arenas' need their enemy: not here).
        if (n.category <= 8 && n.id != "third" && n.id != "power") {
            const TasAdviceParse fr = parse(n.exampleFr), en = parse(n.exampleEn);
            CHECK(fr.unknown.empty() && en.unknown.empty());
            if (!fr.unknown.empty() || !en.unknown.empty()) std::printf("  exemple de « %s » pas compris : %s / %s\n", n.id.c_str(), fr.unknown.empty() ? "" : fr.unknown[0].c_str(), en.unknown.empty() ? "" : en.unknown[0].c_str());
        }
    }
}

namespace {

struct WordsRig {
    Application app;
    std::unique_ptr<GameServices> g;
    WordsRig() {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = 1280;
        cfg.height = 720;
        cfg.vsync = false;
        app.init(cfg);
        app.headlessDt = 1.0f / 30.0f;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        app.onSceneRender = [this](bool covered) { g->ui.sceneInput = !covered; };
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->progression.asterionFilmSeen = true;
        app.pushScene(makeMainMenu(*g));
        app.runFrames(3);
    }
    ~WordsRig() {
        app.shutdown();
        app.onSceneRender = nullptr;
    }
};

bool overlaps(const Rect& a, const Rect& b) {
    const float m = 0.5f;
    return a.x + m < b.right() && b.x + m < a.right() && a.y + m < b.bottom() && b.y + m < a.bottom();
}

/// Every text inside `area`, fitted to its box, none over another nor under a button; the buttons inside, never one over another.
void checkLayout(UIContext& ui, const AdminTasLayout& L, const Rect& area, const char* where) {
    for (size_t i = 0; i < L.texts.size(); ++i) {
        const auto& tx = L.texts[i];
        CHECK(area.expanded(0.5f).containsRect(tx.r));
        if (!area.expanded(0.5f).containsRect(tx.r)) std::printf("  [%s] « %s » hors de sa zone\n", where, tx.text.c_str());
        i18n::Verbatim v(tx.verbatim);
        const float w = ui.text().measure(tx.text, tx.face, ui.s(tx.size)).x;
        if (w > tx.r.w + 0.5f) std::printf("  [%s] « %s » : %.1f > %.1f\n", where, tx.text.c_str(), w, tx.r.w);
        CHECK(w <= tx.r.w + 0.5f);
        CHECK(ui.s(tx.size) <= tx.r.h + 0.5f);
        for (size_t j = i + 1; j < L.texts.size(); ++j)
            if (overlaps(tx.r, L.texts[j].r)) {
                std::printf("  [%s] « %s » sur « %s »\n", where, tx.text.c_str(), L.texts[j].text.c_str());
                CHECK(false);
            }
        for (const Rect& b : L.buttons)
            if (overlaps(tx.r, b)) {
                std::printf("  [%s] « %s » sous un bouton\n", where, tx.text.c_str());
                CHECK(false);
            }
    }
    for (size_t i = 0; i < L.buttons.size(); ++i) {
        CHECK(area.expanded(0.5f).containsRect(L.buttons[i]));
        for (size_t j = i + 1; j < L.buttons.size(); ++j)
            if (overlaps(L.buttons[i], L.buttons[j])) {
                std::printf("  [%s] boutons %zu et %zu l'un sur l'autre\n", where, i, j);
                CHECK(false);
            }
    }
}

}  // namespace

TEST_CASE("tas advice words: the bubble's help and « Mots compris » fit at 1280 x 720 and 1920 x 1080, in French and in English") {
    WordsRig r;
    GameServices& g = *r.g;
    AdminTas page(g, [](const std::string&, bool) {}, [](const ApiResult&) { return false; });
    tasadmin::Local l;
    l.levelId = "sylvanox_01";
    l.levelName = "Les Ruines Suspendues";
    l.category = RunCategory::AnyPercent;
    l.hash = std::string(64, 'a');
    l.shippedMs = 83900;
    page.setLocal({l});
    TasProgress p;
    p.levelId = "sylvanox_01";
    p.phase = TasPhase::Searching;
    p.director = true;
    p.bestMs = 78483;
    p.bestSplits = {9758, 24108, 35092, 46550, 56908, 75258};
    for (const char* id : {"o63", "o140", "o206", "o252", "o311", "o359"}) p.checkpoints.push_back({id, "Canopée brisée"});
    page.setPreviewProgress(p);
    page.select("sylvanox_01", RunCategory::AnyPercent);
    // Words learned and words sent not understood on this computer (the user folder of the tests).
    CHECK(page.learnWord("zoup", "slide"));
    const std::string text = "garde le meme saut, doubel saut puis glisade, sans dash, un peu plus tôt, troisième appui, glizzzade, acrobatique vite";
    for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}})
        for (Language lang : {Language::French, Language::English})
            for (int pass = 0; pass < 3; ++pass) {
                // 0: the bubble (its labels, its help); 1: « Mots compris »; 2: « Apprendre ce mot » (scrolled to its end).
                r.app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                r.app.renderer().refreshOutputSize();
                i18n::setLanguage(lang);
                UIContext& ui = g.ui;
                r.app.runFrames(1);
                r.app.renderer().refreshOutputSize();
                const float W = std::min(ui.screenW() - ui.s(96), ui.s(1760)), x0 = (ui.screenW() - W) * 0.5f;
                const float bodyY = ui.s(36) + ui.s(52) + ui.s(22) + ui.s(52) + ui.s(16);
                const Rect body{x0, bodyY, W, ui.screenH() - bodyY - ui.s(64)};
                const Rect inner{body.x + ui.s(22), body.y + ui.s(18), body.w - ui.s(44), body.h - ui.s(36)};
                page.setCurveTab(1);  // « Carte »
                // (a first frame: the page takes the pair selected, its views fitted to its level)
                ui.begin(r.app, 1.0f / 60.0f);
                page.draw(inner);
                ui.end();
                page.openAdvice({6000, 560, 600, 260}, text);
                if (pass == 1) page.openWords();
                if (pass == 2) page.openWords("acrobatique");
                for (int f = 0; f < 600; ++f) {
                    r.app.runFrames(1);
                    ui.begin(r.app, 1.0f / 60.0f);
                    page.draw(inner);
                    ui.end();
                    if (f >= 3 && page.lastLayout().levelDrawn) break;
                    if (!page.lastLayout().levelDrawn) SDL_Delay(5);
                }
                if (pass == 2) ui.setScroll("tas/words/words_list", 1.0e6f);
                for (int f = 0; f < 2; ++f) {
                    r.app.runFrames(1);
                    ui.begin(r.app, 1.0f / 60.0f);
                    page.draw(inner);
                    ui.end();
                }
                r.app.runFrames(1);
                ui.begin(r.app, 1.0f / 60.0f);
                if (lang == Language::English) i18n::startAudit();
                page.draw(inner);
                ui.end();
                const AdminTasLayout& L = page.lastLayout();
                char where[64];
                std::snprintf(where, sizeof where, "%s %.0f passe %d", lang == Language::French ? "fr" : "en", size.x, pass);
                if (lang == Language::English) {
                    for (const auto& fnd : i18n::auditFindings()) {
                        std::printf("  [%s] %s : « %s » (%s)\n", where, fnd.reason.c_str(), fnd.text.c_str(), fnd.part.c_str());
                        CHECK(false);
                    }
                    i18n::stopAudit();
                }
                if (!page.adviceOpen() || !L.levelDrawn)
                    std::printf("  [%s] bulle %d, niveau %d, page %d, onglet carte %d, carte %.0f x %.0f\n", where, page.adviceOpen() ? 1 : 0, L.levelDrawn ? 1 : 0,
                                L.fullPage ? 1 : 0, L.mapTab, L.map.w, L.map.h);
                CHECK(page.adviceOpen() && (pass > 0 || L.levelDrawn));
                if (pass == 0) {
                    // What it understood (the typos corrected, the negation, the shift, the order), what it could not do
                    // (the third press), what it did not understand (« acrobatique », « glizzzade », « vite ») and its help.
                    const TasAdvice& d = page.adviceDraft();
                    CHECK(d.keep && d.jump == TasAdvice::Jump::Double && d.slide && d.noPowers == std::vector<std::string>{"dash"} && d.shiftHi == 4);
                    CHECK(d.order.empty() && page.adviceNotes().size() >= 2u);  // (a slide after the double jump: not playable, said)
                    CHECK(page.adviceFixes().size() >= 2u && page.adviceUnknown().size() == 3u);
                    std::printf("  [%s] bulle %.0f x %.0f : %d étiquettes, %d aides, %d suggestions\n", where, L.popover.w, L.popover.h, L.adviceChips, L.adviceHelpRows,
                                L.adviceSuggestions);
                    CHECK(L.map.containsRect(L.popover) && L.adviceChips >= 6 && L.adviceHelpRows >= 1 && L.adviceSuggestions >= 1);
                    CHECK(!L.wordsButton.empty() && L.popover.containsRect(L.wordsButton));
                    checkLayout(ui, L, inner, where);
                    for (const auto& tx : L.texts) CHECK(inner.expanded(0.5f).containsRect(tx.r));
                } else {
                    CHECK(page.wordsOpen() && !L.words.empty() && L.words.containsRect(L.wordsList) && L.words.containsRect(L.wordsClose));
                    const Rect screen{0, 0, ui.screenW(), ui.screenH()};
                    CHECK(screen.containsRect(L.words));
                    if (pass == 1) CHECK(L.wordsNotions >= 4 && L.wordsCategories >= 1 && page.wordsLearning().empty());
                    if (pass == 2) CHECK(page.wordsLearning() == "acrobatique" && L.wordsLearned >= 1);
                    checkLayout(ui, L, L.words, where);
                }
                page.closeWords();
                page.closeAdvice();
            }
    i18n::setLanguage(Language::French);
    // Learning from the window: the word understood at once by the bubble, then taken away.
    page.openAdvice({6000, 560, 600, 260}, "essaie un blopiz");
    CHECK(page.learnWord("blopiz", "double"));
    for (int f = 0; f < 2; ++f) {
        r.app.runFrames(1);
        g.ui.begin(r.app, 1.0f / 60.0f);
        page.draw({40, 200, 1200, 460});
        g.ui.end();
    }
    CHECK(page.adviceDraft().jump == TasAdvice::Jump::Double && page.adviceUnknown().empty());
    page.forgetWord("blopiz");
    page.forgetWord("zoup");
    CHECK(page.adviceWords().learned.empty());
    page.closeAdvice();
}
