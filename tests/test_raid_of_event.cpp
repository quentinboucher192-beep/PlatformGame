// Every screen of a raid event follows its raid (Asterion, L'Horloger): the raid an event resolves to from the answers kept
// (game/online/Raids: raidOfEvent; Navigation: raidOfEventKnown), the names, buttons and films of each raid (raidName,
// sheetsLabel, sheetsTitle, introFilm), L'Horloger's groups of 8 full (groupsForRaid, clanGroupsFor), the sheets of one raid
// (game/raid/RaidSheets: sheetRaids, raidOfSheet, sheetIdsOf, sheetsRaid) and the sheets' screen listing only the bosses of the
// raid it was opened for, with a tab per raid when none was named (ui/screens/RaidSheetsScene), and L'Horloger's figure on the
// raids' cards (ui/screens/HorlogerFigure: what it shows in each state of the event).

#include <SDL3/SDL.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/Paths.h"
#include "game/GameServices.h"
#include "game/online/HttpTransport.h"
#include "game/online/OnlineCache.h"
#include "game/online/Raids.h"
#include "game/raid/Horloger.h"
#include "game/raid/RaidSheets.h"
#include "tests/TestFramework.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/BossStoryScene.h"
#include "ui/screens/FilmCatalog.h"
#include "ui/screens/HorlogerFigure.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/RaidSheetsScene.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

/// No server: every request fails as an unreachable network would (never a real server in a test).
class NoServer final : public IHttpTransport {
public:
    HttpResponse perform(const HttpRequest&) override {
        HttpResponse r;
        r.error = NetError::Connect;
        r.errorMessage = "test";
        return r;
    }
    const char* name() const override { return "test"; }
};

/// A headless game (no window shown) over its main menu.
struct Rig {
    Application app;
    std::unique_ptr<GameServices> g;
    /// `reachable`: online on, its requests failing as an unreachable server's (the game then shows the answers it kept).
    explicit Rig(bool reachable = false) {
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
        g->progression.asterionFilmSeen = true;  // its first viewing is its own test (test_asterion_film)
        // Offline: never a real server in a test (the answers below are the ones the game kept, in a folder of the test's).
        std::error_code ec;
        fs::remove_all(dir, ec);
        g->settings.online.enabled = reachable;
        g->settings.online.onboardingDone = true;
        g->online.init(g->settings.online, "http://127.0.0.1:9", std::make_unique<NoServer>(), dir);
        if (reachable) app.onUpdate = [this](float dt) { g->online.update(dt); };  // the answers, as the game delivers them
        app.pushScene(makeMainMenu(*g));
        app.runFrames(3);
    }
    ~Rig() {
        app.shutdown();
        app.onSceneRender = nullptr;
        app.onUpdate = nullptr;
        g.reset();
        std::error_code ec;
        fs::remove_all(dir, ec);  // the answers this test kept, never left to the next
    }
    /// An answer of the server as the game keeps it (OnlineService::get), read back by OnlineService::cached.
    void keep(const std::string& path, const Json& data) { OnlineCache(dir / "online" / "cache").put(g->online.cacheKey(path), data); }
    const fs::path dir = fs::temp_directory_path() / "cosmic_raid_of_event";
};

void key(SDL_Scancode sc, SDL_Keycode k) {
    SDL_Event down{};
    down.type = SDL_EVENT_KEY_DOWN;
    down.key.scancode = sc;
    down.key.key = k;
    down.key.down = true;
    SDL_PushEvent(&down);
    SDL_Event up = down;
    up.type = SDL_EVENT_KEY_UP;
    up.key.down = false;
    SDL_PushEvent(&up);
}

Json worldEvent(const std::string& id, const std::string& raid, int64_t starts) {
    Json e = Json::object();
    e["id"] = id;
    e["kind"] = "world";
    e["raid"] = raid;
    e["starts_at"] = raids::isoUtc(starts);
    e["lock_at"] = raids::isoUtc(starts - 1800);
    e["ends_at"] = raids::isoUtc(starts + 7200);
    e["published"] = true;
    return e;
}

raids::Group group(int number, const std::string& branch, std::vector<std::string> names) {
    raids::Group g;
    g.number = number;
    g.branch = branch;
    g.branchName = branch.empty() ? std::string() : "BRANCHE " + branch;
    for (const std::string& n : names) g.members.push_back({"id-" + n, n});
    if (!g.members.empty()) g.leader = g.members.front();
    return g;
}

}  // namespace

TEST_CASE("raid of an event: its name, its sheets' button and title, its introduction film") {
    CHECK(raids::raidName("asterion") == "Asterion");
    CHECK(raids::raidName("horloger") == "L'Horloger");
    CHECK(raids::sheetsLabel("asterion") == "Fiches d'Asterion");
    CHECK(raids::sheetsLabel("horloger") == "Fiches de L'Horloger");
    CHECK(raids::sheetsLabel("") == "Fiches des raids");  // no raid named: every raid shown, a tab each
    CHECK(raids::sheetsTitle("asterion") == "FICHES D'ASTERION");
    CHECK(raids::sheetsTitle("horloger") == "FICHES DE L'HORLOGER");
    CHECK(raids::sheetsTitle("") == "FICHES DES RAIDS");
    // Each raid its own film: Asterion's « LE DÉVOREUR DE MONDES », L'Horloger's « LE BALANCIER » (never the other's).
    CHECK(raids::introFilm("asterion") == "asterion_film");
    CHECK(raids::introFilm("horloger") == "asterion_balancier");
    CHECK(raids::introFilm("inconnu").empty());
}

TEST_CASE("raid of an event: resolved from its sheet, else from the raids' tab, never guessed") {
    const Json sheet = {{"event", {{"id", "e1"}, {"raid", "horloger"}}}};
    CHECK(raids::raidOfEvent("e1", sheet, Json()) == "horloger");
    CHECK(raids::raidOfEvent("e2", sheet, Json()).empty());  // another event's sheet says nothing of this one
    Json overview = Json::object();
    overview["world"] = Json::array({Json{{"id", "w1"}, {"raid", "asterion"}}, Json{{"id", "w2"}, {"raid", "horloger"}}});
    overview["clan_events"] = Json::array({Json{{"id", "c1"}, {"raid", "asterion"}}});
    overview["history"] = Json::array({Json{{"id", "h1"}, {"raid", "horloger"}}});
    overview["invitations"] = Json::array({Json{{"event", {{"id", "i1"}, {"raid", "horloger"}}}}});
    CHECK(raids::raidOfEvent("w1", Json(), overview) == "asterion");
    CHECK(raids::raidOfEvent("w2", Json(), overview) == "horloger");
    CHECK(raids::raidOfEvent("c1", Json(), overview) == "asterion");
    CHECK(raids::raidOfEvent("h1", Json(), overview) == "horloger");
    CHECK(raids::raidOfEvent("i1", Json(), overview) == "horloger");
    CHECK(raids::raidOfEvent("absent", Json(), overview).empty());
    CHECK(raids::raidOfEvent("", sheet, overview).empty());
    // Its own sheet first.
    CHECK(raids::raidOfEvent("w1", Json{{"event", {{"id", "w1"}, {"raid", "horloger"}}}}, overview) == "horloger");
    // An event with no raid named (an old answer): nothing said here (parseEvent reads it as Asterion's when it is shown).
    CHECK(raids::raidOfEvent("x", Json{{"event", {{"id", "x"}}}}, Json()).empty());
}

TEST_CASE("raid of an event: L'Horloger's groups of 8 full, in the order of the server's groups") {
    // The server's groups (Asterion's: seven groups of 2 to 8, the raid leader first, then the order of registration).
    std::vector<raids::Group> asterion;
    const std::vector<std::string> branches = {"crane", "bras_gauche", "bras_droit", "torse", "abdomen", "jambe_gauche", "jambe_droite"};
    int n = 0;
    for (int k = 0; k < 7; ++k) {
        std::vector<std::string> names;
        for (int i = 0; i < 3; ++i) names.push_back("p" + std::to_string(n++));
        asterion.push_back(group(k + 1, branches[static_cast<size_t>(k)], names));
    }
    // Asterion (and any other raid): the server's, as they are.
    const auto same = raids::groupsForRaid("asterion", asterion);
    CHECK(same.size() == 7 && same[2].branch == "bras_droit" && same[2].members.size() == 3);
    // L'Horloger: 21 players → 8 + 8 + 5, in the same order, no branch, no group leader.
    const auto h = raids::groupsForRaid("horloger", asterion);
    CHECK(h.size() == 3);
    CHECK(h[0].number == 1 && h[1].number == 2 && h[2].number == 3);
    CHECK(h[0].members.size() == 8 && h[1].members.size() == 8 && h[2].members.size() == 5);
    CHECK(h[0].members.front().username == "p0" && h[1].members.front().username == "p8" && h[2].members.back().username == "p20");
    for (const raids::Group& g : h) CHECK(g.branch.empty() && g.branchName.empty() && g.leader.id.empty());
    CHECK(raids::groupsForRaid("horloger", {}).empty());
    // 56 in play at most (7 groups of 8).
    std::vector<raids::Group> many;
    std::vector<std::string> names;
    for (int i = 0; i < 60; ++i) names.push_back("q" + std::to_string(i));
    many.push_back(group(1, "crane", names));
    const auto capped = raids::groupsForRaid("horloger", many);
    CHECK(capped.size() == 7 && capped.back().members.size() == 8);
    // Their count for a clan's registered players (the hero card): L'Horloger's only.
    CHECK(raids::clanGroupsFor("horloger", 0) == 0);
    CHECK(raids::clanGroupsFor("horloger", 1) == 1);
    CHECK(raids::clanGroupsFor("horloger", 8) == 1);
    CHECK(raids::clanGroupsFor("horloger", 9) == 2);
    CHECK(raids::clanGroupsFor("horloger", 80) == 7);
    CHECK(raids::clanGroupsFor("asterion", 20) == -1);  // the server's count
}

TEST_CASE("raid sheets of one raid: each sheet's raid, each raid's sheets") {
    Rig r;
    GameServices& g = *r.g;
    const raid::RaidSheets s = raid::loadRaidSheets(g.content, g.achievementCatalog, g.cosmetics);
    CHECK(!s.gigaboss.empty() && !s.others.empty());
    const std::vector<std::string> raidsHeld = raid::sheetRaids(s);
    CHECK(raidsHeld.size() == 2 && raidsHeld[0] == "asterion" && raidsHeld[1] == "horloger");
    // Asterion's: the titan, its seven gigaboss, its heart; never a gigaboss of L'Horloger.
    const std::vector<std::string> a = raid::sheetIdsOf(s, "asterion");
    CHECK(!a.empty() && a.front() == "asterion");
    CHECK(a.size() == 1 + s.gigaboss.size() + (s.heart.id.empty() ? 0 : 1));
    for (const raid::GigabossSheet& b : s.others) CHECK(std::find(a.begin(), a.end(), b.id) == a.end());
    // L'Horloger's: its gigaboss only, in their order.
    const std::vector<std::string> h = raid::sheetIdsOf(s, "horloger");
    CHECK(h.size() == s.others.size());
    for (size_t i = 0; i < h.size(); ++i) CHECK(h[i] == s.others[i].id);
    CHECK(std::find(h.begin(), h.end(), "asterion") == h.end());
    for (const raid::GigabossSheet& b : s.gigaboss) CHECK(std::find(h.begin(), h.end(), b.id) == h.end());
    CHECK(raid::sheetIdsOf(s, "inconnu").empty());
    for (const std::string& id : a) CHECK(raid::raidOfSheet(s, id) == "asterion");
    for (const std::string& id : h) CHECK(raid::raidOfSheet(s, id) == "horloger");
    CHECK(raid::raidOfSheet(s, "absente").empty());
    // The raid shown: the one named, else the sheet's, else the first.
    CHECK(raid::sheetsRaid(s, "horloger", "") == "horloger");
    CHECK(raid::sheetsRaid(s, "", "jardinier") == "horloger");
    CHECK(raid::sheetsRaid(s, "", s.gigaboss.front().id) == "asterion");
    CHECK(raid::sheetsRaid(s, "", "") == "asterion");
    CHECK(raid::sheetsRaid(s, "inconnu", "absente") == "asterion");
    // Without L'Horloger's world event its sheets are not kept: Asterion's alone.
    raid::RaidSheets kept = s;
    raid::keepRaids(kept, {});
    CHECK(raid::sheetRaids(kept) == std::vector<std::string>{"asterion"});
    CHECK(raid::sheetsRaid(kept, "horloger", "") == "asterion");
}

TEST_CASE("raid sheets of one raid: the list holds the raid's bosses only, a tab per raid when none is named") {
    Rig r;
    GameServices& g = *r.g;
    const raid::RaidSheets s = raid::loadRaidSheets(g.content, g.achievementCatalog, g.cosmetics);
    const std::vector<std::string> a = raid::sheetIdsOf(s, "asterion"), h = raid::sheetIdsOf(s, "horloger");
    auto open = [&](std::unique_ptr<Scene> scene) {
        r.app.pushScene(std::move(scene));
        r.app.runFrames(4);
        return raidSheetsView(r.app.topScene());
    };
    auto close = [&] {
        r.app.popScene();
        r.app.runFrames(2);
    };
    // From an event of L'Horloger (its card, its sheet): its gigaboss only, its first selected, no tab.
    RaidSheetsView v = open(makeRaidSheetsOf(g, "horloger"));
    CHECK(v.valid && v.raid == "horloger" && v.listed == h && v.raidTabs.empty() && v.sheet == h.front());
    close();
    // From an event of Asterion: its titan, its gigaboss and its heart only.
    v = open(makeRaidSheetsOf(g, "asterion"));
    CHECK(v.valid && v.raid == "asterion" && v.listed == a && v.raidTabs.empty() && v.sheet == "asterion");
    close();
    // A sheet asked (the administrators' preview of L'Horloger, a branch's map of Asterion): the list of its raid.
    v = open(makeRaidSheets(g, "jardinier", 0, true));
    CHECK(v.valid && v.raid == "horloger" && v.listed == h && v.sheet == "jardinier");
    close();
    v = open(makeRaidSheets(g, s.gigaboss.front().id));
    CHECK(v.valid && v.raid == "asterion" && v.listed == a);
    close();
    // No raid named, L'Horloger without a world event: Asterion's alone, no tab.
    v = open(makeRaidSheetsOf(g, ""));
    CHECK(v.valid && v.raid == "asterion" && v.listed == a && v.raidTabs.empty());
    close();
    // No raid named while L'Horloger's world event is scheduled (the raids' tab kept): a tab per raid, Asterion's first.
    const int64_t now = raidui::nowUtc(0);
    Json overview = Json::object();
    overview["world"] = Json::array({worldEvent("w-horloger", "horloger", now + 86400)});
    r.keep("/api/v1/raids", overview);
    CHECK(raidSheetsShown(g).count("horloger") == 1);
    v = open(makeRaidSheetsOf(g, ""));
    CHECK(v.valid && v.raid == "asterion" && v.listed == a);
    CHECK(v.raidTabs == (std::vector<std::string>{"asterion", "horloger"}));
    // Its tab chosen (keyboard: focus, Entrée): L'Horloger's list, its first sheet; and back.
    g.ui.setFocus("sheets/raid1");
    key(SDL_SCANCODE_RETURN, SDLK_RETURN);
    r.app.runFrames(4);
    v = raidSheetsView(r.app.topScene());
    CHECK(v.raid == "horloger" && v.listed == h && v.sheet == h.front() && v.raidTabs.size() == 2);
    g.ui.setFocus("sheets/raid0");
    key(SDL_SCANCODE_RETURN, SDLK_RETURN);
    r.app.runFrames(4);
    v = raidSheetsView(r.app.topScene());
    CHECK(v.raid == "asterion" && v.listed == a && v.sheet == "asterion");
    close();
    // The event's raid from the answers kept (its sheet, the raids' tab).
    CHECK(raidOfEventKnown(g, "w-horloger") == "horloger");
    CHECK(raidOfEventKnown(g, "absent").empty());
    // The sheet of an event of L'Horloger (offline: its raid from the tab kept), « Fiches »: L'Horloger's bosses only.
    r.app.pushScene(makeRaidEvent(g, "w-horloger"));
    r.app.runFrames(4);
    g.ui.setFocus("raid/sheets");
    key(SDL_SCANCODE_RETURN, SDLK_RETURN);
    r.app.runFrames(4);
    v = raidSheetsView(r.app.topScene());
    CHECK(v.valid && v.raid == "horloger" && v.listed == h && v.raidTabs.empty());
}

namespace {

/// CLANS › RAIDS shown (1920 × 1080: the card wide enough for its figure) with the raids' tab the game kept: `event`.
struct RaidsTab {
    Rig r{true};
    GameServices& g = *r.g;
    explicit RaidsTab(const Json& event) {
        r.app.setWindowSize(1920, 1080);
        r.app.renderer().refreshOutputSize();
        Json overview = Json::object();
        overview["world"] = Json::array({event});
        r.keep("/api/v1/raids", overview);
        g.onlineOpen = "raids";
        r.app.pushScene(makeClans(g, {}, true));
        r.app.runFrames(12);
    }
    ~RaidsTab() {
        r.app.setWindowSize(1280, 720);
        r.app.renderer().refreshOutputSize();
    }
    /// The card's button `id` activated (keyboard: focus, Entrée): whether a screen opened over the tab.
    bool press(const char* id) {
        const size_t before = r.app.sceneCount();
        g.ui.setFocus(id);
        key(SDL_SCANCODE_RETURN, SDLK_RETURN);
        r.app.runFrames(4);
        return r.app.sceneCount() == before + 1;
    }
    void back() {
        r.app.popScene();
        r.app.runFrames(2);
    }
};

}  // namespace

TEST_CASE("raid of an event: CLANS › RAIDS, the card of an event of L'Horloger is L'Horloger's") {
    const int64_t now = raidui::nowUtc(0);
    std::vector<std::string> h, a;
    {
        // L'Horloger's world event, running.
        RaidsTab t(worldEvent("w-horloger", "horloger", now - 600));
        const raid::RaidSheets s = raid::loadRaidSheets(t.g.content, t.g.achievementCatalog, t.g.cosmetics);
        h = raid::sheetIdsOf(s, "horloger");
        a = raid::sheetIdsOf(s, "asterion");
        // Its sheets: L'Horloger's bosses only.
        CHECK(t.press("clans/raids/hero/sheets"));
        const RaidSheetsView v = raidSheetsView(t.r.app.topScene());
        CHECK(v.valid && v.raid == "horloger" && v.listed == h && v.raidTabs.empty());
        t.back();
        // Its film: « LE BALANCIER », a replay (it may be left).
        CHECK(t.press("clans/raids/hero/film"));
        CHECK(storyShot(t.r.app.topScene()) >= 0 && !filmLocked(t.r.app.topScene()));
        t.back();
        // Its Dôme (running): activated, the event's Dôme; never Asterion's titan (no branch to open).
        CHECK(t.press("clans/raids/hero/dome"));
        CHECK(!raidSheetsView(t.r.app.topScene()).valid && storyShot(t.r.app.topScene()) < 0);
        t.back();
    }
    {
        // An event of Asterion: its sheets, Asterion's; no Dôme on its card.
        RaidsTab t(worldEvent("w-asterion", "asterion", now + 86400));
        CHECK(t.press("clans/raids/hero/sheets"));
        const RaidSheetsView v = raidSheetsView(t.r.app.topScene());
        CHECK(v.valid && v.raid == "asterion" && v.listed == a);
        t.back();
        CHECK(!t.press("clans/raids/hero/dome"));
    }
}

TEST_CASE("raid sheets of one raid: the raids' tabs hold their labels over the list, at 1280 x 720 and 1920 x 1080") {
    Rig r;
    GameServices& g = *r.g;
    const raid::RaidSheets s = raid::loadRaidSheets(g.content, g.achievementCatalog, g.cosmetics);
    const std::vector<std::string> raidsHeld = raid::sheetRaids(s);
    auto inside = [](const Rect& in, const Rect& out) {
        return in.x >= out.x - 0.5f && in.y >= out.y - 0.5f && in.right() <= out.right() + 0.5f && in.bottom() <= out.bottom() + 0.5f;
    };
    auto overlaps = [](const Rect& a, const Rect& b) {
        return a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f;
    };
    for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}}) {
        r.app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
        r.app.renderer().refreshOutputSize();
        r.app.runFrames(1);
        g.ui.begin(r.app, 1.0f / 60.0f);
        for (const char* id : {"asterion", "jardinier"}) {
            const RaidSheetsLayout L = layoutRaidSheets(g.ui, s, id, raidsHeld);
            CHECK(L.raid == raid::raidOfSheet(s, id));
            CHECK(L.raidTabs.size() == raidsHeld.size());
            CHECK(L.rows.size() == raid::sheetIdsOf(s, L.raid).size());
            CHECK(L.title.text == raids::sheetsTitle(L.raid));
            for (size_t i = 0; i < L.raidTabs.size(); ++i) {
                const RaidSheetText& t = L.raidTabs[i];
                CHECK(g.ui.text().measure(t.text, t.face, t.px).x <= t.r.w + 0.5f);
                CHECK(t.px >= 11.4f);
                for (size_t j = i + 1; j < L.raidTabs.size(); ++j) CHECK(!overlaps(t.r, L.raidTabs[j].r));
                CHECK(!overlaps(t.r, L.list) && !overlaps(t.r, L.panel) && !overlaps(t.r, L.title.r) && inside(t.r, L.screen));
                for (const auto& row : L.rows) CHECK(!overlaps(t.r, row.r));
            }
            // A raid named (no tab): the list where it always was.
            const RaidSheetsLayout one = layoutRaidSheets(g.ui, s, id);
            CHECK(one.raidTabs.empty() && one.rows.size() == L.rows.size());
        }
    }
    r.app.setWindowSize(1280, 720);
    r.app.renderer().refreshOutputSize();
}

TEST_CASE("raid of an event: L'Horloger's figure shows the event's own state, never an invented one") {
    using Shows = HorlogerFigure::Shows;
    // Before its start: the Dôme as every event of it starts.
    for (raids::State st : {raids::State::Draft, raids::State::Open, raids::State::Scheduled, raids::State::Imminent}) {
        CHECK(HorlogerFigure::showsFor(st, false) == Shows::Start);
        CHECK(HorlogerFigure::showsFor(st, true) == Shows::Start);
    }
    // Once it runs or ran: the server's when it answered, else the mechanism alone.
    for (raids::State st : {raids::State::Running, raids::State::Finished}) {
        CHECK(HorlogerFigure::showsFor(st, true) == Shows::Server);
        CHECK(HorlogerFigure::showsFor(st, false) == Shows::Mechanism);
    }
    CHECK(HorlogerFigure::showsFor(raids::State::Cancelled, true) == Shows::Mechanism);
    // The start: six worlds, nothing repaired, every guardian asleep, l'Innommé sealed.
    const raid::Horloger* h = raid::Horloger::builtin();
    CHECK(h != nullptr);
    if (!h) return;
    const raid::DomeState d = HorlogerFigure::startState(*h);
    CHECK(d.worlds.size() == h->worlds.size());
    for (const raid::DomeWorld& w : d.worlds) CHECK(w.repair == 0 && w.boss == raid::BossState::Asleep && w.groups == 0 && !w.mine);
    CHECK(d.fallen == 0 && !d.finalOpen && d.innomme == raid::InnommeState::Sealed);
    // Drawn on a card (headless): the start before the event; offline once it runs: the mechanism alone.
    Rig r;
    GameServices& g = *r.g;
    HorlogerFigure fig;
    g.ui.begin(r.app, 1.0f / 60.0f);
    CHECK(!fig.draw(g, "fig", {100, 100, 300, 240}, "e1", raids::State::Scheduled, false));
    CHECK(fig.shown() == Shows::Start);
    CHECK(fig.bounds().w > 0.0f && fig.bounds().w <= 300.5f && fig.bounds().h <= 240.5f);
    CHECK(!fig.draw(g, "fig", {100, 100, 300, 240}, "e1", raids::State::Running, true));
    CHECK(fig.shown() == Shows::Mechanism);
    g.ui.end();
    // A raid's film exists for the card's « Revoir la cinématique » (L'Horloger's: « LE BALANCIER »).
    FilmEntry f;
    f.id = raids::introFilm("horloger");
    CHECK(makeFilmScene(g, f) != nullptr);
}
