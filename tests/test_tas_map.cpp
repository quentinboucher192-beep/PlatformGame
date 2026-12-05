// 2.104 (docs/TAS.md « La carte du TAS », « Conseiller l'IA »): the advice's words (French and
// English) become constraints, what is not understood is said, never sent; its grid of variations
// keeps to them; the board tests it on its core, says so in the thoughts and gives its run's verdict;
// the progress file keeps the map (bounded); on the run shipped for sylvanox_01 the census finds the
// places of the trajectories section by section and the export says which are searched; an advice's
// optimizer searches only the spots in its frame; ADMINISTRATION › TAS shows the map and the sections
// at 1280 × 720 and 1920 × 1080, in French and in English, nothing over anything.

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <atomic>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/ghost/GhostStore.h"
#include "game/levels/LevelData.h"
#include "game/online/LevelFingerprint.h"
#include "game/tas/TasAdvice.h"
#include "game/tas/TasCurve.h"
#include "game/tas/TasFile.h"
#include "game/tas/TasProgress.h"
#include "game/tas/TasTraining.h"
#include "tests/TestFramework.h"
#include "tools/tas/Advice.h"
#include "tools/tas/Course.h"
#include "tools/tas/Director.h"
#include "tools/tas/Portfolio.h"
#include "tools/tas/Search.h"
#include "tools/tas/Map.h"
#include "tools/tas/Output.h"
#include "tools/tas/Sim.h"
#include "tools/tas/Trajectory.h"
#include "ui/screens/AdminTas.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/Charts.h"
#include "ui/widgets/UIContext.h"
#include "tests/TasFixtures.h"

using namespace cosmic;
namespace fs = std::filesystem;

namespace {

bool worded(const std::string& s) {
    if (s.empty() || s.find("{0}") != std::string::npos) return false;
    for (const char* mark : {"%s", "%d", "%.", "%l", "%z", "%f"})
        if (s.find(mark) != std::string::npos) return false;
    return true;
}

const std::vector<TasAdvicePower> kPowers = {{"dash", {"Dash", "dash"}}, {"wave", {"Onde énergétique", "Energy Wave", "wave"}}, {"triple_jump", {"Triple saut", "Triple Jump"}}};

bool hasChip(const std::vector<TasAdviceChip>& chips, const std::string& label) {
    for (const TasAdviceChip& c : chips)
        if (c.label == label) return true;
    return false;
}

bool overlaps(const Rect& a, const Rect& b) {
    const float m = 0.5f;
    return a.x + m < b.right() && b.x + m < a.right() && a.y + m < b.bottom() && b.y + m < a.bottom();
}

}  // namespace

TEST_CASE("tas map: the advice's words, French and English, become constraints; what is not understood is said") {
    // The example of the mockup, word for word.
    const TasAdviceParse fr = tasParseAdvice("essaie le double saut maintenu longtemps sur le premier et pas longtemps sur le deuxième", kPowers);
    CHECK(fr.advice.jump == TasAdvice::Jump::Double);
    CHECK(fr.advice.hold1 == TasAdvice::Hold::Long && fr.advice.hold2 == TasAdvice::Hold::Short);
    CHECK(fr.unknown.empty());
    for (const std::string& u : fr.unknown) std::printf("  pas compris : « %s »\n", u.c_str());
    // The same in English.
    const TasAdviceParse en = tasParseAdvice("try the double jump held long on the first and short on the second", kPowers);
    CHECK(en.advice.jump == TasAdvice::Jump::Double && en.advice.hold1 == TasAdvice::Hold::Long && en.advice.hold2 == TasAdvice::Hold::Short);
    CHECK(en.unknown.empty());
    // A slide, earlier, a power (its French name, its English one, its id).
    const TasAdviceParse slide = tasParseAdvice("Glissade plus tôt, puis saut avec le dash", kPowers);
    CHECK(slide.advice.slide && slide.advice.when == TasAdvice::When::Earlier && slide.advice.jump == TasAdvice::Jump::Single);
    CHECK(slide.advice.powers == std::vector<std::string>{"dash"});
    const TasAdviceParse wave = tasParseAdvice("slide later with the energy wave, no jump", kPowers);
    CHECK(wave.advice.slide && wave.advice.when == TasAdvice::When::Later && wave.advice.jump == TasAdvice::Jump::None);
    CHECK(wave.advice.powers == std::vector<std::string>{"wave"});
    // « Triple saut » is a power, not a jump; a hold said in frames.
    const TasAdviceParse triple = tasParseAdvice("triple saut", kPowers);
    CHECK(triple.advice.powers == std::vector<std::string>{"triple_jump"} && triple.advice.jump == TasAdvice::Jump::Any);
    const TasAdviceParse exact = tasParseAdvice("saut tenu 12 images", kPowers);
    CHECK(exact.advice.jump == TasAdvice::Jump::Single && exact.advice.hold1 == TasAdvice::Hold::Exact && exact.advice.exact1 == 12);
    // A word it does not know: said (as typed), never sent.
    const TasAdviceParse odd = tasParseAdvice("fais un saut acrobatique", kPowers);
    CHECK(odd.advice.jump == TasAdvice::Jump::Single && odd.unknown == std::vector<std::string>{"acrobatique"});
    // The splice of the start run (the « Piste » of a section).
    const TasAdviceParse splice = tasParseAdvice("raccorde la course de départ dans cette section", kPowers);
    CHECK(splice.advice.kind == TasAdvice::Kind::Splice && splice.unknown.empty());

    // « Compris comme »: the labels, a click corrects one, a word not understood is taken away.
    TasAdvice a = fr.advice;
    a.x0 = 4560, a.y0 = 640, a.x1 = 4900, a.y1 = 860;
    std::vector<std::string> unknown = {"vite"};
    auto chips = tasAdviceChips(a, unknown, "CP2 → CP3", kPowers);
    CHECK(hasChip(chips, "Double saut") && hasChip(chips, "1er appui : long (30 à 44 images)") && hasChip(chips, "2e appui : court (1 à 8 images)"));
    CHECK(hasChip(chips, "Zone : x 4 560 → 4 900") && hasChip(chips, "CP2 → CP3") && hasChip(chips, "1 cœur · 10 min · priorité haute"));
    CHECK(hasChip(chips, "« vite » : pas compris"));
    for (const TasAdviceChip& c : chips) CHECK(worded(c.label));
    for (const TasAdviceChip& c : chips)
        if (c.kind == TasAdviceChip::Kind::Hold1) tasAdviceCycle(a, unknown, c);
    CHECK(a.hold1 == TasAdvice::Hold::Short);
    for (const TasAdviceChip& c : tasAdviceChips(a, unknown, "CP2 → CP3", kPowers))
        if (c.kind == TasAdviceChip::Kind::Unknown) tasAdviceCycle(a, unknown, c);
    CHECK(unknown.empty());

    // The file the training polls: written whole, read back; anything out of its bounds refused.
    a.id = 1;
    a.section = 3;
    a.text = "essaie le double saut";
    TasAdvice b = splice.advice;
    b.id = 2;
    b.x0 = 0, b.y0 = 0, b.x1 = 100, b.y1 = 100;
    const auto back = tasAdviceFileParse(tasAdviceFileJson({a, b}).dump());
    CHECK(back.size() == 2);
    if (back.size() == 2) {
        CHECK(back[0].jump == a.jump && back[0].hold1 == a.hold1 && back[0].hold2 == a.hold2 && back[0].section == 3 && back[0].text == a.text);
        CHECK(std::abs(back[0].x0 - 4560.0f) < 1.0f && std::abs(back[0].x1 - 4900.0f) < 1.0f && back[1].kind == TasAdvice::Kind::Splice);
    }
    Json bad = a.toJson();
    bad["rect"] = Json::array({10, 10, 5, 50});  // inside out
    CHECK(!TasAdvice::fromJson(bad));
    bad = a.toJson();
    bad["jump"] = "quadruple";
    CHECK(!TasAdvice::fromJson(bad));
    bad = a.toJson();
    bad["powers"] = Json::array({"../../etc"});
    CHECK(!TasAdvice::fromJson(bad));
    CHECK(tasAdviceFileParse("{oops").empty());
    CHECK(tasAdviceFileFor(fs::path("x/sylvanox_01.ANY.progress.json")).filename().string() == "sylvanox_01.ANY.progress.advice.json");

    // Its grid keeps to the words: a double jump, the first press held 30 to 44 frames, the second 1 to 8.
    const auto ms = tas::adviceVariations(a.hold1 == TasAdvice::Hold::Short ? fr.advice : a, 1, 48, {}, 72);
    CHECK(!ms.empty() && ms.size() <= tas::kMaxVariations);
    for (const tas::Maneuver& m : ms) {
        CHECK(m.pressAt >= 0 && m.hold >= TasAdvice::kLongLo && m.hold <= TasAdvice::kLongHi);
        CHECK(m.gap >= 0 && m.hold2 >= TasAdvice::kShortLo && m.hold2 <= TasAdvice::kShortHi && m.key < 0);
    }
    TasAdvice early = slide.advice;
    const auto me = tas::adviceVariations(early, 1, 40, {{static_cast<int8_t>(Action::Dash), "dash"}}, 72);
    CHECK(!me.empty());
    for (const tas::Maneuver& m : me) CHECK(m.pressAt >= 0 && m.pressAt < 40 && m.slideAt >= 0 && m.slideAt < m.pressAt && m.key == static_cast<int8_t>(Action::Dash));
    CHECK(tas::adviceVariations(early, 1, 40, {}, 72).empty());  // the dash not ready there: nothing to try
}

TEST_CASE("tas map: the progress file keeps the map, bounded; the runs' paths; every new text worded") {
    TasProgress p;
    p.levelId = "sylvanox_01";
    p.phase = TasPhase::Searching;
    p.seedMs = 83900;
    p.seedSplits = {10983, 27017, 39550};
    TasManeuver m;
    m.slideAt = 23, m.pressAt = 35, m.hold = 2, m.gap = 32, m.hold2 = 4;
    for (int i = 0; i < 70; ++i) {
        TasAnchor a;
        a.clockMs = 28042 + i, a.frame = 3600 + i, a.x = 4699 + i, a.y = 760, a.section = 2, a.tried = 4045, a.best = m, a.lead = 233, a.current = i % 2 == 0;
        a.path = {4699, 760, 4720, 740, 4760, 720};
        p.anchors.push_back(a);
    }
    for (int i = 0; i < 10; ++i) p.spots.push_back({3000 + i * 30, 25000 + i * 250, 4000 + i * 37, 770, 2, i % 3 == 0, 1000, i % 3 == 0 ? 12 : 0});
    p.sectionSpots = {{24, 20}, {12, 0}};
    p.advice = {{1, "testing", "trajectory", 1164, 1884, 3, 233, 0, 0, "", "", 60000}};
    TasWorker w{"trajectory", 1, 2, 321042};
    w.live = true, w.clockMs = 28525, w.x = 4802, w.y = 778, w.trying = m, w.path = {4802, 778, 4830, 760};
    p.workers = {w};
    TasMemoryEntry e{0, 0, 144, 425, "", 148, 0, 0, "sylvanox_01"};
    e.placed = true, e.x = 1236, e.y = 900, e.clockMs = 7908, e.maneuver = m;
    p.memoryHere = {e};
    p.runsSequence = 3;
    const auto back = TasProgress::fromJson(p.toJson());
    CHECK(back.has_value());
    if (back) {
        CHECK(back->anchors.size() == TasAnchor::kMax);  // bounded
        CHECK(back->anchors.front() == p.anchors.front());
        CHECK(back->spots == p.spots && back->sectionSpots == p.sectionSpots && back->advice == p.advice);
        CHECK(back->workers == p.workers && back->memoryHere == p.memoryHere && back->seedSplits == p.seedSplits && back->runsSequence == 3);
    }
    // A path too long, a section counted inside out, an advice of an unknown status: not kept as they are.
    Json j = p.toJson();
    j["anchors"][0]["path"] = Json::array();
    for (int i = 0; i < 400; ++i) j["anchors"][0]["path"].push_back(i);
    j["sectionSpots"] = Json::array({Json::array({3, 9})});
    j["advice"][0]["status"] = "hacked";
    const auto bounded = TasProgress::fromJson(j);
    CHECK(bounded && bounded->anchors.front().path.empty() && bounded->sectionSpots.front().searched == 3 && bounded->advice.empty());
    // The runs' paths: written, read back, a frame between two samples interpolated.
    TasRuns r;
    r.sequence = 3;
    r.best.timeMs = 78483, r.best.frames = 9, r.best.step = 4, r.best.pts = {0, 0, 40, 8, 80, 16}, r.best.ends = {4, 9};
    const auto rb = TasRuns::parse(r.toJson().dump());
    CHECK(rb && rb->sequence == 3 && rb->best.pts == r.best.pts && rb->best.ends == r.best.ends && rb->start.empty());
    if (rb) CHECK(std::abs(rb->best.at(2).x - 20.0f) < 0.01f && std::abs(rb->best.at(6).y - 12.0f) < 0.01f);
    CHECK(!TasRuns::parse("{\"format\":\"other\"}"));
    CHECK(tasRunsFileFor(fs::path("a/b.progress.json")).filename().string() == "b.progress.runs.json");
    // Every new text worded (no format's mark left), in every shape.
    CHECK(worded(tasManeuverText(m)) && tasManeuverText(m).find("glissade à +23") != std::string::npos);
    TasManeuver none;
    CHECK(tasManeuverText(none) == "sans saut");
    TasManeuver pw;
    pw.pressAt = 0, pw.hold = 0, pw.power = "dash", pw.keyAt = 4, pw.keyHold = 10, pw.dir = -1;
    CHECK(worded(tasManeuverText(pw)));
    const std::vector<std::pair<std::string, std::vector<double>>> codes = {
        {"advice_received", {1, 3, 1884}}, {"advice_received", {1, 1, 400}}, {"advice_none", {2}},       {"advice_tested", {1, 1884, 0, 0.033}},
        {"advice_tested", {1, 1884, 1.942, 0}}, {"advice_tested", {1, 1884, 0, 0}}, {"advice_splice", {3, 6}}, {"advice_spliced", {3, 76.2, 2.0}},
        {"advice_spliced", {3, 78.9, 0}},      {"advice_spliced", {3, -1, 0}},   {"plan_advice", {1}}};
    for (const auto& [code, n] : codes) {
        TasThought t;
        t.kind = "decide", t.code = code, t.n = n;
        const std::string s = tasThoughtText(t);
        CHECK(worded(s));
        if (!worded(s)) std::printf("  pensée %s : « %s »\n", code.c_str(), s.c_str());
    }
    CHECK(tasStrategyLabel("advice") == "conseils");
}

// 2.109 (docs/TAS.md « Les essayeurs en direct »): « − / + essayeurs » — a command in the advice file, never an
// advice: bounded (1 to 64), read beside the 16 advice, applied once per number, never listed nor given a core.
TEST_CASE("tas map: the essayeurs command — never an advice, bounded, applied once") {
    TasAdvice c;
    c.kind = TasAdvice::Kind::Threads;
    c.id = 1001;
    c.threads = 4;
    const auto back = TasAdvice::fromJson(c.toJson());
    CHECK(back && back->kind == TasAdvice::Kind::Threads && back->threads == 4 && back->id == 1001);
    Json bad = c.toJson();
    bad["threads"] = 0;
    CHECK(!TasAdvice::fromJson(bad));
    bad["threads"] = 65;
    CHECK(!TasAdvice::fromJson(bad));
    // (its JSON alone: no frame, no words)
    const auto bare = TasAdvice::fromJson(Json{{"id", 1003}, {"kind", "threads"}, {"threads", 2}});
    CHECK(bare && bare->kind == TasAdvice::Kind::Threads && bare->threads == 2);
    std::vector<TasAdvice> all;
    for (int i = 1; i <= TasAdvice::kMaxAdvice; ++i) {
        TasAdvice f;
        f.kind = TasAdvice::Kind::Focus;
        f.id = i;
        f.section = 1 + i % 3;
        all.push_back(f);
    }
    all.push_back(c);
    const auto parsed = tasAdviceFileParse(tasAdviceFileJson(all).dump());
    CHECK(parsed.size() == all.size() && parsed.back().kind == TasAdvice::Kind::Threads && parsed.back().threads == 4);
    tas::AdviceBoard board;
    std::vector<int> applied;
    board.onThreads = [&](int n) { applied.push_back(n); };
    board.add(c);
    board.add(c);  // (the file read again: the same number)
    c.id = 1002;
    c.threads = 2;
    board.add(c);
    CHECK(applied == std::vector<int>({4, 2}));
    CHECK(board.states().empty() && !board.wantsCore());
}

TEST_CASE("tas map (2.113): during the first phase the beam's essayeurs are counted, shown live, in the section they search") {
    // « On ne comprend jamais ce qui se passe » : during a round over the whole level (no run yet) the beam searched
    // section by section, but no essayeur was credited with its attempts (« 0 essai » while the total climbed), none
    // played anything live (no way on the map), each one's window was the whole level (a badge « 2 » on every
    // section) and no section was ever « essayée ».
    ContentDatabase content;
    content.reload();
    auto level = content.loadLevel("sylvanox_01");
    CHECK(level.has_value());
    if (!level) return;
    tas::Portfolio portfolio(content, *level, RunCategory::AnyPercent, 2, 1);
    tas::Director director(portfolio, 2);
    tas::Course course(*level, content, RunCategory::AnyPercent);
    const size_t sections = course.sectionEnds().size();
    std::unique_ptr<std::atomic<int64_t>[]> tries(new std::atomic<int64_t>[sections]);
    for (size_t k = 0; k < sections; ++k) tries[k] = 0;
    tas::SearchOptions o;
    o.budgetSeconds = 8.0;
    o.threads = 2;
    o.director = &director;
    o.sectionTries = tries.get();
    o.sectionTriesCount = static_cast<int>(sections);
    std::atomic<int> stage{0};
    o.onStage = [&](int section, int) { stage = section; };
    // The progress file as cosmic_tas writes it (its essayeurs), read a few times a second while the search runs.
    auto progressNow = [&] {
        TasProgress p;
        p.sections = static_cast<int>(sections);
        for (const tas::WorkerState& w : director.workers()) {
            TasWorker x{w.arm, w.first, w.last, w.attempts};
            if (w.live) {
                x.live = true;
                x.clockMs = static_cast<int64_t>(std::llround(static_cast<double>(w.now.clock) * 1000.0));
                x.x = static_cast<int>(std::lround(w.now.feet.x));
                x.y = static_cast<int>(std::lround(w.now.feet.y));
                for (const Vec2& q : w.now.path) x.path.push_back(static_cast<int>(std::lround(q.x))), x.path.push_back(static_cast<int>(std::lround(q.y)));
            }
            p.workers.push_back(std::move(x));
        }
        return p;
    };
    std::atomic<bool> done{false};
    int samples = 0, badgesRight = 0, liveWithWay = 0;
    std::thread watcher([&] {
        while (!done.load()) {
            const int s = stage.load();
            const TasProgress p = progressNow();
            if (s > 0) {
                ++samples;
                bool right = tasadmin::essayeursIn(p, s - 1) == 2;
                for (int k = 0; k < static_cast<int>(sections); ++k)
                    if (k != s - 1) right = right && tasadmin::essayeursIn(p, k) == 0;
                badgesRight += right ? 1 : 0;
                for (const TasWorker& w : p.workers) liveWithWay += w.live && w.path.size() >= 4 && w.arm == "beam" ? 1 : 0;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
        }
    });
    const tas::SearchOutcome r = tas::search(content, *level, o);
    done = true;
    watcher.join();
    CHECK(r.explored > 0);
    // Each essayeur credited with its attempts, the two together with all of the beam's (none counted twice).
    int64_t credited = 0;
    for (const tas::WorkerState& w : director.workers()) {
        CHECK(w.attempts > 0);
        CHECK(w.arm == "beam");
        credited += w.attempts;
    }
    CHECK(credited > 0 && credited <= r.explored);
    // Live: the way of what they play (a few points at least), as the map draws it.
    CHECK(liveWithWay > 0);
    // The badges: both essayeurs on the section the beam searches, none on the others (never « 2 » everywhere).
    CHECK(samples > 0);
    CHECK(badgesRight > 0 && badgesRight * 10 >= samples * 9);  // (a sample may fall between two sections)
    // The section the beam searched has its attempts (never « pas encore essayée »), the others none yet.
    CHECK(tries[0].load() > 0);
    int64_t inSections = 0;
    for (size_t k = 0; k < sections; ++k) inSections += tries[k].load();
    CHECK(inSections <= r.explored);
    // The phase said in one line (the header of the training's tabs).
    TasProgress p = progressNow();
    p.section = 1;
    const std::string phase = tasadmin::trainingPhaseText(p);
    CHECK(phase.find("Phase 1") == 0 && phase.find("(section 1/7)") != std::string::npos);
    p.bestMs = 71258;
    p.focusFirst = 4;
    p.allocation = {{4, 1, 0.5}, {6, 1, 0.3}};
    CHECK(tasadmin::trainingPhaseText(p) == "Phase 2 · amélioration de la meilleure course : sections 4 et 6");
}

TEST_CASE("tas map (2.113): the thoughts kept — the trajectories' chatter leaves first, the decisions stay") {
    // A window round: the front decided, a run verified, then the trajectories observe a few places a second.
    std::vector<TasThought> list;
    auto add = [&](const char* kind, const char* code) {
        TasThought t;
        t.kind = kind;
        t.code = code;
        tas::pushThought(list, t);
    };
    add("decide", "frontier");
    add("decide", "share");
    add("verify", "verified");
    for (int i = 0; i < 200; ++i) add("observe", i % 2 ? "no_gain" : "spot");
    CHECK(list.size() == TasThought::kMax);
    // (before 2.113 the oldest left first: after 57 observations the three decisions were gone)
    CHECK(list[0].code == "frontier" && list[1].code == "share" && list[2].code == "verified");
    CHECK(list.back().code == "no_gain");
    // Only decisions: the oldest leaves, the list bounded.
    for (int i = 0; i < 100; ++i) add("decide", "plan_bandit");
    CHECK(list.size() == TasThought::kMax);
    for (const TasThought& t : list) CHECK(t.code == "plan_bandit");
}

TEST_CASE("tas map: the advice board — received, tested on its core, reported, its run's verdict") {
    std::vector<std::string> said;
    std::mutex m;
    tas::AdviceBoard board;
    board.think = [&](const tas::Thought& t) {
        std::lock_guard<std::mutex> l(m);
        said.push_back(t.code);
    };
    TasAdvice a;
    a.id = 1;
    a.x0 = 4560, a.y0 = 640, a.x1 = 4900, a.y1 = 860;
    a.jump = TasAdvice::Jump::Double;
    CHECK(!board.wantsCore());
    board.add(a);
    CHECK(board.wantsCore() && board.current() && board.current()->id == 1);
    board.planned(1, 3, 1884);
    board.played(1, 1000);
    board.played(1, 884);
    tas::TrajectorySpot s;
    s.joined = true;
    s.lead = 233;
    board.spotDone(1, s);
    board.found(1, 76450, 2033);
    board.finish(1);
    auto st = board.states();
    CHECK(st.size() == 1 && st[0].status == "done" && st[0].tried == 1884 && st[0].total == 1884 && st[0].spots == 3 && st[0].leadFrames == 233 && st[0].foundMs == 76450);
    CHECK(!board.wantsCore());
    board.verdict("advice", 76450, "kept");
    CHECK(board.states()[0].verdict == "kept");
    // A splice: the round under way ends, the next one takes it once.
    TasAdvice sp;
    sp.id = 2;
    sp.kind = TasAdvice::Kind::Splice;
    sp.section = 6;
    sp.x1 = sp.y1 = 10;
    board.add(sp);
    CHECK(board.roundBreak.load());
    const auto taken = board.takeSplice();
    CHECK(taken && taken->id == 2 && !board.roundBreak.load() && !board.takeSplice());
    board.spliced(2, 76200, 2283);
    CHECK(board.states()[1].status == "done" && board.states()[1].gainMs == 2283);
    {
        std::lock_guard<std::mutex> l(m);
        CHECK(std::find(said.begin(), said.end(), "advice_received") != said.end() && std::find(said.begin(), said.end(), "advice_tested") != said.end());
        CHECK(std::find(said.begin(), said.end(), "advice_splice") != said.end() && std::find(said.begin(), said.end(), "advice_spliced") != said.end());
    }
    // Read from the game's file (polled), each advice once.
    const fs::path dir = fs::temp_directory_path() / ("cosmic_tas_advice_" + std::to_string(reinterpret_cast<uintptr_t>(&dir) & 0xffffff));
    std::error_code ec;
    fs::create_directories(dir, ec);
    const fs::path file = dir / "x.progress.advice.json";
    tas::AdviceBoard polled(file);
    polled.poll();  // no file yet
    CHECK(polled.states().empty());
    FileUtil::writeTextAtomic(file, tasAdviceFileJson({a}).dump());
    polled.poll();
    polled.poll();
    CHECK(polled.states().size() == 1 && polled.states()[0].status == "queued");
    fs::remove_all(dir, ec);
}

TEST_CASE("tas map: on the shipped run, the census of the trajectories, the paths, the export and an advice in its frame") {
    ContentDatabase content;
    content.reload();
    auto level = content.loadLevel("sylvanox_01");
    if (!level) return;
    std::vector<InputFrame> best;
    std::string why;
    if (!tas::readSeedReplay(test::tasFixtureReplay(), "sylvanox_01", best, why)) return;  // (2.112: tests/TasFixtures.h's run)
    tas::TrajectoryOptimizer::Options o;
    tas::MapExport map(content, *level, RunCategory::AnyPercent, o);
    CHECK(map.setBest(best, test::kTasFixtureMs));
    // A run of an older simulation no longer reaches the exit (2.112): the fixture is to be computed again.
    if (!map.study().finishes()) {
        test::tasFixtureOutdated();
        return;
    }
    CHECK(!map.setBest(best, test::kTasFixtureMs));  // the same run: nothing studied again
    const auto& places = map.places();
    CHECK(places.size() > 40);
    std::vector<int> perSection(map.study().ends.size(), 0);
    for (const tas::TrajectoryPlace& pl : places) {
        CHECK(pl.key != 0 && pl.section >= 0 && static_cast<size_t>(pl.section) < perSection.size());
        if (static_cast<size_t>(pl.section) < perSection.size()) ++perSection[static_cast<size_t>(pl.section)];
    }
    for (size_t k = 0; k < perSection.size(); ++k) CHECK(perSection[k] > 0);  // every section has its places
    std::printf("  recensement : %zu points d'accroche sur la course livrée\n", places.size());
    const TasRuns runs = map.runs(1);
    CHECK(!runs.best.empty() && runs.best.ends.size() == map.study().ends.size() && runs.best.timeMs == test::kTasFixtureMs);
    CHECK(runs.best.pts.size() / 2 <= TasRunPath::kMaxPoints);
    // A spot searched on this very run (its key) is current and counted; one of another run is not.
    if (places.size() > 10) {
        tas::TrajectorySpot here;
        here.start = places[10].start;
        here.key = places[10].key;
        here.clock = places[10].clock;
        here.feet = places[10].feet;
        here.tried = 1200;
        here.joined = true;
        here.lead = 40;
        here.path = {places[10].feet, places[10].feet + Vec2{40.0f, -20.0f}};
        tas::TrajectorySpot old = here;
        old.key ^= 0x5555;
        old.start += 3;
        TasProgress p;
        map.fill(p, {here, old});
        CHECK(p.anchors.size() == 2 && p.anchors[0].current && !p.anchors[1].current);
        size_t searched = 0;
        for (const TasSpot& s : p.spots) searched += s.searched ? 1 : 0;
        CHECK(searched == 1);
        const int sec = places[10].section;
        CHECK(static_cast<size_t>(sec) < p.sectionSpots.size() && p.sectionSpots[static_cast<size_t>(sec)].searched == 1);
        CHECK(p.sectionSpots[static_cast<size_t>(sec)].found == perSection[static_cast<size_t>(sec)]);
        CHECK(tas::trajectoryKeyAt(best, map.study(), here.start, o) == here.key);
    }
    // An advice in a frame around the tower at 7.9 s: only the spots inside it, only its variations.
    tas::Course course(*level, content, RunCategory::AnyPercent);
    tas::Sim sim(content, *level, course, RunCategory::AnyPercent);
    const tas::RunStudy g = sim.study(best);
    size_t at = 0;
    while (at + 1 < g.clockAt.size() && g.clockAt[at] < 7.6f) ++at;
    const Vec2 f = g.feet[at];
    TasAdvice a;
    a.id = 1;
    a.jump = TasAdvice::Jump::Double;
    a.hold1 = TasAdvice::Hold::Short;
    a.x0 = f.x - 40.0f, a.y0 = f.y - 200.0f, a.x1 = f.x + 160.0f, a.y1 = f.y + 40.0f;
    tas::TrajectoryAdvice adv;
    adv.id = 1;
    adv.frame = {a.x0, a.y0, a.x1 - a.x0, a.y1 - a.y0};
    adv.variations = [a](int8_t dir, int event, const std::vector<std::pair<int8_t, std::string>>& keys, const tas::Maneuver& base) { return tas::adviceVariations(a, dir, event, keys, 72, &base); };
    int64_t played = 0, planned = -1;
    int spots = -1;
    adv.played = [&](int64_t n) { played += n; };
    adv.planned = [&](int n, int64_t left) { spots = n, planned = left; };
    tas::TrajectoryOptimizer::Options ao;
    ao.advice = &adv;
    tas::TrajectoryOptimizer opt(ao);
    tas::Slice sl;
    sl.best = best;
    sl.bestClock = g.clock;
    sl.until = std::chrono::steady_clock::now() + std::chrono::seconds(60);
    sl.threads = 1;
    sl.offer = [](const std::vector<InputFrame>&, float, const std::string&) {};
    opt.run({&sim}, sl);
    CHECK(spots >= 1 && planned > 0 && played > 0);
    for (const tas::TrajectorySpot& s : opt.spotsSnapshot()) {
        CHECK(s.advice == 1 && s.tried > 0 && s.path.size() >= 2);
        CHECK(s.best.secondAt() < 0 || (s.best.hold >= TasAdvice::kShortLo && s.best.hold <= TasAdvice::kShortHi));
    }
    std::printf("  conseil : %d point(s) d'accroche dans le cadre, %lld variations jouées (sur %lld)\n", spots, static_cast<long long>(played), static_cast<long long>(planned));
}

namespace {

/// A headless game over its menu (as test_tas_training.cpp's).
struct MapRig {
    Application app;
    std::unique_ptr<GameServices> g;
    MapRig() {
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
    ~MapRig() {
        app.shutdown();
        app.onSceneRender = nullptr;
    }
};

}  // namespace

TEST_CASE("tas map: ADMINISTRATION > TAS, the map and the sections fit at 1280 x 720 and 1920 x 1080, in French and in English") {
    ContentDatabase content;
    content.reload();
    auto level = content.loadLevel("sylvanox_01");
    if (!level) return;
    std::vector<InputFrame> best;
    std::string why;
    if (!tas::readSeedReplay(test::tasFixtureReplay(), "sylvanox_01", best, why)) return;
    // The real paths and census of a machine's run (the tool's export; 2.112: tests/TasFixtures.h's run).
    tas::TrajectoryOptimizer::Options o;
    tas::MapExport map(content, *level, RunCategory::AnyPercent, o);
    map.setBest(best, test::kTasFixtureMs);
    // A run of an older simulation no longer reaches the exit (2.112): the fixture is to be computed again.
    if (!map.study().finishes()) {
        test::tasFixtureOutdated();
        return;
    }
    CHECK(map.places().size() >= 10);
    if (map.places().size() < 10) return;
    map.setStart(best, test::kTasFixtureMs);
    const TasRuns runs = map.runs(1);
    std::vector<tas::TrajectorySpot> reports;
    for (size_t i = 0; i < map.places().size(); i += 3) {
        const tas::TrajectoryPlace& pl = map.places()[i];
        tas::TrajectorySpot s;
        s.start = pl.start, s.key = pl.key, s.clock = pl.clock, s.feet = pl.feet, s.tried = 300 + static_cast<int64_t>(i) * 37;
        s.joined = i % 2 == 0, s.lead = s.joined ? static_cast<int>(10 + i * 7 % 240) : 0;
        s.best.pressAt = 12, s.best.hold = 13, s.best.gap = 32, s.best.hold2 = 44;
        for (int k = 0; k < 30; ++k) s.path.push_back(pl.feet + Vec2{static_cast<float>(k) * 9.0f, -std::sin(static_cast<float>(k) * 0.2f) * 60.0f});
        s.advice = i == 9 ? 1 : 0;
        reports.push_back(s);
    }
    TasProgress p;
    map.fill(p, reports);
    p.levelId = "sylvanox_01";
    p.phase = TasPhase::Searching;
    p.director = true;
    p.threads = 3;
    p.round = 4;
    p.bestMs = 78483;
    p.bestSplits = {9758, 24108, 35092, 46550, 56908, 75258};
    p.seedMs = 83900;
    p.seedSplits = {10983, 27017, 39550, 51317, 64525, 73258};  // section 6 faster on the start run: its « Piste »
    for (const char* id : {"o63", "o140", "o206", "o252", "o311", "o359"}) p.checkpoints.push_back({id, "Canopée brisée"});
    for (int k = 0; k < 3; ++k) {
        TasWorker w{k == 2 ? "explore" : "trajectory", 1, 2, 321042 - k * 100000};
        if (k < 2 && !reports.empty()) {
            const tas::TrajectorySpot& s = reports[static_cast<size_t>(k) * reports.size() / 3];
            w.live = true, w.clockMs = static_cast<int64_t>(s.clock * 1000.0f), w.x = static_cast<int>(s.feet.x), w.y = static_cast<int>(s.feet.y);
            w.trying.pressAt = 36, w.trying.hold = 11;
            for (const Vec2& q : s.path) w.path.push_back(static_cast<int>(q.x)), w.path.push_back(static_cast<int>(q.y));
        }
        if (k == 0) w.advice = 1, w.arm = "advice";
        p.workers.push_back(w);
    }
    TasThought t;
    t.atMs = 1000, t.kind = "observe", t.code = "spot", t.n = {28.042, 4699, 0.6};
    p.thoughts.push_back(t);
    t.kind = "decide", t.code = "advice_received", t.n = {1, 3, 1884};
    p.thoughts.push_back(t);
    t.kind = "verify", t.code = "verified", t.n = {78.483};
    p.thoughts.push_back(t);
    p.memorySize = 53;
    TasMemoryEntry e{0, 0, 144, 425, "", 148, 0, 0, "sylvanox_01"};
    e.placed = true, e.x = static_cast<int>(map.places()[3].feet.x), e.y = static_cast<int>(map.places()[3].feet.y), e.clockMs = 7908;
    e.maneuver.pressAt = 0, e.maneuver.hold = 13, e.maneuver.gap = 32, e.maneuver.hold2 = 44;
    p.memoryHere = {e, e};
    p.advice = {{1, "testing", "trajectory", 1164, 1884, 3, 233, 0, 0, "", "", 60000}, {2, "done", "splice", 0, 0, 0, 0, 76200, 2283, "kept", "", 0}};
    // 2.111: each section's theoretical time and diagnostic (every kind), the search's efficiency, the essayeurs' share.
    {
        const char* kinds[7] = {kTasDiagOptimal, kTasDiagExploring, kTasDiagAbsorbed, kTasDiagDeviated, kTasDiagUntried, kTasDiagExploring, kTasDiagAbsorbed};
        for (int k = 0; k < 7; ++k) {
            TasSectionTheory s;
            s.theoreticalMs = 1900 + k * 300;
            s.diag.kind = kinds[k];
            s.diag.leadMs = k == 2 ? 1667 : k == 3 ? 2475 : 0;
            s.diag.periodS = k == 2 ? 7.4 : 0.0;
            s.diag.text = tasSectionDiagText(s.diag);
            p.sectionTheory.push_back(s);
            p.allocation.push_back({k + 1, k == 1 ? 2 : k == 4 ? 1 : 0, k == 1 ? 0.6 : k == 4 ? 0.3 : 0.02});
            if (p.sectionBests.size() < 7) p.sectionBests.push_back({9000 + k * 100, "beam", 2});
        }
        p.theoreticalTotalMs = 13948;
        p.search = {123456, 23456, 4321.0};
    }
    TasAdvice a1;
    a1.id = 1, a1.x0 = 4560, a1.y0 = 640, a1.x1 = 4900, a1.y1 = 860, a1.section = 3, a1.jump = TasAdvice::Jump::Double, a1.hold1 = TasAdvice::Hold::Long, a1.hold2 = TasAdvice::Hold::Short;
    a1.text = "essaie le double saut maintenu longtemps sur le premier et pas longtemps sur le deuxième";
    TasAdvice a2;
    a2.id = 2, a2.kind = TasAdvice::Kind::Splice, a2.x0 = 9000, a2.y0 = 500, a2.x1 = 9800, a2.y1 = 900, a2.section = 6, a2.text = "raccorde la course de départ dans cette section";

    MapRig r;
    GameServices& g = *r.g;
    AdminTas page(g, [](const std::string&, bool) {}, [](const ApiResult&) { return false; });
    tasadmin::Local l;
    l.levelId = "sylvanox_01";
    l.levelName = "Les Ruines Suspendues";
    l.category = RunCategory::AnyPercent;
    l.hash = std::string(64, 'a');
    l.shippedMs = 83900;
    page.setLocal({l});
    {
        TasCurve& c = g.tasTraining.curves().at("sylvanox_01", RunCategory::AnyPercent);
        c.versions.clear();
        TasCurvePoint s0;
        s0.kind = TasCurveKind::Start, s0.timeMs = 83900, s0.splits = p.seedSplits, s0.at = "2026-11-28T15:45:00Z";
        CHECK(c.addBest(l.hash, kSimulationVersion, s0));
        TasCurvePoint s1 = s0;
        s1.kind = TasCurveKind::Improvement, s1.timeMs = 78483, s1.trainingMs = 5299779, s1.splits = p.bestSplits;
        CHECK(c.addBest(l.hash, kSimulationVersion, s1));
    }
    page.setPreviewProgress(p);
    page.setPreviewRuns(runs);
    page.setPreviewAdvice({a1, a2});
    page.select("sylvanox_01", RunCategory::AnyPercent);
    // The tabs: « Courbe », « Carte », the seven sections, « IA ».
    for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}})
        for (Language lang : {Language::French, Language::English})
            for (int pass = 0; pass < 5; ++pass) {
                // 0: the map; 1: the map with the advice's popover; 2: section 3; 3: section 6 (its « Piste »); 4: section 1.
                r.app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                r.app.renderer().refreshOutputSize();
                i18n::setLanguage(lang);
                UIContext& ui = g.ui;
                r.app.runFrames(1);
                r.app.renderer().refreshOutputSize();
                ui.begin(r.app, 1.0f / 60.0f);
                const float W = std::min(ui.screenW() - ui.s(96), ui.s(1760)), x0 = (ui.screenW() - W) * 0.5f;
                const float bodyY = ui.s(36) + ui.s(52) + ui.s(22) + ui.s(52) + ui.s(16);
                const Rect body{x0, bodyY, W, ui.screenH() - bodyY - ui.s(64)};
                const Rect inner{body.x + ui.s(22), body.y + ui.s(18), body.w - ui.s(44), body.h - ui.s(36)};
                page.draw(inner);
                ui.end();
                const AdminTasLayout first = page.lastLayout();
                CHECK(first.mapTab == 1 && first.firstSectionTab == 2 && first.sectionTabs == 7 && first.mindTab == 9 && first.bestTab == 10 && first.tabs.size() == 11u);
                const int tab = pass <= 1 ? first.mapTab : first.firstSectionTab + (pass == 2 ? 2 : pass == 3 ? 5 : 0);
                page.setCurveTab(tab);
                if (pass == 1) page.openAdvice({4560, 640, 340, 220}, "essaie le double saut maintenu longtemps sur le premier et pas longtemps sur le deuxième, vite");
                // The level read on its thread (« Chargement de la carte… » meanwhile), drawn, its terrain baking.
                for (int f = 0; f < 600; ++f) {
                    r.app.runFrames(1);
                    ui.begin(r.app, 1.0f / 60.0f);
                    page.draw(inner);
                    page.drawTooltip();
                    ui.end();
                    if (f >= 3 && page.lastLayout().levelDrawn) break;
                    if (!page.lastLayout().levelDrawn) SDL_Delay(5);
                }
                // The frame checked (audited in English).
                r.app.runFrames(1);
                ui.begin(r.app, 1.0f / 60.0f);
                if (lang == Language::English) i18n::startAudit();
                page.draw(inner);
                page.drawTooltip();
                ui.end();
                const AdminTasLayout& L = page.lastLayout();
                const char* where = lang == Language::French ? "fr" : "en";
                if (lang == Language::English) {
                    for (const auto& fnd : i18n::auditFindings()) {
                        std::printf("  [en %.0f passe %d] %s : « %s » (%s)\n", size.x, pass, fnd.reason.c_str(), fnd.text.c_str(), fnd.part.c_str());
                        CHECK(false);
                    }
                    i18n::stopAudit();
                }
                CHECK(L.fullPage && L.levelDrawn && L.rowsDrawn == 1);
                CHECK(L.tabs.size() == 11u);
                for (size_t a = 0; a < L.tabs.size(); ++a) {
                    CHECK(L.detail.containsRect(L.tabs[a]) && L.tabs[a].bottom() <= L.map.y);
                    for (size_t b = a + 1; b < L.tabs.size(); ++b) CHECK(!overlaps(L.tabs[a], L.tabs[b]));
                }
                CHECK(L.detail.containsRect(L.map) && L.detail.containsRect(L.side) && L.map.right() <= L.side.x && L.map.w > ui.s(400) && L.map.h > ui.s(120));
                if (pass <= 1) {
                    CHECK(L.detail.containsRect(L.overview) && L.overview.y >= L.map.bottom() && L.layerToggles == 6);
                    CHECK(L.anchorsDrawn > 0 && L.sectionBorders > 0 && L.overviewTicks > 0 && L.workersDrawn >= 2 && L.thoughtsDrawn >= 1 && L.memoryDrawn >= 1 && L.adviceDrawn >= 2);
                    // 2.109: « − / + essayeurs », live, in the panel (its texts and buttons checked below with the others).
                    CHECK(!L.essayeurs.empty() && L.side.containsRect(L.essayeurs));
                    if (L.anchorsDrawn == 0 || L.memoryDrawn == 0)
                        std::printf("  [%s %.0f carte] ancres %d, bords %d, mémoire %d, conseils %d\n", where, size.x, L.anchorsDrawn, L.sectionBorders, L.memoryDrawn, L.adviceDrawn);
                } else {
                    CHECK(L.statCards == 4 && L.detail.containsRect(L.sectionCards) && L.detail.containsRect(L.timeline) && L.timeline.y >= L.map.bottom());
                    // 2.111: « plancher · meilleur · actuel », its bar and its diagnostic, between the cards and the map.
                    CHECK(!L.sectionTheory.empty() && L.detail.containsRect(L.sectionTheory) && L.sectionTheory.y >= L.sectionCards.bottom() &&
                          L.sectionTheory.bottom() <= L.map.y);
                    CHECK(L.timelineBars > 0 && L.layerToggles == 4);
                    if (L.timelineBars == 0) std::printf("  [%s %.0f section %d] barres %d\n", where, size.x, tab, L.timelineBars);
                }
                if (pass == 1) {
                    CHECK(page.adviceOpen() && L.detail.containsRect(L.popover) && L.map.containsRect(L.popover) && L.adviceChips >= 6);
                } else {
                    CHECK(L.popover.empty());
                }
                // Every text inside the page, fitted to its box, none over another nor under a button.
                for (size_t i = 0; i < L.texts.size(); ++i) {
                    const auto& tx = L.texts[i];
                    CHECK(tx.r.x >= inner.x - 0.5f && tx.r.right() <= inner.right() + 0.5f && tx.r.y >= inner.y - 0.5f && tx.r.bottom() <= inner.bottom() + 0.5f);
                    i18n::Verbatim v(tx.verbatim);
                    const float w = ui.text().measure(tx.text, tx.face, ui.s(tx.size)).x;
                    if (w > tx.r.w + 0.5f) std::printf("  [%s %.0f passe %d] « %s » : %.1f > %.1f\n", where, size.x, pass, tx.text.c_str(), w, tx.r.w);
                    CHECK(w <= tx.r.w + 0.5f);
                    if (ui.s(tx.size) > tx.r.h + 0.5f) std::printf("  [%s %.0f passe %d] « %s » trop haut : %.1f > %.1f\n", where, size.x, pass, tx.text.c_str(), ui.s(tx.size), tx.r.h);
                    CHECK(ui.s(tx.size) <= tx.r.h + 0.5f);
                    for (size_t j = i + 1; j < L.texts.size(); ++j)
                        if (overlaps(tx.r, L.texts[j].r)) {
                            std::printf("  [%s %.0f passe %d] « %s » sur « %s »\n", where, size.x, pass, tx.text.c_str(), L.texts[j].text.c_str());
                            CHECK(false);
                        }
                    for (const Rect& b : L.buttons)
                        if (overlaps(tx.r, b)) {
                            std::printf("  [%s %.0f passe %d] « %s » sous un bouton\n", where, size.x, pass, tx.text.c_str());
                            CHECK(false);
                        }
                }
                for (size_t i = 0; i < L.buttons.size(); ++i) {
                    const Rect& b = L.buttons[i];
                    CHECK(b.x >= inner.x - 0.5f && b.right() <= inner.right() + 0.5f && b.bottom() <= inner.bottom() + 0.5f);
                    for (size_t j = i + 1; j < L.buttons.size(); ++j)
                        if (overlaps(b, L.buttons[j])) {
                            std::printf("  [%s %.0f passe %d] boutons %zu et %zu l'un sur l'autre\n", where, size.x, pass, i, j);
                            CHECK(false);
                        }
                }
                if (const char* shots = std::getenv("COSMIC_TAS_MAP_SHOTS"); shots && lang == Language::English)
                    if (SDL_Surface* s = SDL_RenderReadPixels(r.app.renderer().sdl(), nullptr)) {
                        IMG_SavePNG(s, (std::string(shots) + "/map_" + std::to_string(static_cast<int>(size.x)) + "_" + std::to_string(pass) + ".png").c_str());
                        SDL_DestroySurface(s);
                    }
                if (pass == 1) {
                    // Closed (as Échap / B does): the page stays on the map.
                    page.closeAdvice();
                }
                page.setCurveTab(0);
            }
    i18n::setLanguage(Language::French);
    page.select("sylvanox_01", RunCategory::AnyPercent);
}

// 2.114 (docs/TAS.md « L'assemblage des meilleures sections »): a section's line of the assembly — the sum of the best
// sections of the runs played, the best run, this section's best, the run assembled — under its title, the parts that
// fit, measured; nothing over anything, in French and in English, at 1280 × 720 and 1920 × 1080 (no run needed: the
// progress file's numbers alone).
TEST_CASE("tas assembly: a section's line of the assembly fits at 1280 x 720 and 1920 x 1080, in French and in English") {
    TasProgress p;
    p.levelId = "sylvanox_01";
    p.phase = TasPhase::Searching;
    p.round = 3;
    p.threads = 2;
    p.bestMs = 71258;
    p.bestSplits = {9758, 24108, 34433, 45892, 55583, 68367};
    for (const char* id : {"o63", "o140", "o206", "o252", "o311", "o359"}) p.checkpoints.push_back({id, "Canopée brisée"});
    p.assembly.on = true;
    p.assembly.pool = 14;
    p.assembly.whole = 4;
    p.assembly.sectionBestMs = {9758, 14012, 10325, 11459, 9691, 12784, 2891};
    for (int64_t t : p.assembly.sectionBestMs) p.assembly.sumOfBestMs += t;
    p.assembly.bestWholeMs = 71258;
    p.assembly.assembledMs = 71142;
    p.assembly.raccordTried = 9, p.assembly.raccordOk = 2, p.assembly.repairTried = 4, p.assembly.repairOk = 1;
    MapRig r;
    GameServices& g = *r.g;
    AdminTas page(g, [](const std::string&, bool) {}, [](const ApiResult&) { return false; });
    tasadmin::Local l;
    l.levelId = "sylvanox_01";
    l.levelName = "Les Ruines Suspendues";
    l.category = RunCategory::AnyPercent;
    l.hash = std::string(64, 'a');
    page.setLocal({l});
    page.setPreviewProgress(p);
    page.select("sylvanox_01", RunCategory::AnyPercent);
    for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}})
        for (Language lang : {Language::French, Language::English})
            for (int k : {0, 3}) {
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
                ui.begin(r.app, 1.0f / 60.0f);
                page.draw(inner);
                ui.end();
                page.setCurveTab(page.lastLayout().firstSectionTab + k);
                for (int f = 0; f < 600; ++f) {
                    r.app.runFrames(1);
                    ui.begin(r.app, 1.0f / 60.0f);
                    page.draw(inner);
                    ui.end();
                    if (f >= 3 && page.lastLayout().levelDrawn) break;
                    if (!page.lastLayout().levelDrawn) SDL_Delay(5);
                }
                r.app.runFrames(1);
                ui.begin(r.app, 1.0f / 60.0f);
                if (lang == Language::English) i18n::startAudit();
                page.draw(inner);
                ui.end();
                const AdminTasLayout& L = page.lastLayout();
                const char* where = lang == Language::French ? "fr" : "en";
                if (lang == Language::English) {
                    for (const auto& fnd : i18n::auditFindings()) {
                        std::printf("  [en %.0f section %d] %s : « %s » (%s)\n", size.x, k + 1, fnd.reason.c_str(), fnd.text.c_str(), fnd.part.c_str());
                        CHECK(false);
                    }
                    i18n::stopAudit();
                }
                // The line: under the title, above the cards, its parts (at least the sum and the best run).
                CHECK(!L.assemblyBand.empty() && L.detail.containsRect(L.assemblyBand) && L.assemblyBand.bottom() <= L.sectionCards.y);
                CHECK(L.assemblyParts >= 2);
                if (size.x >= 1920) CHECK(L.assemblyParts == 4);
                for (size_t i = 0; i < L.texts.size(); ++i) {
                    const auto& tx = L.texts[i];
                    i18n::Verbatim v(tx.verbatim);
                    const float w = ui.text().measure(tx.text, tx.face, ui.s(tx.size)).x;
                    if (w > tx.r.w + 0.5f) std::printf("  [%s %.0f section %d] « %s » : %.1f > %.1f\n", where, size.x, k + 1, tx.text.c_str(), w, tx.r.w);
                    CHECK(w <= tx.r.w + 0.5f);
                    for (size_t j = i + 1; j < L.texts.size(); ++j)
                        if (overlaps(tx.r, L.texts[j].r)) {
                            std::printf("  [%s %.0f section %d] « %s » sur « %s »\n", where, size.x, k + 1, tx.text.c_str(), L.texts[j].text.c_str());
                            CHECK(false);
                        }
                    for (const Rect& b : L.buttons)
                        if (overlaps(tx.r, b)) {
                            std::printf("  [%s %.0f section %d] « %s » sous un bouton\n", where, size.x, k + 1, tx.text.c_str());
                            CHECK(false);
                        }
                }
                page.setCurveTab(0);
            }
    i18n::setLanguage(Language::French);
}

// Every text of the best tab fitted to its box, none over another nor under a button.
static void fits(const AdminTasLayout& L, UIContext& ui) {
    for (size_t i = 0; i < L.texts.size(); ++i) {
        const auto& tx = L.texts[i];
        i18n::Verbatim v(tx.verbatim);
        const float w = ui.text().measure(tx.text, tx.face, ui.s(tx.size)).x;
        if (w > tx.r.w + 0.5f) std::printf("  [meilleure course] « %s » : %.1f > %.1f\n", tx.text.c_str(), w, tx.r.w);
        CHECK(w <= tx.r.w + 0.5f);
        for (size_t j = i + 1; j < L.texts.size(); ++j)
            if (overlaps(tx.r, L.texts[j].r)) {
                std::printf("  [meilleure course] « %s » sur « %s »\n", tx.text.c_str(), L.texts[j].text.c_str());
                CHECK(false);
            }
        for (const Rect& b : L.buttons)
            if (overlaps(tx.r, b)) {
                std::printf("  [meilleure course] « %s » sous un bouton\n", tx.text.c_str());
                CHECK(false);
            }
    }
}

// 2.106 (docs/TAS.md « Meilleure course »): the best run of the trainings of this computer, played by the game,
// against the TAS the level shows today: the header says the gap, every stretch where it gains or loses is circled
// (from both replays' trajectories, never made up), per section too; nothing over anything, in French and English.
TEST_CASE("tas best run: the tab plays the best run of this computer against the TAS shown today, its gaps circled") {
    MapRig r;
    GameServices& g = *r.g;
    LevelFingerprints fps;
    const LevelFingerprint* fp = fps.get(g.content, "sylvanox_01");
    if (!fp) return;
    // The best run of this computer's trainings, slower than the TAS the level shows today: its losses circled. 2.112: both
    // of the simulation 22 (the run shipped in data/tas and the old 1:23.900 run are of the 21st) — the TAS shown,
    // tests/TasFixtures.h's (1:25.417) as a run downloaded from Cosmic Online and verified here; the best run here, the
    // first run of the training it comes from (tests/data/tas_assembly, 1:25.567), verified and written as cosmic_tas
    // writes one.
    const fs::path local = TasTraining::localRoot() / "sylvanox_01", shown = Paths::userDir() / "tas_best_shown";
    std::error_code ec;
    fs::create_directories(local, ec);
    fs::create_directories(shown / "sylvanox_01", ec);
    for (const char* f : {"ANY_PERCENT.cprz", "ANY_PERCENT.json"})
        fs::copy_file(test::tasFixtureRoot() / "sylvanox_01" / f, shown / "sylvanox_01" / f, fs::copy_options::overwrite_existing, ec);
    struct Downloaded {
        fs::path before = tasDownloadedRoot();
        ~Downloaded() { setTasDownloadedRoot(before); }
    } downloaded;
    setTasDownloadedRoot(shown);
    if (auto level = g.content.loadLevel("sylvanox_01")) {
        std::vector<InputFrame> slower;
        std::string why;
        if (tas::readSeedReplay("tests/data/tas_assembly/sylvanox_01_ANY_PERCENT.cprz", "sylvanox_01", slower, why))
            if (const tas::Verified v = tas::recordAndVerify(g.content, *level, *fp, RunCategory::AnyPercent, slower, 0); v.ok) {
                CHECK(FileUtil::writeBinary(tasReplayPath(v.record, TasTraining::localRoot()), v.bytes));
                CHECK(writeTasFile(tasFilePath("sylvanox_01", RunCategory::AnyPercent, TasTraining::localRoot()), v.record));
            }
    }
    const auto shipped = tasFor(g.content, fps, "sylvanox_01", RunCategory::AnyPercent);
    const auto mine = bestTasAmong("sylvanox_01", RunCategory::AnyPercent, fp->hash, {TasTraining::localRoot()});
    if (!shipped || !mine) {
        std::printf("  AVERTISSEMENT : les courses de tests/data (TAS affiché, course de cet ordinateur) ne sont pas de cette version : à recalculer, non testé\n");
        fs::remove_all(local, ec);
        fs::remove_all(shown, ec);
        return;
    }
    CHECK(mine->timeMs > shipped->timeMs);  // (slower: what it loses is circled)
    AdminTas page(g, [](const std::string&, bool) {}, [](const ApiResult&) { return false; });
    tasadmin::Local l;
    l.levelId = "sylvanox_01";
    l.levelName = "Les Ruines Suspendues";
    l.category = RunCategory::AnyPercent;
    l.hash = fp->hash;
    l.shippedMs = shipped->timeMs;
    page.setLocal({l});
    page.select("sylvanox_01", RunCategory::AnyPercent);
    for (Language lang : {Language::French, Language::English}) {
        i18n::setLanguage(lang);
        UIContext& ui = g.ui;
        const Rect inner{ui.s(40), ui.s(140), ui.screenW() - ui.s(80), ui.screenH() - ui.s(180)};
        r.app.runFrames(1);
        ui.begin(r.app, 1.0f / 60.0f);
        page.draw(inner);
        ui.end();
        CHECK(page.lastLayout().bestTab >= 0);
        page.setCurveTab(page.lastLayout().bestTab);
        // Read on its thread (the runs, the level, the gap), then played and drawn by the game.
        for (int f = 0; f < 900; ++f) {
            r.app.runFrames(1);
            ui.begin(r.app, 1.0f / 60.0f);
            page.draw(inner);
            page.drawTooltip();
            ui.end();
            if (f >= 3 && page.lastLayout().bestShown && page.lastLayout().bestCircles > 0) break;
            SDL_Delay(5);
        }
        r.app.runFrames(1);
        ui.begin(r.app, 1.0f / 60.0f);
        if (lang == Language::English) i18n::startAudit();
        page.draw(inner);
        page.drawTooltip();
        ui.end();
        const AdminTasLayout& L = page.lastLayout();
        if (lang == Language::English) {
            for (const auto& fnd : i18n::auditFindings()) {
                std::printf("  [en meilleure course] %s : « %s » (%s)\n", fnd.reason.c_str(), fnd.text.c_str(), fnd.part.c_str());
                CHECK(false);
            }
            i18n::stopAudit();
        }
        if (!L.bestShown || L.bestCircles == 0 || L.bestSectionRows < 7) {
            std::printf("  [meilleure course] affichée %d, cercles %d, sections %d :", L.bestShown ? 1 : 0, L.bestCircles, L.bestSectionRows);
            for (const auto& tx : L.texts) std::printf(" « %s »", tx.text.c_str());
            std::printf("\n");
        }
        CHECK(L.bestShown && L.bestCircles > 0 && L.bestSectionRows >= 7);
        CHECK(L.detail.containsRect(L.bestReplay) && L.detail.containsRect(L.bestMap) && L.detail.containsRect(L.bestTimeline) && L.detail.containsRect(L.bestSections));
        CHECK(!overlaps(L.bestReplay, L.bestMap) && !overlaps(L.bestTimeline, L.bestSections) && !overlaps(L.bestReplay, L.bestTimeline));
        bool header = false;
        for (const auto& tx : L.texts) header = header || tx.text.find("Pas encore de candidate") != std::string::npos;
        CHECK(header);  // (no training here: the best run verified on this computer, said so — 1:25.567 against 1:25.417)
        std::printf("  [%s] meilleure course : %d cercles, %d sections\n", lang == Language::French ? "fr" : "en", L.bestCircles, L.bestSectionRows);
        fits(L, ui);
    }
    // 2.109: the leading candidate of the last training of the pair (stopped): the old run up to CP3 — partial, its
    // finish estimated (its clock at CP3 plus the TAS's rest from there, as cosmic_tas does), not verified to the
    // exit —, its replay next to the progress file; the potential (the section bests) with its tooltip. Live data in
    // the game; here written as the tool writes them. At 1280 x 720 and 1920 x 1080, in French and in English.
    {
        std::string err;
        auto old = GhostStore::loadReplay(local / "ANY_PERCENT.cprz", &err);  // (the best run of this computer)
        const auto oldRun = bestTasAmong("sylvanox_01", RunCategory::AnyPercent, fp->hash, {TasTraining::localRoot()});
        CHECK(old && oldRun && oldRun->splits.size() >= 3 && shipped->splits.size() >= 3);
        if (!old || !oldRun || oldRun->splits.size() < 3 || shipped->splits.size() < 3) return;
        const fs::path progressFile = TasTraining::progressFileFor({"sylvanox_01", RunCategory::AnyPercent});
        fs::create_directories(progressFile.parent_path(), ec);
        ReplayData c = *old;
        const size_t steps = static_cast<size_t>(oldRun->splits[2].timeMs * 120 / 1000 + 24);
        c.inputs.resize(std::min(c.inputs.size(), steps));
        c.frames.resize(std::min(c.frames.size(), c.inputs.size() / 4 + 1));
        c.events.clear();
        c.checks.clear();
        c.durationMs = static_cast<uint32_t>(c.inputs.size() * 1000 / 120);
        c.levelHash = fp->hash;
        CHECK(FileUtil::writeBinary(tasCandidateFileFor(progressFile), c.encode()));
        TasProgress pr;
        pr.levelId = "sylvanox_01";
        pr.category = RunCategory::AnyPercent;
        pr.phase = TasPhase::Stopped;
        pr.threads = 2;
        pr.candidate.seq = 4;
        pr.candidate.sections = 3;
        pr.candidate.clockMs = oldRun->splits[2].timeMs;
        pr.candidate.estimateMs = oldRun->splits[2].timeMs + shipped->timeMs - shipped->splits[2].timeMs;
        pr.candidate.leadMs = shipped->timeMs - pr.candidate.estimateMs;
        pr.candidate.source = "beam";
        pr.candidate.at = tasIsoUtc(tasNowMs());
        for (int k = 0; k < 3; ++k) pr.candidate.splits.push_back(oldRun->splits[static_cast<size_t>(k)].timeMs);
        int64_t prev = 0;
        for (const TasSplit& sp : shipped->splits) pr.sectionBests.push_back({sp.timeMs - prev, "best", 1}), prev = sp.timeMs;
        pr.sectionBests.push_back({shipped->timeMs - prev, "best", 1});
        pr.sectionBests[1] = {pr.sectionBests[1].ms - 120, "trajectory", 3};
        CHECK(FileUtil::writeTextAtomic(progressFile, pr.toJson().dump() + "\n"));
        AdminTas page2(g, [](const std::string&, bool) {}, [](const ApiResult&) { return false; });
        page2.setLocal({l});
        page2.select("sylvanox_01", RunCategory::AnyPercent);
        for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}})
            for (Language lang : {Language::French, Language::English}) {
                i18n::setLanguage(lang);
                r.app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                UIContext& ui = g.ui;
                for (int f = 0; f < 3; ++f) r.app.runFrames(1);
                const Rect inner{ui.s(40), ui.s(140), ui.screenW() - ui.s(80), ui.screenH() - ui.s(180)};
                ui.begin(r.app, 1.0f / 60.0f);
                page2.draw(inner);
                ui.end();
                page2.setCurveTab(page2.lastLayout().bestTab);
                for (int f = 0; f < 900; ++f) {
                    r.app.runFrames(1);
                    ui.begin(r.app, 1.0f / 60.0f);
                    page2.draw(inner);
                    ui.end();
                    if (f >= 3 && page2.lastLayout().bestShown && page2.lastLayout().bestCircles > 0) break;
                    SDL_Delay(5);
                }
                r.app.runFrames(1);
                ui.begin(r.app, 1.0f / 60.0f);
                if (lang == Language::English) i18n::startAudit();
                page2.draw(inner);
                page2.drawTooltip();
                ui.end();
                const AdminTasLayout& L = page2.lastLayout();
                if (lang == Language::English) {
                    for (const auto& fnd : i18n::auditFindings()) {
                        std::printf("  [en candidate %.0f] %s : « %s » (%s)\n", size.x, fnd.reason.c_str(), fnd.text.c_str(), fnd.part.c_str());
                        CHECK(false);
                    }
                    i18n::stopAudit();
                }
                bool head = false, state = false, potential = false;
                for (const auto& tx : L.texts) {
                    // (the layout keeps the French source: its English checked by the audit above)
                    head = head || tx.text.find("Candidate en tête : CP3 à ") != std::string::npos;
                    state = state || tx.text.find("pas encore vérifiée jusqu'à l'arrivée") != std::string::npos;
                    potential = potential || tx.text.find("Potentiel (meilleures sections) : ") != std::string::npos;
                    if (lang == Language::English && (tx.text.find("Candidate en tête") != std::string::npos || tx.text.find("candidate en cours") != std::string::npos ||
                                                      tx.text.find("Potentiel (") != std::string::npos)) {
                        const std::string en(i18n::display(tx.text));
                        std::printf("  [en] « %s »\n", en.c_str());
                        CHECK(en.find("Leading candidate: CP3 at ") == 0 || en.find("candidate in progress — not yet verified to the exit") == 0 ||
                              en.find("Potential (best sections): ") == 0);
                    }
                }
                if (!head || !state || !potential) {
                    std::printf("  [candidate %.0f] :", size.x);
                    for (const auto& tx : L.texts) std::printf(" « %s »", tx.text.c_str());
                    std::printf("\n");
                }
                std::printf("  [%s %.0f] candidate : affichée %d, %d cercles, %d sections\n", lang == Language::French ? "fr" : "en", size.x, L.bestShown ? 1 : 0,
                            L.bestCircles, L.bestSectionRows);
                CHECK(head && state && potential);
                CHECK(L.bestShown && L.bestCircles > 0 && L.bestSectionRows >= 7);
                CHECK(!L.bestPotential.empty() && L.detail.containsRect(L.bestPotential) && !overlaps(L.bestPotential, L.bestHeader) && !overlaps(L.bestPotential, L.bestReplay));
                fits(L, ui);
            }
        r.app.setWindowSize(1280, 720);
        fs::remove(progressFile, ec);
        fs::remove(tasCandidateFileFor(progressFile), ec);
    }
    i18n::setLanguage(Language::French);
    fs::remove_all(local, ec);
    fs::remove_all(shown, ec);
}

// (docs/TAS.md « À propos de l'IA »): ADMINISTRATION › TAS › IA has a small « À propos » button; it opens a window
// that explains how the AI works, seven topics (a list at the left, the topic at the right, each with its diagram drawn
// by the renderer's primitives), at 1280 x 720 and 1920 x 1080, in French and in English: every text fitted to its box,
// none over another nor under a button, none cut, no French left in English; what is under the window does not react.
TEST_CASE("tas about: the « À propos » window of IA explains the AI in seven topics, nothing over anything, in French and in English") {
    MapRig r;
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
    p.threads = 3;
    p.round = 4;
    p.bestMs = 78483;
    p.seedMs = 83900;
    for (const char* id : {"o63", "o140", "o206", "o252", "o311", "o359"}) p.checkpoints.push_back({id, "Canopée brisée"});
    page.setPreviewProgress(p);
    page.select("sylvanox_01", RunCategory::AnyPercent);
    CHECK(!page.aboutOpen());
    const char* const topicNames[7] = {"principe", "front", "arrivée", "mémoire", "conseils", "optimise", "mots"};
    for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}})
        for (Language lang : {Language::French, Language::English}) {
            r.app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
            r.app.renderer().refreshOutputSize();
            i18n::setLanguage(lang);
            UIContext& ui = g.ui;
            const char* where = lang == Language::French ? "fr" : "en";
            auto frame = [&](bool audit) {
                r.app.runFrames(1);
                r.app.renderer().refreshOutputSize();
                ui.begin(r.app, 1.0f / 60.0f);
                if (audit) i18n::startAudit();
                const float W = std::min(ui.screenW() - ui.s(96), ui.s(1760)), x0 = (ui.screenW() - W) * 0.5f;
                const float bodyY = ui.s(36) + ui.s(52) + ui.s(22) + ui.s(52) + ui.s(16);
                const Rect body{x0, bodyY, W, ui.screenH() - bodyY - ui.s(64)};
                const Rect inner{body.x + ui.s(22), body.y + ui.s(18), body.w - ui.s(44), body.h - ui.s(36)};
                page.draw(inner);
                ui.end();
                return inner;
            };
            page.closeAbout();
            page.setCurveTab(0);
            Rect inner = frame(false);
            const int mindTab = page.lastLayout().mindTab;
            CHECK(mindTab > 0);
            page.setCurveTab(mindTab);
            inner = frame(false);
            {
                // The button, at the right of the sub-tabs of « IA », over nothing.
                const AdminTasLayout& L = page.lastLayout();
                CHECK(!L.aboutButton.empty() && inner.containsRect(L.aboutButton) && L.mindSubTabs.size() == 2u);
                for (const Rect& s : L.mindSubTabs) CHECK(!overlaps(L.aboutButton, s) && s.right() <= L.aboutButton.x + 0.5f);
                bool listed = false;
                for (const Rect& b : L.buttons) listed = listed || (std::abs(b.x - L.aboutButton.x) < 0.5f && std::abs(b.y - L.aboutButton.y) < 0.5f);
                CHECK(listed);
                CHECK(!page.aboutOpen() && L.about.empty());
            }
            page.openAbout(0);
            CHECK(page.aboutOpen() && page.capturesKeys());
            frame(false);
            for (int topic = 0; topic < AdminTas::kAboutTopics; ++topic) {
                page.setAboutTopic(topic);
                frame(false);  // (the size found for the text, once)
                const bool english = lang == Language::English;
                frame(english);
                const AdminTasLayout& L = page.lastLayout();
                if (english) {
                    for (const auto& fnd : i18n::auditFindings()) {
                        std::printf("  [en %.0f sujet %s] %s : « %s » (%s)\n", size.x, topicNames[topic], fnd.reason.c_str(), fnd.text.c_str(), fnd.part.c_str());
                        CHECK(false);
                    }
                    i18n::stopAudit();
                }
                CHECK(page.aboutOpen() && L.aboutTopic == topic);
                const Rect screen{0.0f, 0.0f, ui.screenW(), ui.screenH()};
                CHECK(screen.containsRect(L.about) && L.about.containsRect(L.aboutNav) && L.about.containsRect(L.aboutBody) && L.about.containsRect(L.aboutClose));
                CHECK(L.aboutTopics.size() == 7u && L.aboutBody.x >= L.aboutNav.right() && L.aboutBody.w > ui.s(500) && L.aboutBody.h > ui.s(400));
                for (const Rect& t : L.aboutTopics) CHECK(L.aboutNav.containsRect(t));
                CHECK(L.buttons.size() == 8u);  // the seven topics and « Fermer »: nothing of the page under the window
                CHECK(L.aboutFont >= 10.0f);
                int inBody = 0;
                for (size_t i = 0; i < L.texts.size(); ++i) {
                    const auto& tx = L.texts[i];
                    CHECK(L.about.containsRect(tx.r));
                    if (L.aboutBody.containsRect(tx.r)) ++inBody;
                    i18n::Verbatim v(tx.verbatim);
                    const float w = ui.text().measure(tx.text, tx.face, ui.s(tx.size)).x;
                    if (w > tx.r.w + 0.5f) std::printf("  [%s %.0f sujet %s] « %s » : %.1f > %.1f\n", where, size.x, topicNames[topic], tx.text.c_str(), w, tx.r.w);
                    CHECK(w <= tx.r.w + 0.5f);
                    CHECK(ui.s(tx.size) <= tx.r.h + 0.5f);
                    // Nothing cut (« … »).
                    if (tx.text.size() >= 3 && tx.text.compare(tx.text.size() - 3, 3, "…") == 0) {
                        std::printf("  [%s %.0f sujet %s] « %s » coupé\n", where, size.x, topicNames[topic], tx.text.c_str());
                        CHECK(false);
                    }
                    for (size_t j = i + 1; j < L.texts.size(); ++j)
                        if (overlaps(tx.r, L.texts[j].r)) {
                            std::printf("  [%s %.0f sujet %s] « %s » sur « %s »\n", where, size.x, topicNames[topic], tx.text.c_str(), L.texts[j].text.c_str());
                            CHECK(false);
                        }
                    for (const Rect& b : L.buttons)
                        if (overlaps(tx.r, b) && !b.containsRect(tx.r)) {
                            std::printf("  [%s %.0f sujet %s] « %s » sous un bouton\n", where, size.x, topicNames[topic], tx.text.c_str());
                            CHECK(false);
                        }
                }
                CHECK(inBody >= 4);
                for (size_t i = 0; i < L.buttons.size(); ++i)
                    for (size_t j = i + 1; j < L.buttons.size(); ++j) CHECK(!overlaps(L.buttons[i], L.buttons[j]));
                if (topic <= 4) {
                    // The diagram: drawn with rects, lines and triangles, inside the area.
                    CHECK(!L.aboutDiagram.empty() && L.aboutBody.containsRect(L.aboutDiagram) && L.aboutShapes >= 8);
                    if (L.aboutShapes < 8) std::printf("  [%s %.0f sujet %s] formes %d\n", where, size.x, topicNames[topic], L.aboutShapes);
                }
                if (const char* shots = std::getenv("COSMIC_TAS_ABOUT_SHOTS"); shots && lang == Language::English)
                    if (SDL_Surface* s = SDL_RenderReadPixels(r.app.renderer().sdl(), nullptr)) {
                        IMG_SavePNG(s, (std::string(shots) + "/about_" + std::to_string(static_cast<int>(size.x)) + "_" + std::to_string(topic) + ".png").c_str());
                        SDL_DestroySurface(s);
                    }
            }
            // The window is closed by « Fermer » / Échap / B (the page behind then reacts again).
            page.closeAbout();
            frame(false);
            CHECK(!page.aboutOpen() && page.lastLayout().about.empty() && !page.capturesKeys());
        }
    r.app.setWindowSize(1280, 720);
    i18n::setLanguage(Language::French);
}

// 2.111.1 (docs/TAS.md « Le plancher »): what a section's floor counts and ignores, under the pointer, in lines cut
// between words that each fit the tooltip's widest (never shortened), in French and in English.
TEST_CASE("tas floor: its explanation in lines that fit the tooltip, never shortened, in French and in English") {
    MapRig r;
    GameServices& g = *r.g;
    const std::string text = "Le plus court possible avec les pouvoirs déjà obtenus, l'énergie et les recharges ; ignore les ennemis et les plateformes à attendre.";
    for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}})
        for (Language lang : {Language::French, Language::English}) {
            r.app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
            r.app.renderer().refreshOutputSize();
            i18n::setLanguage(lang);
            UIContext& ui = g.ui;
            charts::Tip tip;
            charts::tipParagraph(ui, tip, text);
            CHECK(!tip.rows.empty() && tip.rows.size() <= 4);
            std::string joined;
            for (const auto& row : tip.rows) {
                CHECK(ui.text().measure(row.label, FontFace::Body, ui.s(charts::fz(ui, 13))).x <= ui.screenW() * 0.45f - ui.s(6) + 0.5f);
                joined += (joined.empty() ? "" : " ") + row.label;
            }
            CHECK(joined == i18n::tr(text));  // (every word, in order: nothing cut off)
            if (lang == Language::English) CHECK(joined.find("shortest") != std::string::npos);
        }
    r.app.setWindowSize(1280, 720);
    i18n::setLanguage(Language::French);
}
