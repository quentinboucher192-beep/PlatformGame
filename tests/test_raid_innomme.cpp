// Raid 2 « L'HORLOGER », its end (docs/HORLOGER.md « La Montée, l'Horloger et l'Innommé »): the final route (la Montée vers
// l'atelier, its two zones, sealed in the Dôme until the six guardians fall), the local test's six guardians marked fallen
// and its order of the worlds, the Dôme's centre (its panel, its button of the test: nothing overlaps, in French and in
// English), the four films of the end (read in both languages, in the films' lists with their thumbnails, unlocked for the
// player once seen, merged from either side), the Innommé's fight (one phase per world in the order they were repaired,
// then the last one; the same steps give the same digest) and the simulated players' whole route: they climb la Montée,
// then push l'Innommé back in the workshop.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/achievements/Achievements.h"
#include "game/content/BossStories.h"
#include "game/content/ContentDatabase.h"
#include "game/cosmetics/Collection.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/ProgressMerge.h"
#include "game/online/Raids.h"
#include "game/raid/Gigaboss.h"
#include "game/raid/Horloger.h"
#include "game/raid/InnommeRoutine.h"
#include "game/raid/RaidBranch.h"
#include "game/raid/RaidRun.h"
#include "game/raid/RaidSheets.h"
#include "game/raid/RaidTest.h"
#include "tests/TestFramework.h"
#include "ui/screens/FilmCatalog.h"
#include "ui/screens/HorlogerDome.h"
#include "ui/screens/HorlogerFilm.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;
using namespace cosmic::raid;

namespace {

struct Svc {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    Svc() {
        content.reload();
        res.init(nullptr, &audio);
    }
    WorldServices ws() { return WorldServices{res, audio, content, nullptr, 0.0f, 1.0f}; }
};

struct Rig {
    Application app;
    std::unique_ptr<GameServices> g;
    Rig() {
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
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->progression.asterionFilmSeen = true;
        app.pushScene(makeMainMenu(*g));
        app.runFrames(2);
    }
    ~Rig() { app.shutdown(); }
};

bool inside(const Rect& a, const Rect& b) { return a.x >= b.x - 0.5f && a.y >= b.y - 0.5f && a.right() <= b.right() + 0.5f && a.bottom() <= b.bottom() + 0.5f; }
bool overlaps(const Rect& a, const Rect& b) { return a.w > 0.0f && b.w > 0.0f && a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f; }

/// The local test's state of the raid, emptied (each test starts from a session that did nothing).
void resetLocal() {
    localMasks().clear();
    localRepairs().clear();
    localSixFallen() = false;
}

const Branch& montee() {
    static const Branch* b = Branch::byId(kInnommePart);
    CHECK(b != nullptr);
    return *b;
}

int envOr(const char* name, int fallback) {
    const char* v = std::getenv(name);
    return v && *v ? std::atoi(v) : fallback;
}

}  // namespace

TEST_CASE("innomme (raid 2): la Montée vers l'atelier — two zones (the climb without ambush, then the workshop and its fight), sealed until the six guardians fall") {
    const Horloger* h = Horloger::builtin();
    CHECK(h != nullptr);
    if (!h) return;
    const Branch& b = montee();
    CHECK(b.horloger());
    CHECK(b.zones.size() == 2);
    CHECK(b.zone(1) != nullptr && !b.zone(1)->boss);
    CHECK(b.zone(2) != nullptr && b.zone(2)->boss);
    CHECK(b.objectiveIndex("montee_innomme") >= 0);
    for (const ObjectiveInfo& o : b.objectives) CHECK(o.role != "ambush");  // no ambush
    CHECK(h->finalDir == "montee");
    CHECK(h->finalOpen);
    // Its trial arena (the administrators' test, the simulated players' measure).
    CHECK(Branch::builtin("innomme") != nullptr);

    // Sealed while a guardian stands; the local test's « six gardiens tombés » opens it.
    resetLocal();
    DomeState d = localDome(*h, localMasks());
    CHECK(!d.finalOpen);
    CHECK(d.innomme == InnommeState::Sealed);
    markSixFallen(*h);
    d = localDome(*h, localMasks());
    CHECK(d.fallen == 6);
    CHECK(d.finalOpen);
    CHECK(d.innomme == InnommeState::Open);
    for (const DomeWorld& w : d.worlds) CHECK(w.boss == BossState::Fallen);
    // The order of the Innommé's phases: the worlds repaired in the session first, then the others by the hours; each once.
    resetLocal();
    noteLocalRepair("horloger_forge", true);
    noteLocalRepair("horloger_serre", true);
    const std::vector<int> order = localOrder(*h);
    CHECK(order.size() == 6);
    CHECK(std::set<int>(order.begin(), order.end()).size() == 6);
    CHECK(order[0] == h->indexOf("horloger_forge"));
    CHECK(order[1] == h->indexOf("horloger_serre"));
    // Pushed back: the Montée's objective done.
    markSixFallen(*h);
    localMasks()[kInnommePart] = 1u << b.objectiveIndex("montee_innomme");
    CHECK(localDome(*h, localMasks()).innomme == InnommeState::Pushed);
    resetLocal();
}

TEST_CASE("innomme Dôme: its centre (the final route, l'Innommé, the test's button) never overlaps, inside 1280 x 720 and 1920 x 1080, in French and in English") {
    Rig rig;
    GameServices& g = *rig.g;
    const Horloger* h = Horloger::builtin();
    CHECK(h != nullptr);
    if (!h) return;
    resetLocal();
    std::vector<DomeState> states;
    states.push_back(localDome(*h, localMasks()));  // sealed
    markSixFallen(*h);
    states.push_back(localDome(*h, localMasks()));  // open
    localMasks()[kInnommePart] = 1u << montee().objectiveIndex("montee_innomme");
    states.push_back(localDome(*h, localMasks()));  // pushed back
    resetLocal();
    for (DomeState& d : states) d.local = true;
    // Its panel: the route's state, l'Innommé's, its seven phases.
    const std::vector<std::string> lines = horlogerdome::panelLines(states[1], horlogerdome::coreIndex(states[1]));
    int phases = 0;
    for (const std::string& l : lines) phases += l.rfind("Phase ", 0) == 0 ? 1 : 0;
    CHECK(phases == 7);
    for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}})
        for (Language lang : {Language::French, Language::English}) {
            rig.app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
            rig.app.renderer().refreshOutputSize();
            i18n::setLanguage(lang);
            rig.app.runFrames(1);
            UIContext& ui = g.ui;
            ui.begin(rig.app, 1.0f / 60.0f);
            const float W = ui.screenW(), H = ui.screenH();
            const Rect screen{0, 0, W, H};
            for (const DomeState& d : states) {
                const horlogerdome::Layout l = horlogerdome::layout(ui, d, horlogerdome::coreIndex(d), W, H);
                for (const Rect& r : {l.title, l.note, l.core, l.panel, l.keys}) CHECK(inside(r, screen));
                CHECK(inside(l.enter, l.panel) && inside(l.back, l.panel));
                CHECK(!overlaps(l.enter, l.back));
                CHECK(l.admin.w > 0.0f);  // the local test: « Marquer les six gardiens tombés (test) »
                CHECK(inside(l.admin, l.panel));
                CHECK(!overlaps(l.admin, l.enter) && !overlaps(l.admin, l.back));
                CHECK(!l.rows.empty());
                for (size_t i = 0; i < l.rows.size(); ++i) {
                    CHECK(inside(l.rows[i], l.panel));
                    CHECK(l.rows[i].bottom() <= l.admin.y + 0.5f);
                    if (i > 0) CHECK(l.rows[i].y >= l.rows[i - 1].bottom() - 0.5f);
                }
            }
            ui.end();
        }
    i18n::setLanguage(Language::French);
}

TEST_CASE("innomme films: the four films of the end read in French and in English, in the films' lists with their thumbnails, unlocked once seen") {
    Rig rig;
    GameServices& g = *rig.g;
    CHECK(horlogerfilm::ids().size() == 4);
    for (const std::string& id : horlogerfilm::ids()) {
        auto f = horlogerfilm::film(id);
        if (!f) {
            std::string err;
            story::loadFilm(Paths::dataDir() / "raids" / (id + ".json"), &err);
            std::printf("  %s : %s\n", id.c_str(), err.c_str());
        }
        CHECK(f != nullptr);
        if (!f) continue;
        CHECK(!f->title.empty());
        CHECK(f->shots.size() >= 2);
        const float len = story::duration(*f);
        CHECK(len >= 14.0f);
        CHECK(len <= 40.0f);
        for (const StoryShot& s : f->shots) CHECK(s.stage.has_value());  // each shot an animated scene, never a still with text
        i18n::setLanguage(Language::English);
        CHECK(i18n::tr(f->title) != f->title);
        for (const StoryShot& s : f->shots)
            if (!s.text.empty()) CHECK(i18n::tr(s.text) != s.text);
        i18n::setLanguage(Language::French);
        CHECK(horlogerfilm::bit(id) != 0);
    }
    // The revelation says the Horloger's three lines; after the credits, « Tic. Tac. À SUIVRE. ».
    std::string all;
    for (const std::string& id : horlogerfilm::ids())
        if (auto f = horlogerfilm::film(id))
            for (const StoryShot& s : f->shots) {
                all += s.text + "\n";
                for (const StoryTitle& t : s.titles) all += t.text + "\n";
            }
    for (const char* line : {"Vous avez donc réussi à remonter jusqu'ici…", "Vous avez détruit mes six Gardiens.",
                             "Alors vous ne comprenez toujours pas ce que vous avez libéré.", "Six mondes remis en marche… Il ne reste plus que la mienne.",
                             "Tic. Tac.", "À SUIVRE."})
        CHECK(all.find(line) != std::string::npos);
    // In ADMINISTRATION › Films (each plays) and in the player's Collection, locked until seen.
    g.progression.horlogerFilms = 0;
    int listed = 0;
    for (bool player : {false, true})
        for (const FilmEntry& e : filmCatalog(g, player)) {
            if (e.id.rfind("horloger_innomme_", 0) != 0) continue;
            ++listed;
            CHECK(FileUtil::exists(Paths::assetsDir() / e.thumb));
            CHECK(e.seconds > 10.0f);
            CHECK(e.unlocked == !player);
            if (!player) CHECK(makeFilmScene(g, e) != nullptr);
        }
    CHECK(listed == 8);
    g.progression.horlogerFilms = horlogerfilm::bit("horloger_innomme_victoire") | horlogerfilm::bit("horloger_innomme_generique");
    for (const FilmEntry& e : filmCatalog(g, true))
        if (e.id.rfind("horloger_innomme_", 0) == 0) CHECK(e.unlocked == (e.id == "horloger_innomme_victoire" || e.id == "horloger_innomme_generique"));
    // An automated run never stops for them (headless): the end screen comes at once, nothing is written.
    g.progression.horlogerFilms = 0;
    bool done = false;
    horlogerfilm::playVictory(g, true, [&done] { done = true; });
    CHECK(done);
    CHECK(!horlogerfilm::playArrival(g, true));
    // Seen on either side, never lost by a copy.
    const Json merged = mergeProgressJson(Json{{"horlogerFilms", 3}}, Json{{"horlogerFilms", 12}});
    CHECK(merged.value("horlogerFilms", 0) == 15);
}

TEST_CASE("innomme fight: one phase per world in the order they were repaired, then the last one; the same steps give the same digest") {
    Svc s;
    const Branch* trial = Branch::builtin("innomme");
    CHECK(trial != nullptr);
    if (!trial) return;
    const std::vector<int> order{2, 0, 5, 1, 4, 3};
    uint64_t digests[2] = {0, 0};
    for (int run = 0; run < 2; ++run) {
        RaidRun::Test t;
        t.on = true;
        t.players = 8;
        t.invincible = true;
        TestSession session(s.ws(), *trial, t);
        session.setAdminSeated(false);
        session.setFreeSeatPlayed(true);
        session.setBotsInvincible(true);
        session.setSkill(BotSkill::Expert);
        session.setBotSeed(7);
        session.run().setWorldOrder(order);
        CHECK(session.begin(1));
        CHECK(session.run().gigaboss().present());
        CHECK(session.run().gigaboss().worldOrder() == order);
        std::vector<int> laws;
        for (int k = 0; k < 90 * kSimHz; ++k) {
            session.step(InputFrame{});
            const auto* r = dynamic_cast<const InnommeRoutine*>(session.run().gigaboss().routine());
            CHECK(r != nullptr);
            if (!r) break;
            if (r->law() >= 0 && (laws.empty() || laws.back() != r->law())) laws.push_back(r->law());  // -1: not begun yet
        }
        CHECK(!laws.empty());
        if (!laws.empty()) CHECK(laws.front() == order.front());  // its first phase: the first world repaired
        for (size_t i = 0; i < laws.size() && i < order.size(); ++i) CHECK(laws[i] == order[i]);
        digests[run] = session.run().hash();
    }
    CHECK(digests[0] == digests[1]);
}

TEST_CASE("innomme simulated raid: 8 simulated players (Expert) climb la Montée without ambush, reach the workshop and push l'Innommé back") {
    Svc s;
    const Branch& b = montee();
    RaidRun::Test t;
    t.on = true;
    t.players = 8;
    t.invincible = true;  // the test's rescue for the climb (a fall into the void); the fight is measured without it (test_raid_goat)
    TestSession session(s.ws(), b, t);
    session.setAdminSeated(false);
    session.setFreeSeatPlayed(true);
    session.setBotsInvincible(false);
    session.setSkill(BotSkill::Expert);
    session.setBotSeed(static_cast<uint32_t>(envOr("COSMIC_INNOMME_SEED", 0)));
    session.run().setWorldOrder({0, 1, 2, 3, 4, 5});
    CHECK(session.begin(1));
    const int limit = 40 * 60 * kSimHz;
    int took = -1, pushed = -1;
    const int objective = b.objectiveIndex("montee_innomme");
    for (int k = 0; k < limit; ++k) {
        session.step(InputFrame{});
        bool arrived = false;
        for (int seat = 0; seat < 8; ++seat) arrived = arrived || session.run().zoneOf(seat) == 2;
        if (arrived && took < 0) took = k + 1;
        if (std::getenv("COSMIC_INNOMME_TRACE") && k % (15 * kSimHz) == 0) {
            // Tuning only: where each seat stands (its zone, its feet), every 15 s.
            std::printf("  %4d s · sauvetages %d ·", k / kSimHz, session.rescues());
            for (int seat = 0; seat < 8; ++seat) {
                const Vec2 f = session.run().world().playerAt(seat).feet();
                std::printf(" %d:(%d,%d)", session.run().zoneOf(seat), static_cast<int>(f.x), static_cast<int>(f.y));
            }
            std::printf("\n");
        }
        if (Branch::done(session.branchState() | session.run().localDone(), objective)) {
            pushed = k + 1;
            break;
        }
    }
    std::printf("  la Montée : %s ; l'Innommé : %s (%d sauvetages du test)\n",
                took > 0 ? (std::to_string(took / (60 * kSimHz)) + " min " + std::to_string(took / kSimHz % 60) + " s").c_str() : "PAS ARRIVÉS",
                pushed > 0 ? ("repoussé après " + std::to_string((pushed - took) / kSimHz) + " s de combat").c_str() : "DEBOUT", session.rescues());
    CHECK(took > 0);
    CHECK(took < 15 * 60 * kSimHz);
    CHECK(pushed > took);
    CHECK(session.run().takeReports().empty());  // a test: never a report
}

TEST_CASE("innomme sheet (raid 2): from its rules — seven phases, its mechanisms and its heart; the Horloger's sheets shown to the players only with a world event of their raid") {
    ContentDatabase content;
    AchievementCatalog achievements;
    CosmeticCatalog cosmetics;
    content.reload();
    achievements.loadDefault();
    cosmetics.loadDefault();
    const raid::RaidSheets sheets = raid::loadRaidSheets(content, achievements, cosmetics);
    for (const std::string& p : sheets.problems) std::printf("  problème : %s\n", p.c_str());
    CHECK(sheets.problems.empty());
    const raid::GigabossSheet* g = sheets.find("innomme");
    CHECK(g != nullptr);
    if (!g) return;
    CHECK(sheets.ofEnemy("innomme") == g);
    CHECK(g->raid == "horloger");
    CHECK(g->def != nullptr);  // its portrait: its definition's drawing
    CHECK(g->phases.size() == 7);  // one per world repaired, then the last one
    CHECK(g->mechanics.size() >= 9);
    CHECK(!g->weak.empty());
    CHECK(g->stats.health.size() == 7);  // 2 to 8 players
    for (const raid::SheetMechanic& m : g->mechanics) {
        CHECK(!m.phases.empty());
        CHECK(m.text.find('{') == std::string::npos);
        CHECK(m.text.find('?') == std::string::npos);
    }
    // Its last second only in its last phase; the laws from the first.
    auto in = [&](int phase, const char* name) {
        const auto& ms = g->phases[static_cast<size_t>(phase - 1)].mechanics;
        return std::find(ms.begin(), ms.end(), std::string(name)) != ms.end();
    };
    CHECK(in(7, "La dernière seconde") && !in(6, "La dernière seconde"));
    CHECK(in(1, "Une loi par monde réparé") && in(6, "Hors du temps"));
    for (const raid::SheetPhase& p : g->phases) CHECK(!p.attacks.empty());

    // Shown to the players: only the raids with a world event published, scheduled or running (GET /raids « world »).
    const int64_t now = 1'800'000'000;
    auto event = [&](const std::string& raid, int64_t starts, bool published, bool cancelled) {
        Json e = Json::object();
        e["id"] = "e-" + raid + std::to_string(starts);
        e["kind"] = "world";
        e["raid"] = raid;
        e["starts_at"] = raids::isoUtc(starts);
        e["lock_at"] = raids::isoUtc(starts - 1800);
        e["ends_at"] = raids::isoUtc(starts + 7200);
        e["published"] = published;
        e["cancelled"] = cancelled;
        return e;
    };
    auto shown = [&](const Json& e) {
        Json o = Json::object();
        o["world"] = Json::array({e});
        return raids::raidsWithWorldEvent(o, now);
    };
    CHECK(shown(event("horloger", now + 86400, true, false)).count("horloger") == 1);  // scheduled (registrations open)
    CHECK(shown(event("horloger", now + 600, true, false)).count("horloger") == 1);    // imminent
    CHECK(shown(event("horloger", now - 600, true, false)).count("horloger") == 1);    // running
    CHECK(shown(event("horloger", now - 86400, true, false)).empty());                 // finished
    CHECK(shown(event("horloger", now + 86400, false, false)).empty());                // a draft
    CHECK(shown(event("horloger", now + 86400, true, true)).empty());                  // cancelled
    CHECK(raids::raidsWithWorldEvent(Json::object(), now).empty());                    // nothing known (offline, no cache)
    // Kept: Asterion's always; the Horloger's with its event only (the administrators' preview keeps them all).
    CHECK(!sheets.others.empty());
    raid::RaidSheets without = sheets;
    raid::keepRaids(without, {});
    CHECK(without.others.empty() && without.gigaboss.size() == sheets.gigaboss.size() && without.find("innomme") == nullptr);
    raid::RaidSheets with = sheets;
    raid::keepRaids(with, {"horloger"});
    CHECK(with.others.size() == sheets.others.size() && with.find("innomme") != nullptr);
}
