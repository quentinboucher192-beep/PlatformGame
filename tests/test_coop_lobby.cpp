// 2.121 (docs/COOP.md § 12, § 13, § 14): the co-op lobby on every level, its rooms and their invitations, the
// Duo / Trio boards by time.
//
// * The levels: every campaign level, planet by planet in the order of play, EXTRÊME or not, locked as in solo
//   (a fresh progression opens the first level only; finishing it opens the next; a planet not open locks its
//   levels; « Tout débloquer » opens all); the picker's lines (a heading per planet, a locked level with its
//   reason); the community's levels by their published version (test_coop_net.cpp).
// * The boards: an EXTRÊME level by progression (GET /coop/board), every other by time (GET /coop/times/board),
//   a community level by its version; the line under a team's result.
// * The lobby's states: an invitation's line (a room started: to come back), a public room's (joinable, full,
//   another version of the rules or of the level), the friends invited and not seated yet (each cancellable).
// * Measured at 1280 × 720 and 1920 × 1080, in French and in English: a room's line, an administrator's
//   invitation to a test of Asterion, a friend's line with « Annuler l'invitation » — each part inside its line
//   and apart from the others; then the lobby drawn on this PC and online (signed out): no crash.
// * 0305 (§ 15): who may change an online room's level before its start (its host, an administrator seated in it),
//   and the body of PATCH /coop/rooms/{id} that does it.
// * 2.145 (§ 17): a level kept by its key whatever the list (read again, in another order, a community level updated);
//   the picker's search (accents and capitals aside; EXTRÊME a tag, never a gate); in the lobby itself the shoulders
//   change the mode and never the level, the picker opens on the current level, takes every input while open, chooses
//   with the keyboard and remembers the choice for the next time.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Scene.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/coop/CoopLevels.h"
#include "game/coop/CoopLink.h"
#include "game/levels/LevelTimer.h"
#include "game/progression/Progression.h"
#include "game/records/Records.h"
#include "tests/TestFramework.h"
#include "ui/screens/CoopBoards.h"
#include "ui/screens/CoopLobbyParts.h"
#include "ui/screens/CoopGameScene.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

struct Blank : Scene {
    void render(float) override {}
};

bool inside(const Rect& outer, const Rect& r) {
    return r.empty() || (r.x >= outer.x - 0.5f && r.y >= outer.y - 0.5f && r.right() <= outer.right() + 0.5f && r.bottom() <= outer.bottom() + 0.5f);
}
bool apart(const Rect& a, const Rect& b) { return a.empty() || b.empty() || !a.intersects(b); }

void report(bool ok, const char* what, const Vec2& size) {
    if (!ok) std::printf("  %s en %.0f x %.0f (%s)\n", what, size.x, size.y, i18n::language() == Language::English ? "EN" : "FR");
    CHECK(ok);
}

/// A key pressed and released (the menus read it as a pressed key).
void pressKey(Application& app, SDL_Scancode sc, SDL_Keycode key) {
    SDL_Event down{};
    down.type = SDL_EVENT_KEY_DOWN;
    down.key.scancode = sc;
    down.key.key = key;
    down.key.down = true;
    SDL_PushEvent(&down);
    app.runFrames(2);
    SDL_Event up = down;
    up.type = SDL_EVENT_KEY_UP;
    up.key.down = false;
    SDL_PushEvent(&up);
    app.runFrames(1);
}

const std::string kA = "11111111-1111-4111-8111-111111111111";
const std::string kB = "22222222-2222-4222-8222-222222222222";
const std::string kC = "33333333-3333-4333-8333-333333333333";
const std::string kD = "44444444-4444-4444-8444-444444444444";

}  // namespace

TEST_CASE("coop (2.121): every campaign level, planet by planet, locked as in solo") {
    ContentDatabase content;
    content.reload();
    const auto levels = findCoopLevels(content, Json::object(), {});
    std::vector<std::string> expected, got;
    for (const PlanetData* p : content.campaignPlanets())
        for (const LevelEntry* e : content.levelsForPlanet(p->id)) expected.push_back(e->id);
    for (const CoopLevel& l : levels) {
        CHECK(!l.community);  // nothing installed from Cosmic Online here
        got.push_back(l.id);
    }
    CHECK(expected.size() > 5u);
    CHECK(got == expected);
    // EXTRÊME and not: both offered, each flagged as its level is.
    bool anyExtreme = false, anyPlain = false;
    for (const CoopLevel& l : levels) {
        auto d = content.loadLevel(l.id);
        CHECK(d.has_value());
        if (d) CHECK(l.extreme == (d->extreme && d->oneLife()));
        anyExtreme = anyExtreme || l.extreme;
        anyPlain = anyPlain || !l.extreme;
    }
    CHECK(anyExtreme);
    CHECK(anyPlain);
    // Locks as in solo: a fresh progression opens its first level only; the next asks secret relics (2.178).
    Progression prog;
    auto lockOf = [&](const CoopLevel& l) { return coopLockReason(l, prog, content); };
    CHECK(levels.size() >= 2u);
    if (levels.size() < 2u) return;
    CHECK(lockOf(levels[0]).empty());
    CHECK(levels[1].planetId == levels[0].planetId);
    CHECK(lockOf(levels[1]).find("reliques secrètes") != std::string::npos);
    CHECK(firstOpenCoopLevel(levels, false, lockOf) == 0);
    CHECK(firstOpenCoopLevel(levels, true, lockOf) == -1);
    // The picker (2.145: one list): « Campagne », a heading per planet, then its levels, the locked ones with their
    // reason, never chosen; « Communauté » after it, with a note while none is installed.
    const auto rows = coopPickRows(levels, std::string(), lockOf);
    int planets = 0, groups = 0, open = 0;
    for (const CoopPickRow& r : rows) {
        planets += r.kind == CoopPickRow::Kind::Planet ? 1 : 0;
        groups += r.kind == CoopPickRow::Kind::Group ? 1 : 0;
        if (r.kind != CoopPickRow::Kind::Level) {
            CHECK(r.level == -1);
            continue;
        }
        if (!r.locked) ++open;
        CHECK(r.sub.find(r.extreme ? "EXTRÊME" : "au temps") != std::string::npos);
        CHECK(r.key == coopLevelKey(levels[static_cast<size_t>(r.level)]));
        if (r.locked) CHECK(r.sub.find(" · ") != std::string::npos);
    }
    CHECK(planets == static_cast<int>(content.campaignPlanets().size()));
    CHECK(groups == 2);
    CHECK(rows.size() >= 5u);
    if (rows.size() < 5u) return;
    CHECK(rows[0].kind == CoopPickRow::Kind::Group);
    CHECK(rows[0].title == "Campagne");
    CHECK(rows[1].kind == CoopPickRow::Kind::Planet);
    CHECK(rows[2].level == 0 && !rows[2].locked);
    CHECK(rows[3].level == 1 && rows[3].locked);
    CHECK(rows.back().kind == CoopPickRow::Kind::Note);
    CHECK(rows[rows.size() - 2].kind == CoopPickRow::Kind::Group);
    CHECK(rows[rows.size() - 2].title == "Communauté");
    // Open: the first level of each planet already open, nothing else.
    int planetsOpen = 0;
    for (const PlanetData* p : content.campaignPlanets()) planetsOpen += prog.planetUnlocked(*p, content) ? 1 : 0;
    CHECK(planetsOpen >= 1);
    CHECK(open == planetsOpen);
    prog.markCompleted(levels[0].id);
    // 2.178: the next level asks a secret relic, then « Débloquer » on the campaign map.
    RecordsManager records;
    prog.records = &records;
    CHECK(lockOf(levels[1]).find("reliques secrètes") != std::string::npos);
    auto& found = records.getOrCreate(levels[0].id).relicsFound;
    found = content.level(levels[0].id)->relics;
    std::sort(found.begin(), found.end());
    CHECK(lockOf(levels[1]) == "à débloquer sur la carte");
    CHECK(prog.unlockLevel(*content.level(levels[1].id), content));
    CHECK(lockOf(levels[1]).empty());
    // A planet not open yet locks its levels (Aethra and the Noyau wait for three planets).
    int closed = 0;
    for (const CoopLevel& l : levels) {
        const PlanetData* p = content.planet(l.planetId);
        if (!p || prog.planetUnlocked(*p, content)) continue;
        ++closed;
        CHECK(lockOf(l) == "planète pas encore ouverte");
    }
    CHECK(closed >= 1);
    prog.unlockAll = true;
    for (const CoopLevel& l : levels) CHECK(lockOf(l).empty());
}

TEST_CASE("coop lobby (2.145): a level kept by its key whatever the list; the search; EXTRÊME a tag, never a gate") {
    ContentDatabase content;
    content.reload();
    std::vector<CoopLevel> levels = findCoopLevels(content, Json::object(), {});
    CHECK(levels.size() >= 3u);
    if (levels.size() < 3u) return;
    CoopLevel tower;
    tower.id = "cl_tower";
    tower.name = "Tour de Cristal";
    tower.author = "Capitaine_Nebuleuse";
    tower.community = true;
    tower.communityId = kA;
    tower.version = 3;
    tower.extreme = true;
    levels.push_back(tower);
    // Its key: the campaign's by its id, the community's by its online id and its version.
    CHECK(coopLevelKey(levels[0]) == "campaign:" + levels[0].id);
    CHECK(coopLevelKey(tower) == "community:" + kA + ":3");
    const std::string second = coopLevelKey(levels[1]);
    CHECK(findCoopLevel(levels, second) == 1);
    CHECK(findCoopLevel(levels, levels[1].id) == 1);  // asked by its id on this PC (a game just played)
    CHECK(findCoopLevel(levels, "campaign:inconnu_99") == -1);
    CHECK(findCoopLevel(levels, "") == -1);
    // The list read again in another order, a level installed before the others: the same level (never the same row).
    std::vector<CoopLevel> again = levels;
    CoopLevel other = tower;
    other.id = "cl_other";
    other.communityId = kB;
    other.name = "Autre";
    other.extreme = false;
    again.insert(again.begin(), other);
    std::reverse(again.begin() + 1, again.end());
    const int at = findCoopLevel(again, second);
    CHECK(at >= 0);
    if (at >= 0) CHECK(again[static_cast<size_t>(at)].id == levels[1].id);
    CHECK(findCoopLevel(again, coopLevelKey(tower)) >= 0 && again[static_cast<size_t>(findCoopLevel(again, coopLevelKey(tower)))].id == "cl_tower");
    // A community level updated since it was chosen: its newest version here.
    std::vector<CoopLevel> updated = levels;
    updated.back().version = 4;
    CHECK(findCoopLevel(updated, coopLevelKey(tower)) == static_cast<int>(updated.size()) - 1);
    // The search: accents and capitals aside, every word — the name, the planet, the author, the source, « EXTRÊME ».
    CHECK(coopSearchFold("ÉCHOS Œuvre Ça") == "echos oeuvre ca");
    CHECK(coopLevelMatches(tower, ""));
    CHECK(coopLevelMatches(tower, "cristal"));
    CHECK(coopLevelMatches(tower, "TOUR  crist"));
    CHECK(coopLevelMatches(tower, "nebuleuse"));
    CHECK(coopLevelMatches(tower, "communaute"));
    CHECK(coopLevelMatches(tower, "extreme"));
    CHECK(!coopLevelMatches(tower, "cristal campagne"));
    CHECK(coopLevelMatches(levels[0], levels[0].planet));
    CHECK(coopLevelMatches(levels[0], "campagne"));
    // EXTRÊME is a tag: every level is in the list; the search « EXTRÊME » shows only them, in their groups.
    Progression prog;
    prog.unlockAll = true;
    auto lockOf = [&](const CoopLevel& l) { return coopLockReason(l, prog, content); };
    int shown = 0;
    for (const CoopPickRow& r : coopPickRows(levels, std::string(), lockOf)) shown += r.kind == CoopPickRow::Kind::Level ? 1 : 0;
    CHECK(shown == static_cast<int>(levels.size()));
    int extreme = 0, plain = 0;
    bool towerShown = false;
    for (const CoopPickRow& r : coopPickRows(levels, "EXTRÊME", lockOf)) {
        CHECK(r.kind != CoopPickRow::Kind::Note);  // a search shows no note
        if (r.kind != CoopPickRow::Kind::Level) continue;
        if (r.extreme) ++extreme;
        else ++plain;
        if (r.key == coopLevelKey(tower)) {
            towerShown = true;
            CHECK(r.author == tower.author);
            CHECK(r.sub.rfind("version 3 · ", 0) == 0);
        }
    }
    CHECK(extreme >= 2);
    CHECK(plain == 0);
    CHECK(towerShown);
    CHECK(coopPickRows(levels, "zzzz introuvable", lockOf).empty());
}

TEST_CASE("coop boards (2.121): EXTRÊME by progression, the others by time, a community level by its version") {
    ContentDatabase content;
    content.reload();
    auto plain = content.loadLevel("sylvanox_01");
    auto extreme = content.loadLevel("confins_01");
    CHECK(plain.has_value() && extreme.has_value());
    if (!plain || !extreme) return;
    CHECK(!plain->extreme);
    CHECK(extreme->extreme && extreme->oneLife());
    const std::string hash(64, 'a');
    CoopSetup setup;
    setup.levelId = "sylvanox_01";
    coopboard::Ref r = coopboard::of(setup, *plain, hash, 2);
    CHECK(!r.extreme);
    CHECK(r.kind == "official");
    CHECK(coopboard::query(r) == "/api/v1/coop/times/board?size=2&kind=official&level_id=sylvanox_01&level_hash=" + hash);
    setup.levelId = "confins_01";
    const coopboard::Ref x = coopboard::of(setup, *extreme, hash, 3);
    CHECK(x.extreme);
    CHECK(coopboard::query(x) == "/api/v1/coop/board?size=3&kind=official&level_id=confins_01&level_hash=" + hash);
    setup.communityId = kA;
    setup.communityVersion = 4;
    const coopboard::Ref c = coopboard::of(setup, *plain, "", 2);
    CHECK(coopboard::query(c) == "/api/v1/coop/times/board?size=2&kind=community&level_id=" + kA + "&version=4");
    // The line under a team's result.
    const Json team = Json::array({Json{{"username", "Nova"}}, Json{{"username", "Lyra"}}});
    Json data = {{"ranking", Json::array({Json{{"rank", 1}, {"time_ms", 83456}, {"score", 87.5}, {"players", team}}})}, {"me", Json{{"rank", 3}, {"time_ms", 90000}}}};
    CHECK(coopboard::bestLine(r, data) == "Classement Duo : 1re équipe Nova · Lyra · 1:23.456 · votre équipe : n° 3 en 1:30.000");
    CHECK(coopboard::bestLine(x, data) == "Classement Trio : 1re équipe Nova · Lyra · 87,5 %");
    CHECK(coopboard::bestLine(r, Json{{"ranking", Json::array()}}) == "Classement Duo : aucune équipe classée pour l'instant.");
    data["me"] = Json{{"rank", 1}, {"time_ms", 83456}};
    CHECK(coopboard::bestLine(r, data) == "Classement Duo : 1re équipe Nova · Lyra · 1:23.456");
}

TEST_CASE("coop lobby (2.121): an invitation's line, a public room's, the friends invited still to come") {
    // An invitation (a community level: its title is its author's words), a room started (to come back).
    Json inv = {{"room", kD}, {"title", "Le Gouffre"}, {"level", kA}, {"host", {{"username", "Nova"}}}, {"started", false}, {"players", 1}, {"max_players", 3}};
    coopui::RoomLine l = coopui::invitationLine(inv);
    CHECK(l.host == "Nova");
    CHECK(l.titleTheirs);
    CHECK(coopui::roomPlaces(l) == "1/3 joueurs");
    CHECK(coopui::roomDetail(l) == "Communauté");
    inv["level"] = "sylvanox_01";
    inv["started"] = true;
    l = coopui::invitationLine(inv);
    CHECK(!l.titleTheirs);
    CHECK(coopui::roomPlaces(l) == "en cours");
    CHECK(coopui::roomDetail(l) == "partie commencée : revenir");
    // A public room: joinable, or why not.
    auto hashOf = [](const std::string& id) { return id == "sylvanox_01" ? std::string(64, 'a') : std::string(64, 'b'); };
    Json room = {{"room", kD},
                 {"host", {{"username", "Lyra"}}},
                 {"level", {{"source", "campaign"}, {"id", "sylvanox_01"}, {"title", "Les Ruines"}, {"hash", std::string(64, 'a')}}},
                 {"mode", "time"},
                 {"players", 2},
                 {"max_players", 3},
                 {"rules", 4}};
    l = coopui::publicRoomLine(room, 4, hashOf);
    CHECK(l.enabled);
    CHECK(coopui::roomDetail(l) == "au temps");
    CHECK(coopui::roomPlaces(l) == "2/3 joueurs");
    l = coopui::publicRoomLine(room, 5, hashOf);
    CHECK(!l.enabled);
    CHECK(l.why == "autre version des règles : mettez le jeu à jour");
    room["level"]["hash"] = std::string(64, 'c');
    l = coopui::publicRoomLine(room, 4, hashOf);
    CHECK(!l.enabled);
    CHECK(l.why == "autre version du niveau : mettez le jeu à jour");
    room["level"] = {{"source", "community"}, {"id", kA}, {"version", 3}, {"title", "Le Gouffre"}, {"hash", std::string(64, 'c')}};
    room["mode"] = "extreme";
    l = coopui::publicRoomLine(room, 4, hashOf);  // a community level comes from Cosmic Online: never another version here
    CHECK(l.enabled);
    CHECK(l.titleTheirs);
    CHECK(coopui::roomDetail(l) == "Communauté v3 · EXTRÊME · progression");
    room["players"] = 3;
    l = coopui::publicRoomLine(room, 4, hashOf);
    CHECK(!l.enabled);
    CHECK(l.why == "complet");
    // The friends invited and not in the room yet (the relay's LOBBY), each once; never an unreadable id.
    const Json lobby = {{"seats", Json::array({Json{{"seat", 0}, {"account", kA}}, Json{{"seat", 1}, {"account", kB}}})},
                        {"invited", Json::array({kB, kC, "not-an-id", kD, kC})}};
    CHECK((coopui::waitingInvites(lobby) == std::vector<std::string>{kC, kD}));
    CHECK(coopui::waitingInvites(Json()).empty());
}

TEST_CASE("coop lobby (0305): an online room's level changed before its start — its host or an administrator seated in it") {
    // docs/COOP.md § 15: « Changer de niveau… » shows for the host (place 0) and an administrator seated in the room,
    // online only, until the relay says the game started; never for a guest, a watcher, the local network or a room
    // whose relay is not reached. The server checks it all again.
    const Json open = {{"started", false}, {"level", "sylvanox_01"}};
    const Json started = {{"started", true}, {"level", "sylvanox_01"}};
    CHECK(coopui::mayChangeRoomLevel(true, true, open, 0, false));    // the host
    CHECK(coopui::mayChangeRoomLevel(true, true, open, 2, true));     // an administrator in the room
    CHECK(!coopui::mayChangeRoomLevel(true, true, open, 1, false));   // a guest
    CHECK(!coopui::mayChangeRoomLevel(true, true, open, -1, true));   // an administrator watching, not seated
    CHECK(!coopui::mayChangeRoomLevel(true, true, started, 0, true)); // the game started
    CHECK(!coopui::mayChangeRoomLevel(false, true, open, 0, true));   // the local network (the host's list, as before)
    CHECK(!coopui::mayChangeRoomLevel(true, false, open, 0, true));   // the relay not reached
    CHECK(!coopui::mayChangeRoomLevel(true, true, Json(), 0, true));  // no lobby yet
    // The body sent: a campaign level by its id and fingerprint, a community level with its published version.
    coopnet::RoomLevel campaign;
    campaign.id = "sylvanox_01";
    campaign.hash = std::string(64, 'a');
    campaign.title = "Les Ruines";
    Json body = coopui::roomLevelPatch(campaign);
    CHECK(body.size() == 1 && body["level"]["source"] == "campaign" && body["level"]["id"] == "sylvanox_01");
    CHECK(body["level"]["hash"] == std::string(64, 'a') && body["level"]["title"] == "Les Ruines" && !body["level"].contains("version"));
    coopnet::RoomLevel community;
    community.source = "community";
    community.id = kA;
    community.hash = std::string(64, 'c');
    community.title = "Le Gouffre";
    community.version = 3;
    body = coopui::roomLevelPatch(community);
    CHECK(body["level"]["source"] == "community" && body["level"]["id"] == kA && body["level"]["version"] == 3);
}

TEST_CASE("coop lobby (2.121): its lines measured — 1280 × 720, 1920 × 1080, French and English; the lobby drawn") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        app.pushScene(std::make_unique<Blank>());
        const std::string longName = "Capitaine_Nebuleuse";
        for (const Language lang : {Language::French, Language::English}) {
            i18n::setLanguage(lang);
            for (const Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}}) {
                app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                app.renderer().refreshOutputSize();
                app.runFrames(1);
                app.renderer().refreshOutputSize();
                UIContext& ui = g.ui;
                ui.begin(app, 1.0f / 60.0f);
                // A room's line at the narrowest the lobby gives it (its right card at 1280 × 720) and wider.
                for (const float w : {ui.s(300), ui.s(420), ui.s(700)}) {
                    const Rect row{ui.s(40), ui.s(40), w, ui.s(58)};
                    for (int variant = 0; variant < 4; ++variant) {
                        coopui::RoomLine l;
                        l.host = longName;
                        l.title = variant % 2 ? "Le Gouffre des Échos Infinis du Bord du Monde" : "Les Ruines Suspendues";
                        l.titleTheirs = variant % 2 == 1;
                        l.community = variant >= 2;
                        l.version = 12;
                        l.showMode = true;
                        l.extreme = variant == 3;
                        l.started = variant == 1;
                        if (variant == 2) l.why = "autre version des règles : mettez le jeu à jour";
                        const coopui::RoomLineLayout L = coopui::layoutRoomLine(ui, row, l);
                        for (const Rect& r : {L.host, L.places, L.title, L.detail}) report(inside(row, r), "ligne de salon : partie hors de la ligne", size);
                        report(apart(L.host, L.places), "ligne de salon : le nom sur les places", size);
                        report(apart(L.title, L.detail), "ligne de salon : le titre sur le détail", size);
                        report(L.title.y >= L.host.bottom() - 0.5f, "ligne de salon : seconde ligne sur la première", size);
                        report(L.host.w >= ui.s(40), "ligne de salon : nom sans place", size);
                        const float pw = ui.text().measure(coopui::roomPlaces(l), FontFace::Bold, ui.s(14 * 0.75f)).x;
                        report(pw <= L.places.w - ui.s(10) + 0.5f, "ligne de salon : places trop longues pour leur pastille", size);
                        coopui::drawRoomLine(ui, "row", row, l);
                    }
                    // An administrator's invitation to a test, waiting then accepted.
                    const Rect card{ui.s(40), ui.s(140), w, coopui::kTestCardHeight * ui.s(1.0f)};
                    for (const bool accepted : {false, true}) {
                        coopui::TestCard c;
                        c.admin = longName;
                        c.what = "Une zone : Le Bras droit · Vestiaire · 8 places · vous jouez à la place d'un joueur simulé.";
                        c.state = accepted ? "acceptée" : "expire dans 2:31";
                        c.accepted = accepted;
                        const coopui::TestCardLayout T = coopui::layoutTestCard(ui, card, c);
                        for (const Rect& r : {T.title, T.state, T.what, T.accept, T.decline}) report(inside(card, r), "invitation à un test : partie hors de la carte", size);
                        report(apart(T.title, T.state) && apart(T.accept, T.decline) && apart(T.what, T.accept) && apart(T.what, T.decline),
                               "invitation à un test : chevauchement", size);
                        report(T.what.y >= T.title.bottom() - 0.5f && T.what.h >= ui.s(18), "invitation à un test : description sans place", size);
                        report(accepted == T.decline.empty(), "invitation à un test : « Refuser » une fois acceptée", size);
                        const std::string ok = accepted ? "Revenir dans le test" : "Accepter et rejoindre";
                        report(ui.text().measure(ok, FontFace::Bold, ui.s(ui.fitFont(ok, FontFace::Bold, 18, T.accept.w - ui.s(20), 0.6f))).x <= T.accept.w - ui.s(20) + 0.5f ||
                                   ui.elide(ok, FontFace::Bold, 18 * 0.6f, T.accept.w - ui.s(20)) != ok,
                               "invitation à un test : « Accepter et rejoindre » déborde", size);
                        coopui::drawTestCard(ui, "card", card, c);
                    }
                    // A friend of « Inviter un ami »: invited, « Annuler l'invitation » at its right.
                    const Rect frow{ui.s(40), ui.s(320), w, ui.s(58)};
                    const coopui::FriendRow F = coopui::friendRow(ui, frow, true);
                    report(inside(frow, F.item) && inside(frow, F.cancel) && apart(F.item, F.cancel), "ami invité : chevauchement", size);
                    report(F.item.w >= ui.s(60), "ami invité : nom sans place", size);
                    const float cf = ui.fitFont("Annuler l'invitation", FontFace::Bold, 16, F.cancel.w - ui.s(16), 0.6f);
                    report(ui.text().measure("Annuler l'invitation", FontFace::Bold, ui.s(cf)).x <= F.cancel.w - ui.s(16) + 0.5f || F.cancel.w < ui.s(190),
                           "« Annuler l'invitation » déborde", size);
                    const coopui::FriendRow G = coopui::friendRow(ui, frow, false);
                    report(G.cancel.empty() && G.item.w == frow.w, "ami pas invité : toute la ligne", size);
                    // The picker's lines: a planet, an open level, a locked one, a community one.
                    coopui::drawPlanetHeading(ui, {ui.s(40), ui.s(400), w, ui.s(40)}, "Sylvanox");
                    CoopPickRow lr;
                    lr.title = "Les Ruines Suspendues";
                    lr.sub = "au temps · terminez d'abord « La Forêt des Lucioles »";
                    lr.locked = true;
                    coopui::drawLevelRow(ui, "lvl", {ui.s(40), ui.s(450), w, ui.s(64)}, lr, false, false);
                    lr.locked = false;
                    lr.author = longName;
                    lr.sub = "version 3 · EXTRÊME · progression";
                    lr.extreme = true;
                    coopui::drawLevelRow(ui, "lvl2", {ui.s(40), ui.s(520), w, ui.s(64)}, lr, true, true);
                    int active = 0;
                    coopui::segmented(ui, "seg", {ui.s(40), ui.s(600), w, ui.s(40)}, {"Invitations reçues (12)", "Salons publics (3)"}, active);
                }
                ui.end();
            }
        }
        i18n::setLanguage(Language::French);
        // The lobby itself, on this PC then online (signed out): drawn, nothing breaks.
        app.setWindowSize(1280, 720);
        app.renderer().refreshOutputSize();
        app.switchScene(makeCoopLobby(g));
        app.runFrames(30);
        CoopSetup previous;
        previous.mode = CoopSetup::Mode::Online;
        previous.levelId = "sylvanox_01";
        app.switchScene(makeCoopLobby(g, previous));
        app.runFrames(30);
    }
    app.shutdown();
}

TEST_CASE("coop lobby (2.121): its texts and the server's new ones in English (i18n audit)") {
    i18n::setLanguage(Language::English);
    i18n::startAudit();
    std::vector<std::string> texts;
    // The lines of the lobby: rooms (invitations, public ones), the level picker, the boards.
    for (int variant = 0; variant < 6; ++variant) {
        coopui::RoomLine l;
        l.community = variant % 2 == 1;
        l.version = variant == 3 ? 0 : 3;
        l.showMode = variant >= 2;
        l.extreme = variant == 4;
        l.started = variant == 5;
        l.players = 2;
        if (variant == 2) l.why = "autre version des règles : mettez le jeu à jour";
        if (variant == 3) l.why = "autre version du niveau : mettez le jeu à jour";
        if (variant == 4) l.why = "complet";
        texts.push_back(coopui::roomPlaces(l));
        if (!coopui::roomDetail(l).empty()) texts.push_back(coopui::roomDetail(l));
    }
    ContentDatabase content;
    content.reload();
    const auto levels = findCoopLevels(content, Json::object(), {});
    Progression prog;
    for (const CoopPickRow& r : coopPickRows(levels, std::string(), [&](const CoopLevel& l) { return coopLockReason(l, prog, content); }))
        texts.push_back(r.kind == CoopPickRow::Kind::Level ? r.sub : r.title);
    texts.push_back(coopModeLabel(true));
    texts.push_back(coopModeLabel(false));
    texts.push_back("version 3 · " + std::string(coopModeLabel(false)));
    // 2.145: the banner and the level picker.
    for (const char* t : {"Choisir le niveau", "Choisir ce niveau", "Changement du niveau…", "NIVEAU DU SALON", "NIVEAU CHOISI", "CHOISI PAR L'HÔTE",
                          "Quand il change de niveau, redites « Prêt ».", "Pour toute l'équipe : chacun redit « Prêt » après un changement.",
                          "Le niveau choisi devient celui du salon pour toute l'équipe ; chacun redit « Prêt ».",
                          "Rechercher : nom, planète, auteur, EXTRÊME…", "actuel", "Annuler", "Niveaux en ligne…", "Niveau du salon", " · par ",
                          "Aucun niveau ne correspond à la recherche.", "Aperçu indisponible", "Communauté", "Campagne", kCoopNoCommunity})
        texts.push_back(t);
    texts.push_back("Communauté · version " + std::to_string(3));
    texts.push_back("Verrouillé : planète pas encore ouverte");
    texts.push_back("Difficulté 3,5/5 · Record solo " + LevelTimer::format(83.45f));
    for (const CoopLevel& l : levels) {
        texts.push_back("Campagne · " + l.planet);
        if (!l.bosses.empty()) texts.push_back("Boss : " + l.bosses.front());
    }
    coopboard::Ref ref;
    ref.size = 3;
    texts.push_back(coopboard::bestLine(ref, Json{{"ranking", Json::array()}}));
    // What the server writes (coop.ts, coopRooms.ts, coopTimes.ts): its errors and its reasons; the relay's end.
    for (const char* t : {"Ce salon est complet.", "La partie a déjà commencé.", "Salon introuvable.", "Invitation introuvable.",
                          "Un niveau EXTRÊME se classe à la progression (course à la vérification), pas au temps.",
                          "Cette version du niveau n'est plus classée : mettez le jeu à jour.", "Version du niveau introuvable.",
                          "Cette partie en ligne n'a pas été jouée sur ce niveau.", "temps impossible (sous le minimum du niveau)",
                          "temps au-delà de la limite du niveau", "entrées des joueurs absentes du replay", "fin du niveau absente du replay",
                          "L'hôte a annulé votre invitation.", "Place libre : un ami invité, ou tout joueur connecté (salon public), la prend en entrant."})
        texts.push_back(t);
    for (const std::string& t : texts) (void)i18n::tr(t);
    const auto found = i18n::auditFindings();
    for (const auto& f : found) std::printf("  [%s] %s -> %s (%s)\n", f.reason.c_str(), f.text.c_str(), f.shown.c_str(), f.part.c_str());
    CHECK(found.empty());
    i18n::stopAudit();
    i18n::setLanguage(Language::French);
}

TEST_CASE("coop lobby (2.145): the level chosen stays chosen — the shoulders, the picker, a window that takes every input") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        g.progression.unlockAll = true;
        g.progression.coopLevel.clear();
        app.pushScene(std::make_unique<Blank>());
        auto view = [&]() -> CoopLobbyView {
            const Scene* top = app.topScene();
            const std::optional<CoopLobbyView> v = top ? coopLobbyView(*top) : std::nullopt;
            return v ? *v : CoopLobbyView{};
        };
        auto open = [&] {
            const Scene* before = app.topScene();
            app.switchScene(makeCoopLobby(g));
            for (int i = 0; i < 600 && (app.topScene() == before || !view().loaded); ++i) app.runFrames(1);
            app.runFrames(40);  // the fade over: the lobby takes the keys
        };
        open();
        CHECK(view().loaded);
        const std::string first = view().chosen;
        CHECK(first.rfind("campaign:", 0) == 0);
        // The shoulders (E, Q: the next, the previous tab) change where the team plays, never the level — before 2.145 they
        // turned the level panel's « Campagne / Communauté » too, and the level went with them.
        pressKey(app, SDL_SCANCODE_E, SDLK_E);
        CHECK(view().mode == 1);
        CHECK(view().chosen == first);
        pressKey(app, SDL_SCANCODE_Q, SDLK_Q);
        CHECK(view().mode == 0);
        CHECK(view().chosen == first);
        // « Choisir le niveau » (Entrée on it): the picker opens on the current level.
        g.ui.setFocus("coop/level");
        pressKey(app, SDL_SCANCODE_RETURN, SDLK_RETURN);
        CHECK(view().picking);
        CHECK(view().looked == first);
        // Behind it nothing reacts: the shoulders leave the mode as it is.
        pressKey(app, SDL_SCANCODE_E, SDLK_E);
        CHECK(view().mode == 0);
        CHECK(view().picking);
        // Down: the next level looked at (the choice unchanged); Entrée chooses it, the picker closes, the choice kept.
        pressKey(app, SDL_SCANCODE_DOWN, SDLK_DOWN);
        const std::string next = view().looked;
        CHECK(!next.empty());
        CHECK(next != first);
        CHECK(view().chosen == first);
        pressKey(app, SDL_SCANCODE_RETURN, SDLK_RETURN);
        CHECK(!view().picking);
        CHECK(view().chosen == next);
        CHECK(g.progression.coopLevel == next);
        // Échap in the picker: nothing changes.
        g.ui.setFocus("coop/level");
        pressKey(app, SDL_SCANCODE_RETURN, SDLK_RETURN);
        CHECK(view().picking);
        pressKey(app, SDL_SCANCODE_DOWN, SDLK_DOWN);
        pressKey(app, SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
        CHECK(!view().picking);
        CHECK(view().chosen == next);
        // The lobby opened again: the level chosen last.
        open();
        CHECK(view().chosen == next);
        // Drawn with the picker open and closed, 1280 × 720 and 1920 × 1080, French and English: nothing breaks; in English
        // nothing is left in French (the i18n audit of every text drawn: the banner, the picker, its preview).
        std::vector<i18n::AuditFinding> found;
        for (const Language lang : {Language::French, Language::English}) {
            i18n::setLanguage(lang);
            if (lang == Language::English) {
                CHECK(i18n::tr("Choisir le niveau") == "Choose the level");  // the dictionary is the game's
                i18n::startAudit();
            }
            for (const Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}}) {
                app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                app.renderer().refreshOutputSize();
                app.runFrames(2);
                if (!view().picking) {
                    g.ui.setFocus("coop/level");
                    pressKey(app, SDL_SCANCODE_RETURN, SDLK_RETURN);
                }
                CHECK(view().picking);
                pressKey(app, SDL_SCANCODE_DOWN, SDLK_DOWN);  // another level's preview
                app.runFrames(3);
                pressKey(app, SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
                CHECK(!view().picking);
                app.runFrames(3);
            }
            if (lang == Language::English) {
                found = i18n::auditFindings();
                i18n::stopAudit();
            }
        }
        for (const i18n::AuditFinding& f : found) std::fprintf(stderr, "  i18n audit: %s · %s\n", f.reason.c_str(), f.text.c_str());
        CHECK(found.empty());
        i18n::setLanguage(Language::French);
    }
    app.shutdown();
}
