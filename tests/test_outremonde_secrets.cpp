// 2.243 (tools/levelgen/outremonde_secrets.py): the nooks only a form of Nova reaches, in the rooms of every file of the
// world. For each one the generator lists (metadata.outremonde.passages, « secret »): Nova reaches its mouth, nothing
// behind it (the way finder, every power of the world); in the game, Nova walking in takes nothing, the form takes all.
// Mini's are walked by tests/test_outremonde_formes.cpp as well (the first file).
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/input/InputTypes.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/levels/LevelAnalyzer.h"
#include "game/outremonde/Formes.h"
#include "game/outremonde/Monde.h"
#include "game/outremonde/Outremonde.h"
#include "tests/TestFramework.h"

using namespace cosmic;
using outremonde::Forme;
using outremonde::formeBit;

namespace {
constexpr float kDt = 1.0f / 120.0f;
constexpr uint32_t kJump = 1u << static_cast<int>(Action::Jump);

ContentDatabase& content() {
    static ContentDatabase c;
    static bool loaded = false;
    if (!loaded) {
        c.reload();
        loaded = true;
    }
    return c;
}

struct World {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    World() { res.init(nullptr, &audio); }
    GameWorld& make(const LevelData& level) {
        WorldServices s{res, audio, content(), nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Play);
        w->load(level);
        return *w;
    }
};

InputFrame frame(int mx, int my = 0, uint32_t held = 0, uint32_t pressed = 0) {
    InputFrame f;
    f.moveX = static_cast<int8_t>(mx * 127);
    f.moveY = static_cast<int8_t>(my * 127);
    f.held = held;
    f.pressed = pressed;
    if (mx > 0) f.held |= 1u << static_cast<int>(Action::MoveRight);
    if (mx < 0) f.held |= 1u << static_cast<int>(Action::MoveLeft);
    if (my > 0) f.held |= 1u << static_cast<int>(Action::MoveDown);
    return f;
}

void run(GameWorld& w, int frames, const InputFrame& f = {}) {
    for (int i = 0; i < frames; ++i) stepWorld(w, f, kDt);
}

struct Secret {
    std::string forme, kind, dans;
    Vec2 mouth;
    int dir = 0;
    Rect rect;
    int shards = 0, hearts = 0;
};

std::vector<Secret> secrets(const LevelData& l) {
    std::vector<Secret> out;
    const Json list = jfield(jfield(l.metadata, "outremonde"), "passages");
    if (!list.is_array()) return out;
    for (const Json& p : list) {
        const Json m = jfield(p, "mouth"), r = jfield(p, "rect");
        if (!p.contains("secret") || !m.is_array() || m.size() != 2 || !r.is_array() || r.size() != 4) continue;
        Secret s{jstr(p, "forme"), jstr(p, "kind"), jstr(p, "dans"), {m[0].get<float>(), m[1].get<float>()}, jget<int>(p, "dir", 0),
                 {r[0].get<float>(), r[1].get<float>(), r[2].get<float>(), r[3].get<float>()}};
        for (const LevelObject& o : l.objects)
            if (outremonde::keptOnceTaken(o) && s.rect.contains(o.rect.center())) {
                s.shards += o.type == "shard";
                s.hearts += o.type == "heart_container";
            }
        out.push_back(s);
    }
    return out;
}

/// The files of the world (data/outremonde/monde.json), each as the game reads it.
std::vector<std::string> fichiers() {
    std::vector<std::string> out{outremonde::kLevelFile};
    const outremonde::Monde monde = outremonde::Monde::lire();
    for (size_t i = 1; i < monde.fichiers.size(); ++i) out.push_back(monde.fichiers[i].fichier);
    return out;
}

/// The form takes what waits behind: its own way in, from the mouth.
void enter(GameWorld& w, const Secret& s, int frames) {
    Player& p = w.player();
    const int d = s.dir;
    if (s.forme == "helico") {  // its rotor, lifting her beside the dust, blows it away; she lands and walks in
        run(w, 70, frame(0, 0, kJump, kJump));
        run(w, 240);
    }
    if (s.forme == "boule") {  // her run-up as the player takes it: from the step at the top of her gutter (11.5 tiles back from
        // the mouth, two tiles high), down its slope, then at the flap. Backing up along the slope is not enough: rolled
        // from its middle she can stay just under kFlapSpeed and bounce (nuages_2, 8840, 107072).
        w.startAt({s.mouth.x - static_cast<float>(d) * 184.0f, s.mouth.y - 32.0f});
        p.setFormes(w, formeBit(Forme::Boule), Forme::Boule);
        run(w, 40);
    }
    for (int n = 0; n < frames; ++n) stepWorld(w, frame(d), kDt);
    if (s.forme == "ombre") {  // 2.251: the Ombre takes nothing and no lamp melts her in a hidden chamber: at its back she
        // lets go of the form as the player does (the wheel let go at its centre: Nova), and walks back to the grate
        const uint32_t form = 1u << InputFrame::kFormBit;
        stepWorld(w, frame(0, 0, form, form), kDt);
        run(w, 6, frame(0, 0, form));
        InputFrame up;
        up.released = form;
        stepWorld(w, up, kDt);
        run(w, 600, frame(-d));
    }
}
}  // namespace

TEST_SLICED("secrets: every nook of a form — Nova reaches its mouth, never what is behind; the form takes all of it") {
    int total = 0, walked = 0;
    size_t fileAt = 0, nookAt = 0;  // the shares of --jobs: each file's ways for one process, each nook's walk for one
    std::vector<std::string> suited;  // the regions whose first file holds the lava suit (« combinaison »)
    const auto region = [](const std::string& f) { return f.substr(0, f.find_first_of("_.", f.rfind('/') + 1)); };
    for (const std::string& file : fichiers()) {
        std::string err;
        auto lv = outremonde::loadLevel(&err, file.c_str());
        if (!lv) {
            std::printf("  %s illisible : %s\n", file.c_str(), err.c_str());
            continue;
        }
        LevelData& l = *lv;
        // 2.248: the next files of the Forge noyée (its rooms under the lava) are walked with the suit found in its first one.
        for (const LevelObject& o : l.objects)
            if (o.type == "om_objet" && o.propStr("objet") == "combinaison") suited.push_back(region(file));
        LevelAnalyzerOptions opt;
        if (std::find(suited.begin(), suited.end(), region(file)) != suited.end()) opt.extraPowers = {kLavaSuitPower};
        const std::vector<Secret> ss = secrets(l);
        total += static_cast<int>(ss.size());
        if (ss.empty()) continue;
        const bool ways = cosmic::test::mine(fileAt++);
        std::vector<bool> walk(ss.size());
        for (size_t i = 0; i < ss.size(); ++i) walk[i] = cosmic::test::mine(nookAt++);
        if (!ways && std::find(walk.begin(), walk.end(), true) == walk.end()) continue;
        // The way finder: from each mouth (and from the start of the file, when it has one) nothing behind is reached.
        const LevelObject* start = nullptr;
        for (const LevelObject& o : l.objects)
            if (o.type == "player_start") start = &o;
        std::vector<Vec2> targets;
        for (const Secret& s : ss) targets.push_back(s.mouth + Vec2{0.0f, -2.0f});
        std::vector<std::pair<size_t, Vec2>> behind;
        for (size_t i = 0; i < ss.size(); ++i)
            for (const LevelObject& o : l.objects)
                if (outremonde::keptOnceTaken(o) && ss[i].rect.contains(o.rect.center())) {
                    behind.push_back({i, o.rect.center()});
                    targets.push_back(o.rect.center());
                }
        if (start && ways) {
            // With the suit, and without it: the analyzer swims the lava she wears it in, no longer riding her mount on top of it
            // (forge_2, a helico well at 3256, 189024): a way found either way is hers.
            const Vec2 feet{start->rect.center().x, start->rect.bottom()};
            std::vector<float> routes = routesFrom(l, content(), feet, targets);
            if (!opt.extraPowers.empty()) {
                const std::vector<float> suit = routesFrom(l, content(), feet, targets, opt);
                for (size_t i = 0; i < routes.size(); ++i) routes[i] = std::min(routes[i], suit[i]);
            }
            for (size_t i = 0; i < ss.size(); ++i) {
                if (!ss[i].dans.empty()) continue;  // inside another nook: its mouth is behind that one's door
                if (!std::isfinite(routes[i]))
                    std::printf("  %s : bouche hors d'atteinte, %s (%s) en (%.0f, %.0f)\n", file.c_str(), ss[i].forme.c_str(), ss[i].kind.c_str(),
                                ss[i].mouth.x, ss[i].mouth.y);
                CHECK(std::isfinite(routes[i]));
            }
            for (size_t k = 0; k < behind.size(); ++k) {
                const bool open = std::isfinite(routes[ss.size() + k]);
                if (open) std::printf("  %s : à la portée de Nova, derrière %s en (%.0f, %.0f)\n", file.c_str(), ss[behind[k].first].forme.c_str(),
                                      behind[k].second.x, behind[k].second.y);
                CHECK(!open);
            }
        }
        // The game itself: from each mouth, Nova takes nothing; the form takes all.
        std::erase_if(l.objects, [](const LevelObject& o) { return o.type == "enemy"; });  // the walk only
        World env;
        GameWorld& w = env.make(l);
        Player& p = w.player();
        run(w, 30);
        for (size_t i = 0; i < ss.size(); ++i) {
            if (!walk[i]) continue;
            const Secret& s = ss[i];
            CHECK(s.shards + s.hearts >= 1);
            const Forme f = outremonde::formeFromId(s.forme);
            CHECK(f != Forme::Count);
            if (f == Forme::Count || s.forme == "poisson" || s.forme == "ressort") {
                std::printf("  %s : %s, pas de marche pour cette forme (encore)\n", file.c_str(), s.forme.c_str());
                continue;
            }
            p.setFormes(w, 0, Forme::Nova);
            w.startAt(s.mouth);
            run(w, 20);
            const int before = w.stats().shards, maxBefore = p.maxHealth();
            run(w, 400, frame(s.dir));
            run(w, 120, frame(s.dir, 1));
            if (w.stats().shards != before || s.rect.contains(p.box.center()))
                std::printf("  %s : Nova entre dans %s (%s) en (%.0f, %.0f) : %d fragments ; elle est en (%.0f, %.0f)\n", file.c_str(), s.forme.c_str(),
                            s.kind.c_str(), s.mouth.x, s.mouth.y, w.stats().shards - before, p.box.center().x, p.box.bottom());
            CHECK(w.stats().shards == before);
            CHECK(!s.rect.contains(p.box.center()));
            CHECK(p.maxHealth() == maxBefore);
            w.startAt(s.mouth);
            p.setFormes(w, formeBit(f), f);
            run(w, 40);
            CHECK(p.forme() == f);
            enter(w, s, 1800);
            const bool all = w.stats().shards == before + s.shards && p.maxHealth() == maxBefore + s.hearts;
            if (!all)
                std::printf("  %s : %s (%s) en (%.0f, %.0f) : %d/%d fragments, %d/%d cœurs ; elle est en (%.0f, %.0f)\n", file.c_str(), s.forme.c_str(),
                            s.kind.c_str(), s.mouth.x, s.mouth.y, w.stats().shards - before, s.shards, p.maxHealth() - maxBefore, s.hearts,
                            p.box.center().x, p.box.bottom());
            CHECK(all);
            CHECK(p.alive());
            ++walked;
        }
    }
    std::printf("  recoins des formes : %d, %d parcourus\n", total, walked);
}

TEST_CASE("secrets: every nook hidden — a secret wall of the room's own rock over each chamber, the Boule's run-up not drawn") {
    int facades = 0, rigoles = 0, pleines = 0;
    for (const std::string& file : fichiers()) {
        std::string err;
        auto lv = outremonde::loadLevel(&err, file.c_str());
        if (!lv) continue;
        const LevelData& l = *lv;
        const std::vector<Secret> ss = secrets(l);
        for (const Secret& s : ss) {
            if (s.kind == "dalle") continue;  // the Ressort's slab: open to the sky, no inside to hide
            char id[64];
            std::snprintf(id, sizeof id, "facade_%d_%d", static_cast<int>(s.rect.x), static_cast<int>(s.rect.y));
            const LevelObject* f = nullptr;
            for (const LevelObject& o : l.objects)
                if (o.id == id) f = &o;
            if (!f) std::printf("  %s : %s (%s) en (%.0f, %.0f) sans façade\n", file.c_str(), s.forme.c_str(), s.kind.c_str(), s.rect.x, s.rect.y);
            CHECK(f != nullptr);
            if (!f) continue;
            ++facades;
            // A secret wall (2.174): no collision, see-through while Nova is behind it, over the whole chamber.
            CHECK(f->type == "solid");
            CHECK(f->rect == s.rect);
            CHECK(!f->prop<bool>("collision", true));
            CHECK(f->prop<bool>("secret", false));
            // Of the rock around it: never the box's stone, and the material of a real wall close by.
            const std::string mat = f->propStr("material");
            CHECK(!mat.empty() && mat != "ruin_stone");
            bool rock = false;
            for (const LevelObject& o : l.objects)
                rock = rock || (&o != f && o.type == "solid" && o.prop<bool>("collision", true) && o.propStr("material") == mat &&
                                o.rect.intersects(s.rect.expanded(64.0f)));
            if (!rock) std::printf("  %s : façade %s en %s, aucune roche de cette matière autour\n", file.c_str(), id, mat.c_str());
            CHECK(rock);
        }
        // The Boule's run-up in front of a nook is not drawn before a Boule has rolled on it.
        for (const LevelObject& o : l.objects) {
            if (o.type != "om_gouttiere") continue;
            bool devant = false;
            // The nook's own gutter (outremonde_secrets.rigole): a « pente » 8 tiles long and 2 high, on the floor of the mouth,
            // within 13 tiles of it. The Boule's courses of the regions (loopings, great slopes) stay drawn: they are no secret.
            const bool rigole = o.propStr("style", "pente") == "pente" && o.rect.w == 128.0f && o.rect.h == 32.0f;
            for (const Secret& s : ss)
                devant = devant || (rigole && s.forme == "boule" && o.rect.bottom() == s.mouth.y &&
                                    std::abs(o.rect.center().x - s.mouth.x) <= 13.0f * 16.0f);
            if (!devant) continue;
            ++rigoles;
            CHECK(o.prop<bool>("camoufle", false));
        }
        // A chamber filled with a barrier, its treasure inside (the buried rooms of the Sables, the burrows of the
        // galeries): the barrier camouflaged, a façade over it. And no lamp under a façade: it would shine through the rock.
        std::vector<const LevelObject*> faces;
        for (const LevelObject& o : l.objects)
            if (o.id.rfind("facade_", 0) == 0) faces.push_back(&o);
        std::vector<Vec2> tresors;
        for (const LevelObject& o : l.objects)
            if (o.type == "shard" || o.type == "heart_container") tresors.push_back(o.rect.center());
        static const char* const kBarrieres[] = {"crevice", "soft_earth", "om_battant", "cracked_wall", "om_grille", "om_poussiere"};
        for (const LevelObject& b : l.objects) {
            if (std::find_if(std::begin(kBarrieres), std::end(kBarrieres), [&](const char* t) { return b.type == t; }) == std::end(kBarrieres))
                continue;
            bool garnie = false;
            for (const Vec2& c : tresors) garnie = garnie || b.rect.contains(c);
            if (!garnie) continue;
            ++pleines;
            bool face = false;
            for (const LevelObject* f : faces) face = face || f->rect == b.rect;
            if (!face || !b.prop<bool>("camoufle", false))
                std::printf("  %s : %s %s plein d'éclats, %s\n", file.c_str(), b.type.c_str(), b.id.c_str(), face ? "pas camouflé" : "sans façade");
            CHECK(face);
            CHECK(b.prop<bool>("camoufle", false));
        }
        for (const LevelObject& o : l.objects) {
            if (o.type != "light") continue;
            bool sous = false;
            for (const LevelObject* f : faces) sous = sous || f->rect.contains(o.rect.center());
            if (sous) std::printf("  %s : lampe %s sous une façade\n", file.c_str(), o.id.c_str());
            CHECK(!sous);
        }
    }
    std::printf("  façades : %d, rigoles camouflées : %d, chambres pleines : %d\n", facades, rigoles, pleines);
    CHECK(facades > 0);
}
