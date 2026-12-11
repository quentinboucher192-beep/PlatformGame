// 2.142, the tab « Contributions » of a raid's pause (ui/online/ContribBoard, docs/RAIDS.md « Le tableau des contributions
// par boss »): every boss of the raid (Asterion's seven gigaboss and the Cœur; L'Horloger's Dôme, its six guardians and
// l'Innommé) with its sprite and its life, « Raid entier », each group, « Mon groupe », each player's numbers (« — » when
// nobody knows them, never invented), the server's answer read as it is (my clan's groups, every boss's life or its
// phases only), and the tab itself in a raid's pause (an administrator's test of Asterion and of L'Horloger, « Simuler un
// raid complet »): its choices and its bosses on ← →, the keyboard and the gamepad, nothing over anything.

#include <SDL3/SDL.h>

#include <algorithm>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "game/GameServices.h"
#include "game/online/Raids.h"
#include "game/raid/Horloger.h"
#include "game/raid/RaidBranch.h"
#include "tests/TestFramework.h"
#include "ui/online/ContribBoard.h"
#include "ui/screens/HorlogerDome.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/PauseMenu.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;
using namespace cosmic::contribboard;
namespace fs = std::filesystem;

namespace {

const Line* lineOf(const Entry& e, const std::string& name) {
    for (const Line& l : e.lines)
        if (l.name == name) return &l;
    return nullptr;
}

std::vector<std::string> names(const std::vector<Line>& lines) {
    std::vector<std::string> out;
    for (const Line& l : lines) out.push_back(l.name);
    return out;
}

std::string ago(int seconds) { return "il y a " + std::to_string(seconds / 60) + " min"; }

/// The answer of GET …/contributions for Asterion (server/src/raidContributions.ts): my clan « AUBE », my group 1 (its
/// instance in the CRÂNE played live here, an earlier one in the BRAS DROIT), the group 2 in the BRAS DROIT (a player whose
/// name the server does not know, an old zone table).
Json asterionBoard() {
    return Json::parse(R"({
      "raid": "asterion", "clan_tag": "AUBE", "my": {"group": 1},
      "groups": [
        {"group": 1, "name": "[AUBE]·1", "mine": true, "instances": [
          {"branch": "asterion_crane", "zone": 2, "players": 1, "wiped": true, "mine": true, "fight": null,
           "rows": [{"name": "Vega", "me": false, "seat": 1, "from": 0, "record": null,
                     "zones": {"boss_damage": 0, "damage": 2500, "support": 0, "mechanisms": 1, "objectives": 1, "mini_damage": 0,
                               "deaths": 1, "revives": 0, "revived": 0, "v2": true, "tables": 1}, "missions": []}]},
          {"branch": "asterion_crane", "zone": 4, "players": 2, "wiped": false, "mine": true, "fight": {"phase": 4, "fallen": true, "fallen_ago": 180},
           "rows": [{"name": "Lyra", "me": true, "seat": 0, "from": 0, "record": {"damage": 99000, "boss_damage": 88000, "avoided": 0, "blocks": 0, "rescues": 0,
                     "vents": 0, "weak_points": 0, "objectives": 0, "ticks": 100, "gigaboss": true}, "zones": null, "missions": []}]},
          {"branch": "asterion_bras_droit", "zone": 3, "players": 2, "wiped": true, "mine": true, "fight": null,
           "rows": [{"name": "Lyra", "me": true, "seat": 0, "from": 0,
                     "record": {"damage": 52000, "boss_damage": 30000, "avoided": 1200, "blocks": 3, "rescues": 1, "vents": 2, "weak_points": 4,
                                "objectives": 2, "ticks": 12000, "gigaboss": false},
                     "zones": {"boss_damage": 30000, "damage": 52000, "support": 5, "mechanisms": 6, "objectives": 2, "mini_damage": 1000,
                               "deaths": 1, "revives": 2, "revived": 1, "v2": true, "tables": 3}, "missions": []},
                    {"name": "Kael", "me": false, "seat": 1, "from": 0, "record": null,
                     "zones": {"boss_damage": 9000, "damage": 15000, "support": 1, "mechanisms": 2, "objectives": 0, "mini_damage": 0,
                               "deaths": 3, "revives": 0, "revived": 2, "v2": true, "tables": 2}, "missions": []}]}]},
        {"group": 2, "name": "[AUBE]·2", "mine": false, "instances": [
          {"branch": "asterion_bras_droit", "zone": 2, "players": 2, "wiped": false, "mine": false, "fight": {"phase": 2, "fallen": false, "fallen_ago": null},
           "rows": [{"name": "Orion", "me": false, "seat": 0, "from": 0,
                     "record": {"damage": 80000, "boss_damage": 60000, "avoided": 0, "blocks": 0, "rescues": 0, "vents": 1, "weak_points": 7,
                                "objectives": 1, "ticks": 9000, "gigaboss": false}, "zones": null, "missions": []},
                    {"name": "", "me": false, "seat": 1, "from": 120, "record": null,
                     "zones": {"boss_damage": 500, "damage": 700, "support": 0, "mechanisms": 1, "objectives": 0, "mini_damage": 0,
                               "deaths": 0, "revives": 0, "revived": 0, "v2": false, "tables": 1}, "missions": []}]}]}
      ],
      "bosses": [
        {"branch": "asterion_crane", "open": true, "fallen": true, "fallen_ago": 180, "health": 0, "phase": null, "groups": 0,
         "fights": [{"group": "[AUBE]·1", "mine": true, "phase": 4, "fallen": true}, {"group": "[NEBU]·1", "mine": false, "phase": 3, "fallen": false}]},
        {"branch": "asterion_bras_droit", "open": true, "fallen": false, "fallen_ago": null, "health": null, "phase": 2, "groups": 3,
         "fights": [{"group": "[AUBE]·2", "mine": true, "phase": 2, "fallen": false}]},
        {"branch": "asterion_torse", "open": true, "fallen": false, "fallen_ago": null, "health": null, "phase": null, "groups": 0, "fights": []},
        {"branch": "asterion_coeur", "open": false, "fallen": false, "fallen_ago": null, "health": null, "phase": null, "groups": 0, "fights": []}
      ],
      "heart": {"open": false, "fallen": false, "health": null, "phase": null}
    })");
}

/// A mission of a world (its id, its name as the board writes it).
std::pair<std::string, std::string> missionOf(const std::string& world) {
    const raid::Branch* b = raid::Branch::byId(world);
    if (b)
        for (const raid::ObjectiveInfo& o : b->objectives)
            if (o.role == "mission") return {o.id, o.label.substr(0, o.label.find(" ("))};
    return {};
}

// ------------------------------------------------------------------------------------------------ the pause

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

void pad(SDL_GamepadButton b) {
    SDL_Event down{};
    down.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    down.gbutton.button = static_cast<Uint8>(b);
    down.gbutton.down = true;
    SDL_PushEvent(&down);
    SDL_Event up = down;
    up.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
    up.gbutton.down = false;
    SDL_PushEvent(&up);
}

struct Rig {
    Application app;
    std::unique_ptr<GameServices> g;
    std::vector<std::string> texts;  // the texts drawn by the last frame
    uint64_t frameSeen = 0;
    Rig(int w, int h) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = w;
        cfg.height = h;
        cfg.vsync = false;
        app.init(cfg);
        app.headlessDt = 1.0f / 30.0f;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        app.onSceneRender = [this](bool covered) { g->ui.sceneInput = !covered; };
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->progression.asterionFilmSeen = true;
        g->settings.language = "fr";
        g->applySettings();
        app.text().setListener([this](std::string_view s, const Rect&, const Rect&) {
            if (app.frameIndex() != frameSeen) {
                frameSeen = app.frameIndex();
                texts.clear();
            }
            texts.emplace_back(s);
        });
    }
    ~Rig() {
        app.text().setListener(nullptr);
        g->online.shutdown();
        app.shutdown();
        app.onSceneRender = nullptr;
    }
    void press(SDL_Scancode sc, SDL_Keycode k, int frames = 4) {
        key(sc, k);
        app.runFrames(frames);
    }
    void button(SDL_GamepadButton b, int frames = 4) {
        pad(b);
        app.runFrames(frames);
    }
    bool drawn(const std::string& text) const { return count(text) > 0; }
    int count(const std::string& text) const { return static_cast<int>(std::count(texts.begin(), texts.end(), text)); }
};

Rect ink(const Rect& r) { return {r.x + 0.5f, r.y + r.h * 0.12f, std::max(0.0f, r.w - 1.0f), r.h * 0.76f}; }
bool overlap(const Rect& a, const Rect& b) { return a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f; }
bool within(const Rect& r, const Rect& box) { return r.x >= box.x - 0.5f && r.y >= box.y - 0.5f && r.right() <= box.right() + 0.5f && r.bottom() <= box.bottom() + 0.5f; }

/// The board drawn last: its texts inside the pause's panel, none over another.
void checkBoard(const std::string& what) {
    const PauseMenu* m = PauseMenu::drawnLast();
    CHECK(m != nullptr);
    if (!m) return;
    const std::vector<Rect>& boxes = drawnTexts();
    CHECK(boxes.size() > 10);
    int problems = 0;
    for (size_t i = 0; i < boxes.size(); ++i) {
        if (!within(boxes[i], m->layout().panel)) ++problems;
        for (size_t k = i + 1; k < boxes.size(); ++k)
            if (overlap(ink(boxes[i]), ink(boxes[k]))) ++problems;
    }
    if (problems) std::fprintf(stderr, "  board %s: %d texts out of place\n", what.c_str(), problems);
    CHECK(problems == 0);
}

const char* kGroup = "raidgame/pause/contrib/group";
const char* kSort = "raidgame/pause/contrib/sort";
const char* kStrip = "raidgame/pause/contrib/bosses";

/// The pause opened on « Contributions » (Échap, then E).
void openTab(Rig& rig) {
    rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
    CHECK(rig.g->ui.navigable("raidgame/pause/resume"));
    rig.press(SDL_SCANCODE_E, SDLK_E, 10);
    CHECK(PauseMenu::drawnLast() && PauseMenu::drawnLast()->tab() == 1);
    CHECK(rig.g->ui.navigable(kGroup));
    CHECK(rig.g->ui.navigable(kSort));
    CHECK(rig.g->ui.navigable(kStrip));
}

}  // namespace

TEST_CASE("contributions board (2.142): every boss of both raids, its sprite the bestiary's, nothing known before anything is read") {
    for (const std::string raidId : {"asterion", "horloger"}) {
        const Model m = base(raidId);
        CHECK(m.raid == raidId);
        CHECK(m.entries.size() == 8);
        for (size_t i = 0; i < m.entries.size(); ++i) {
            const Entry& e = m.entries[i];
            CHECK(entryOf(m, e.branch) == static_cast<int>(i));
            CHECK(!e.name.empty() && !e.place.empty());
            CHECK(e.lines.empty());
            CHECK(e.precision == 0);
            if (e.kind == Entry::Kind::Dome) continue;
            CHECK(!e.enemy.empty());
            CHECK(fs::exists(Paths::dataDir() / "enemies" / (e.enemy + ".json")));
            CHECK(e.life == Life::Unknown);
            CHECK(lifeText(e) == "Inconnu sur cet ordinateur");
        }
        CHECK(groupChoices(m) == std::vector<std::string>{"Raid entier"});
        CHECK(groupOfChoice(m, 0) == -1);
        CHECK(m.entries.back().kind == Entry::Kind::Final);
        CHECK(m.entries.back().shared);
        if (raidId == "asterion") {
            CHECK(m.entries.back().part == raid::kHeartPart);
            CHECK(m.entries.back().enemy == "asterion_coeur");
            CHECK(m.entries[0].branch == "asterion_crane" && m.entries[0].enemy == "skullmaw");
            for (size_t i = 0; i + 1 < m.entries.size(); ++i) CHECK(m.entries[i].kind == Entry::Kind::Boss && !m.entries[i].shared);
            CHECK(columns(m.entries[0]).size() == 7);
        } else {
            CHECK(m.entries[0].kind == Entry::Kind::Dome);
            CHECK(m.entries[0].worlds.size() == 6);
            CHECK(lifeText(m.entries[0]) == "Réparation des mondes inconnue ici");
            CHECK(columns(m.entries[0]).front() == "Missions");
            CHECK(m.entries[1].branch == "horloger_serre" && m.entries[1].enemy == "jardinier" && m.entries[1].shared);
            CHECK(m.entries.back().branch == raid::kInnommePart && m.entries.back().enemy == "innomme");
        }
    }
}

TEST_CASE("contributions board (2.142): Asterion from the server — my clan's groups, « Mon groupe », each boss's life, a number nobody knows « — »") {
    const raids::Board board = raids::parseBoard(asterionBoard());
    CHECK(board.valid);
    CHECK(board.clanTag == "AUBE" && board.myGroup == 1);
    CHECK(board.groups.size() == 2 && board.bosses.size() == 4);
    Model m = base("asterion");
    // Played live here: my group's instance in the CRÂNE (its numbers come from this computer's simulation, not twice).
    addServer(m, board, 1, "asterion_crane", ago);
    CHECK(groupChoices(m) == (std::vector<std::string>{"Raid entier", "[AUBE]·1", "[AUBE]·2", "Mon groupe"}));
    CHECK(m.mine == 0);
    CHECK(groupOfChoice(m, 3) == 0);
    CHECK(groupOfChoice(m, 2) == 1);

    // The CRÂNE: fallen 3 min ago; my instance played here not read from the server (its numbers are this computer's), my
    // group's earlier one there read.
    const Entry& crane = m.entries[static_cast<size_t>(entryOf(m, "asterion_crane"))];
    CHECK(crane.lines.size() == 1);
    CHECK(lineOf(crane, "Vega") != nullptr);
    CHECK(lineOf(crane, "Lyra") == nullptr);
    CHECK(crane.life == Life::Fallen);
    CHECK(crane.precision == 1);
    CHECK(lifeText(crane) == "Vaincu · il y a 3 min");
    CHECK(lifeText(crane, true) == "Vaincu");
    CHECK(crane.fights == (std::vector<std::string>{"[AUBE]·1 · vaincu", "[NEBU]·1 · phase 3"}));

    // The BRAS DROIT: its phase only (the server never knows a gigaboss's health), three groups in it.
    const int bi = entryOf(m, "asterion_bras_droit");
    const Entry& bras = m.entries[static_cast<size_t>(bi)];
    CHECK(bras.life == Life::Fighting);
    CHECK(bras.health < 0.0f);
    CHECK(bras.phase == 2);
    CHECK(bras.groupsHere == 3);
    CHECK(lifeText(bras) == "Phase 2 · vie exacte inconnue");
    CHECK(lifeText(bras, true) == "Phase 2");
    CHECK(bras.note.find("phases") != std::string::npos);
    CHECK(bras.lines.size() == 4);
    const Line* lyra = lineOf(bras, "Lyra");
    const Line* kael = lineOf(bras, "Kael");
    const Line* orion = lineOf(bras, "Orion");
    const Line* gone = lineOf(bras, "Joueur parti (place 2)");
    CHECK(lyra && kael && orion && gone);
    if (!lyra || !kael || !orion || !gone) return;
    CHECK(lyra->me && !kael->me && !orion->me);
    CHECK(lyra->group == 0 && kael->group == 0 && orion->group == 1 && gone->group == 1);
    CHECK(!gone->verbatim && orion->verbatim);
    // Each column: the record's numbers, else the zones', else unknown.
    CHECK(value(bras, *lyra, 0) == 30000);
    CHECK(value(bras, *kael, 0) == 9000);  // its zone tables (no record yet)
    CHECK(value(bras, *gone, 0) == 500);   // an old table: its mini-bosses not counted apart
    CHECK(value(bras, *lyra, 1) == 4);
    CHECK(value(bras, *kael, 1) == -1);  // weak points: only a record knows them
    CHECK(value(bras, *lyra, 2) == 6);
    CHECK(value(bras, *orion, 2) == 1);  // its vents (no zone table)
    CHECK(value(bras, *lyra, 3) == 4);   // blocks + rescues
    CHECK(value(bras, *lyra, 4) == 1);
    CHECK(value(bras, *kael, 4) == 3);
    CHECK(value(bras, *orion, 4) == -1);  // deaths: only a zone table knows them
    CHECK(value(bras, *gone, 4) == -1);   // … of 2.78 on
    CHECK(value(bras, *lyra, 5) == 2);
    CHECK(value(bras, *lyra, 6) == 2);
    // « Raid entier », sorted by the damage to the boss, then by the deaths (the unknown last, by name).
    View v;
    v.entry = bi;
    CHECK(names(shown(m, bras, v)) == (std::vector<std::string>{"Orion", "Lyra", "Kael", "Joueur parti (place 2)"}));
    v.sort = 4;
    CHECK(names(shown(m, bras, v)) == (std::vector<std::string>{"Kael", "Lyra", "Joueur parti (place 2)", "Orion"}));
    // A group, « Mon groupe ».
    v.sort = 0;
    v.choice = 2;
    CHECK(names(shown(m, bras, v)) == (std::vector<std::string>{"Orion", "Joueur parti (place 2)"}));
    v.choice = 3;
    CHECK(names(shown(m, bras, v)) == (std::vector<std::string>{"Lyra", "Kael"}));
    // The details of a player: everything the record and the tables count, what is not known said so.
    const std::string dl = details(bras, *lyra);
    CHECK(dl.find("Dégâts totaux ") == 0);
    CHECK(dl.find("coups bloqués 3") != std::string::npos);
    CHECK(dl.find("évents fermés 2") != std::string::npos);
    CHECK(dl.find("réanimé 1 fois") != std::string::npos);
    CHECK(details(bras, *kael).find("pas encore validé") != std::string::npos);
    CHECK(details(bras, *gone).find("non comptées") != std::string::npos);

    // The TORSE: nobody reached it; the Cœur: closed until the seven fall; a part the server did not name: unknown.
    const Entry& torse = m.entries[static_cast<size_t>(entryOf(m, "asterion_torse"))];
    CHECK(torse.life == Life::NotReached);
    CHECK(lifeText(torse) == "Pas encore atteint");
    const Entry& heart = m.entries[static_cast<size_t>(entryOf(m, "asterion_coeur"))];
    CHECK(heart.life == Life::Sealed);
    CHECK(lifeText(heart) == "Fermé");
    CHECK(m.entries[static_cast<size_t>(entryOf(m, "asterion_bras_gauche"))].life == Life::Unknown);

    // A boss this computer simulates is known better than the server's phases: left as it is.
    Model sim = base("asterion");
    Entry& own = sim.entries[static_cast<size_t>(entryOf(sim, "asterion_bras_droit"))];
    own.precision = 2;
    own.life = Life::Fighting;
    own.health = 0.5f;
    own.phase = 2;
    addServer(sim, board, 0, std::string(), ago);
    CHECK(own.life == Life::Fighting && own.health == 0.5f);
    CHECK(lifeText(own) == "50 % · phase 2");
    CHECK(own.lines.size() == 4);
    // Without the server's answer: nothing added.
    Model none = base("asterion");
    addServer(none, raids::parseBoard(Json()), 1, "asterion_crane", ago);
    CHECK(none.groups.empty() && none.mine == -1);
    CHECK(none.entries[0].life == Life::Unknown);
}

TEST_CASE("contributions board (2.142): L'Horloger from the server — the Dôme's worlds and missions, a guardian's shared life, asleep, fallen, l'Innommé sealed") {
    const auto [missionId, missionName] = missionOf("horloger_serre");
    CHECK(!missionId.empty());
    Json j = Json::parse(R"({
      "raid": "horloger", "clan_tag": "AUBE", "my": {"group": 2},
      "groups": [
        {"group": 1, "name": "[AUBE]·1", "mine": false, "instances": [
          {"branch": "horloger_serre", "zone": 2, "players": 1, "wiped": false, "mine": false, "fight": null,
           "rows": [{"name": "Nova", "me": false, "seat": 0, "from": 0, "record": null,
                     "zones": {"boss_damage": 0, "damage": 4000, "support": 0, "mechanisms": 3, "objectives": 1, "mini_damage": 0,
                               "deaths": 0, "revives": 0, "revived": 0, "v2": true, "tables": 2}, "missions": []}]}]},
        {"group": 2, "name": "[AUBE]·2", "mine": true, "instances": [
          {"branch": "horloger_serre", "zone": 3, "players": 1, "wiped": false, "mine": true, "fight": {"phase": 2, "fallen": false, "fallen_ago": null},
           "rows": [{"name": "Lyra", "me": true, "seat": 0, "from": 0, "record": null,
                     "zones": {"boss_damage": 3000, "damage": 6000, "support": 1, "mechanisms": 5, "objectives": 2, "mini_damage": 0,
                               "deaths": 1, "revives": 1, "revived": 0, "v2": true, "tables": 3}, "missions": []}]},
          {"branch": "horloger_glacier", "zone": 1, "players": 1, "wiped": false, "mine": true, "fight": null,
           "rows": [{"name": "Lyra", "me": true, "seat": 0, "from": 0, "record": null,
                     "zones": {"boss_damage": 0, "damage": 2000, "support": 0, "mechanisms": 2, "objectives": 1, "mini_damage": 0,
                               "deaths": 2, "revives": 0, "revived": 1, "v2": true, "tables": 1}, "missions": []}]}]}
      ],
      "bosses": [
        {"branch": "horloger_serre", "open": true, "state": "eveille", "fallen": false, "fallen_ago": null, "health": 7000, "phase": 2, "repair": 100,
         "groups": 2, "fights": [{"group": "[AUBE]·2", "mine": true, "phase": 2, "fallen": false}]},
        {"branch": "horloger_glacier", "open": true, "state": "tombe", "fallen": true, "fallen_ago": 600, "health": 0, "phase": null, "repair": 100, "groups": 0, "fights": []},
        {"branch": "horloger_forge", "open": true, "state": "endormi", "fallen": false, "fallen_ago": null, "health": null, "phase": null, "repair": 40, "groups": 1, "fights": []},
        {"branch": "horloger_ruines", "open": true, "state": "endormi", "fallen": false, "health": null, "phase": null, "repair": 0, "groups": 0, "fights": []},
        {"branch": "horloger_archives", "open": true, "state": "endormi", "fallen": false, "health": null, "phase": null, "repair": 0, "groups": 0, "fights": []},
        {"branch": "horloger_cadran", "open": true, "state": "endormi", "fallen": false, "health": null, "phase": null, "repair": 0, "groups": 0, "fights": []},
        {"branch": "horloger_montee", "open": false, "state": "scelle", "fallen": false, "fallen_ago": null, "health": null, "phase": null, "repair": null, "groups": 0, "fights": []}
      ],
      "heart": null
    })");
    j["groups"][1]["instances"][0]["rows"][0]["missions"] = Json::array({"horloger_serre:" + missionId});
    j["groups"][0]["instances"][0]["rows"][0]["missions"] = Json::array({"horloger_serre:" + missionId, "horloger_serre:not_a_mission"});
    const raids::Board board = raids::parseBoard(j);
    CHECK(board.valid && board.raid == "horloger" && board.myGroup == 2);
    Model m = base("horloger");
    addServer(m, board, board.myGroup, std::string(), ago);  // the Dôme's screen: nothing played live
    CHECK(groupChoices(m) == (std::vector<std::string>{"Raid entier", "[AUBE]·1", "[AUBE]·2", "Mon groupe"}));
    CHECK(m.mine == 1);

    // The Dôme: each world's repair, each player's worlds added up (Lyra: la Serre and le Glacier), their missions.
    const Entry& dome = m.entries[0];
    CHECK(dome.kind == Entry::Kind::Dome);
    CHECK(dome.worlds.size() == 6 && dome.worlds[0].repair == 100 && dome.worlds[1].repair == 100 && dome.worlds[2].repair == 40);
    CHECK(lifeText(dome) == "2 / 6 mondes réparés");
    const Line* lyra = lineOf(dome, "Lyra");
    const Line* nova = lineOf(dome, "Nova");
    CHECK(lyra && nova);
    if (!lyra || !nova) return;
    CHECK(value(dome, *lyra, 0) == 1);  // one mission
    CHECK(lyra->s.missions == std::vector<std::string>{missionName});
    CHECK(value(dome, *lyra, 1) == 3);   // objectives, both worlds
    CHECK(value(dome, *lyra, 2) == 7);   // mechanisms
    CHECK(value(dome, *lyra, 3) == 8000);
    CHECK(value(dome, *lyra, 4) == 3);   // deaths
    CHECK(value(dome, *nova, 0) == 1);   // the unknown mission id: not counted
    CHECK(details(dome, *lyra).find("Missions : " + missionName) != std::string::npos);
    View v;
    v.sort = 2;
    CHECK(names(shown(m, dome, v)) == (std::vector<std::string>{"Lyra", "Nova"}));
    v.choice = 1;
    CHECK(names(shown(m, dome, v)) == std::vector<std::string>{"Nova"});

    // La Serre: its guardian awake, one life shared by every group (70 %, phase 2); its own lines.
    const Entry& serre = m.entries[static_cast<size_t>(entryOf(m, "horloger_serre"))];
    CHECK(serre.life == Life::Fighting);
    CHECK(std::abs(serre.health - 0.7f) < 0.001f);
    CHECK(lifeText(serre) == "70 % · phase 2");
    CHECK(serre.lines.size() == 2);
    CHECK(serre.groupsHere == 2);
    // Le Glacier: fallen 10 min ago; la Forge: asleep (its world 40 % repaired); l'Innommé: sealed.
    const Entry& glacier = m.entries[static_cast<size_t>(entryOf(m, "horloger_glacier"))];
    CHECK(glacier.life == Life::Fallen);
    CHECK(lifeText(glacier) == "Vaincu · il y a 10 min");
    const Entry& forge = m.entries[static_cast<size_t>(entryOf(m, "horloger_forge"))];
    CHECK(forge.life == Life::Asleep);
    CHECK(lifeText(forge) == "Endormi · monde réparé à 40 %");
    const Entry& innomme = m.entries.back();
    CHECK(innomme.life == Life::Sealed);
    CHECK(lifeText(innomme) == "Scellé");
}

TEST_CASE("contributions board (2.142): L'Horloger's local test — the Dôme from the session's worlds, no number invented") {
    const raid::Horloger* h = raid::Horloger::builtin();
    CHECK(h != nullptr);
    if (!h) return;
    const raid::Branch* serre = raid::Branch::byId("horloger_serre");
    CHECK(serre != nullptr);
    if (!serre) return;
    uint32_t repaired = 0;
    for (const raid::ObjectiveInfo& o : serre->objectives)
        if (o.role == "ambush" || o.role == "mission") repaired |= 1u << o.index;
    Model m = base("horloger");
    fromDome(m, raid::localDome(*h, {{"horloger_serre", repaired}}));
    CHECK(m.entries[0].worlds[0].repair == 100);
    const Entry& e = m.entries[static_cast<size_t>(entryOf(m, "horloger_serre"))];
    CHECK(e.life == Life::Fighting);
    CHECK(e.health < 0.0f);  // its shared life is read in its arena only
    CHECK(lifeText(e) == "En combat · vie inconnue");
    const Entry& forge = m.entries[static_cast<size_t>(entryOf(m, "horloger_forge"))];
    CHECK(forge.life == Life::Asleep);
    CHECK(m.entries.back().life == Life::Sealed);
    CHECK(m.entries.back().note.find("(0 / 6)") != std::string::npos);
    for (const Entry& x : m.entries) CHECK(x.lines.empty());
}

TEST_CASE("pause « Contributions » (2.142): an administrator's test of Asterion and of L'Horloger — its bosses, its group, the keys and the gamepad") {
    for (const auto& [sw, sh] : {std::pair{1280, 720}, std::pair{1920, 1080}})
        for (const std::string branch : {"asterion_bras_droit", "horloger_serre"}) {
            Rig rig(sw, sh);
            UIContext& ui = rig.g->ui;
            const bool horloger = branch == "horloger_serre";
            const Model m = base(horloger ? "horloger" : "asterion");
            const int own = entryOf(m, branch);
            CHECK(own >= 0);
            raid::localMasks().clear();
            RaidTestSetup t;
            t.branch = horloger ? branch : std::string("bras_droit");
            t.zone = horloger ? 1 : 3;
            t.players = 2;
            t.capture = true;
            rig.app.pushScene(makeRaidTest(*rig.g, t));
            rig.app.runFrames(40);
            openTab(rig);
            // Opened on the boss of its own branch, « Raid entier ».
            CHECK(rig.drawn(m.entries[static_cast<size_t>(own)].place));
            CHECK(rig.drawn("Raid entier"));
            checkBoard(branch);
            // ↓ from the actions reaches the group's choice, then the sort, the bosses, the players.
            ui.setFocus(kGroup);
            rig.app.runFrames(2);
            rig.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
            CHECK(ui.focused(kGroup));  // → changes the choice, never the focus
            CHECK(rig.drawn("Votre groupe (test)"));
            rig.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
            CHECK(rig.drawn("Mon groupe"));
            rig.button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
            CHECK(rig.drawn("Raid entier"));
            rig.press(SDL_SCANCODE_LEFT, SDLK_LEFT);
            CHECK(rig.drawn("Mon groupe"));
            // The sort.
            ui.setFocus(kSort);
            rig.app.runFrames(2);
            const std::vector<std::string> cols = columns(m.entries[static_cast<size_t>(own)]);
            const int first = rig.count(cols[0]), second = rig.count(cols[1]);  // its header, and the choice's value
            rig.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
            CHECK(rig.count(cols[0]) == first - 1);
            CHECK(rig.count(cols[1]) == second + 1);
            CHECK(ui.focused(kSort));
            // The bosses: → the next one (its place on the card), the gamepad back.
            ui.setFocus(kStrip);
            rig.app.runFrames(2);
            const Entry& next = m.entries[static_cast<size_t>((own + 1) % static_cast<int>(m.entries.size()))];
            rig.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
            CHECK(ui.focused(kStrip));
            CHECK(rig.drawn(next.place));
            checkBoard(branch + " next");
            rig.button(SDL_GAMEPAD_BUTTON_DPAD_LEFT);
            CHECK(rig.drawn(m.entries[static_cast<size_t>(own)].place));
            // ↓ leaves the strip for the players' rows (when there are any), ↑ back.
            rig.press(SDL_SCANCODE_DOWN, SDLK_DOWN);
            CHECK(!ui.focused(kStrip));
            rig.press(SDL_SCANCODE_UP, SDLK_UP);
            CHECK(ui.focused(kStrip));
            // The tabs go on: « Carte » next (E), Échap closes the pause.
            rig.press(SDL_SCANCODE_E, SDLK_E, 6);
            CHECK(PauseMenu::drawnLast() && PauseMenu::drawnLast()->tab() == 2);
            rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
            CHECK(!ui.navigable("raidgame/pause/resume"));
            raid::localMasks().clear();
        }
}

TEST_CASE("pause « Contributions » (2.142): « Simuler un raid complet » — every group of the simulated raid, each part's life") {
    for (const std::string raidId : {"asterion", "horloger"}) {
        Rig rig(1280, 720);
        UIContext& ui = rig.g->ui;
        RaidSimSetup sim;
        sim.raid = raidId;
        sim.players = 14;  // seven groups of 2
        sim.capture = true;
        rig.app.pushScene(makeRaidSim(*rig.g, sim));
        rig.app.runFrames(60);
        openTab(rig);
        checkBoard("simulation " + raidId);
        // Every group (Asterion: seven groups of 2; L'Horloger: its groups of up to 8), « Mon groupe » (this computer holds
        // a place), then « Raid entier » again.
        ui.setFocus(kGroup);
        rig.app.runFrames(2);
        int steps = 0;
        bool second = false, mine = false;
        do {
            rig.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
            ++steps;
            second = second || rig.drawn("Groupe 2");
            mine = mine || rig.drawn("Mon groupe");
        } while (!rig.drawn("Raid entier") && steps < 12);
        CHECK(rig.drawn("Raid entier"));
        CHECK(second && mine);
        if (raidId == "asterion") CHECK(steps == 9);
        else CHECK(steps >= 4 && steps <= 9);
        // The bosses: every one of them on → (the Dôme first for L'Horloger), around.
        ui.setFocus(kStrip);
        rig.app.runFrames(2);
        const Model m = base(raidId);
        std::set<std::string> places;
        for (size_t k = 0; k < m.entries.size(); ++k) {
            rig.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
            for (const Entry& e : m.entries)
                if (rig.drawn(e.place)) places.insert(e.place);
        }
        CHECK(places.size() == m.entries.size());
        checkBoard("simulation " + raidId + " bosses");
        rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
    }
}

TEST_CASE("the Dôme's « Contributions » (2.142): its button opens the board (the local test: the session's worlds), Échap comes back") {
    Rig rig(1280, 720);
    UIContext& ui = rig.g->ui;
    raid::localMasks().clear();
    HorlogerDomeSetup setup;
    setup.test.players = 2;
    rig.app.pushScene(makeHorlogerDome(*rig.g, setup));
    rig.app.runFrames(20);
    CHECK(ui.navigable("dome/contrib"));
    ui.setFocus("dome/contrib");
    rig.app.runFrames(2);
    rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 10);
    CHECK(rig.drawn("CONTRIBUTIONS · L'HORLOGER"));
    CHECK(ui.navigable("contribscene/contrib/bosses"));
    CHECK(ui.navigable("contribscene/back"));
    CHECK(rig.drawn("Le Dôme"));
    // → on the bosses: le Jardinier's world.
    ui.setFocus("contribscene/contrib/bosses");
    rig.app.runFrames(2);
    rig.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    CHECK(rig.drawn("La Serre d'Avant"));
    // Its texts inside the screen, none over another.
    const std::vector<Rect>& boxes = drawnTexts();
    int problems = 0;
    for (size_t i = 0; i < boxes.size(); ++i) {
        if (!within(boxes[i], {0, 0, ui.screenW(), ui.screenH()})) ++problems;
        for (size_t k = i + 1; k < boxes.size(); ++k)
            if (overlap(ink(boxes[i]), ink(boxes[k]))) ++problems;
    }
    CHECK(problems == 0);
    rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 10);
    CHECK(!ui.navigable("contribscene/back"));
    CHECK(ui.navigable("dome/contrib"));
}
