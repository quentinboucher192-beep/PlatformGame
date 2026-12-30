// Folders by category in the editors' long lists (ui/widgets/FolderList.h): ADMINISTRATION › Ennemis, the enemy
// editor's list, the level editor's BIBLIOTHÈQUE. The grouping (the folders in their fixed order, the others after them
// alphabetically, the elements alphabetical inside, accents and capitals ignored, an empty folder not shown), a closed
// folder (its header alone, its count kept), a search (every folder holding a match open), the height of the scrolled
// content (headers counted), the open state kept in its file (round trip, never trusted), an enemy's folder and the
// decor's worlds, and the header row itself (measured in French and in English: its name never over its count; opened
// and closed by Entrée and by a click).

#include <SDL3/SDL.h>

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "editors/shared/EditorExplorer.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/core/Scene.h"
#include "game/GameServices.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/levels/DecorAtlas.h"
#include "tests/TestFramework.h"
#include "ui/widgets/FolderList.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

/// The rows as text: "[Folder 3]" for an open header, "[Folder 3 fermé]" for a closed one, the element's index else.
std::vector<std::string> show(const std::vector<folders::Row>& rows) {
    std::vector<std::string> out;
    for (const folders::Row& r : rows)
        out.push_back(r.header ? "[" + r.folder + " " + std::to_string(r.count) + (r.open ? "]" : " fermé]") : std::to_string(r.index));
    return out;
}

fs::path freshDir(const char* name) {
    const fs::path dir = fs::temp_directory_path() / (std::string(name) + "_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    fs::create_directories(dir, ec);
    return dir;
}

const std::vector<folders::Entry> kEntries = {
    {"Robot", "Drone", 0},       {"Créature volante", "Aile de cendre", 1}, {"Robot", "Automate", 2},
    {"Boss", "Pyrrhax", 3},      {"Zèbre", "Rayé", 4},                      {"Créature volante", "écho", 5},
    {"Créature volante", "Éclair", 6}, {"Abeilles", "Reine", 7},           {"Robot", "automate", 8},
};
const std::vector<std::string> kOrder = {"Créature terrestre", "Robot", "Créature volante", "Boss"};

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

void click(float x, float y) {
    SDL_Event move{};
    move.type = SDL_EVENT_MOUSE_MOTION;
    move.motion.x = x;
    move.motion.y = y;
    move.motion.xrel = 2;
    SDL_PushEvent(&move);
    SDL_Event down{};
    down.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    down.button.button = SDL_BUTTON_LEFT;
    down.button.down = true;
    down.button.x = x;
    down.button.y = y;
    SDL_PushEvent(&down);
    SDL_Event up = down;
    up.type = SDL_EVENT_MOUSE_BUTTON_UP;
    up.button.down = false;
    SDL_PushEvent(&up);
}

/// A scene drawing what the test asks for, each frame.
class Probe : public Scene {
public:
    Probe(GameServices& g, std::function<void(UIContext&)> draw) : g_(g), draw_(std::move(draw)) {}
    void render(float) override {
        g_.ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        draw_(g_.ui);
        g_.ui.end();
    }

private:
    GameServices& g_;
    std::function<void(UIContext&)> draw_;
};

}  // namespace

TEST_CASE("folder list: the folders in their order then alphabetically, the elements alphabetical inside, no empty folder") {
    const auto rows = folders::arrange(kEntries, kOrder, nullptr, false);
    // « Créature terrestre » holds nothing: not shown. « Abeilles » and « Zèbre » are not in the order: after it,
    // alphabetically. Inside: accents and capitals ignored (« écho » and « Éclair » between « Aile » and nothing
    // else), then as written (« Automate » before « automate »).
    const std::vector<std::string> want = {"[Robot 3]", "2", "8", "0", "[Créature volante 3]", "1", "5", "6", "[Boss 1]", "3",
                                           "[Abeilles 1]", "7", "[Zèbre 1]", "4"};
    CHECK(show(rows) == want);
    // An element's row knows its folder.
    for (const folders::Row& r : rows)
        if (!r.header) CHECK(r.folder == kEntries[static_cast<size_t>(r.index)].folder);
    // A folder named twice in the order is shown once; no entry at all: no row.
    CHECK(show(folders::arrange(kEntries, {"Boss", "Boss"}, nullptr, false)).front() == "[Boss 1]");
    CHECK(folders::arrange({}, kOrder, nullptr, false).empty());
    // fold: accents and capitals ignored (the order and the searches).
    CHECK(folders::fold("Éclair ÀÇÔ") == "eclair aco");
    CHECK(folders::fold("Cœur") == "coeur");
    CHECK(folders::fold("Robot_42") == "robot_42");
}

TEST_CASE("folder list: a closed folder shows its header alone, a search shows every folder holding a match open") {
    auto isOpen = [](const std::string& f) { return f == "Robot" || f == "Boss"; };  // the others closed
    const auto rows = folders::arrange(kEntries, kOrder, isOpen, false);
    const std::vector<std::string> want = {"[Robot 3]", "2", "8", "0", "[Créature volante 3 fermé]", "[Boss 1]", "3", "[Abeilles 1 fermé]",
                                           "[Zèbre 1 fermé]"};
    CHECK(show(rows) == want);
    // The scrolled content counts the headers (5 × 30) and the elements shown (4 × 60), each followed by its gap.
    CHECK_NEAR(folders::contentHeight(rows, 30.0f, 60.0f, 5.0f), 5 * 35.0 + 4 * 65.0, 0.01);
    // While a search is typed (the entries are what it kept), every folder with a match is open, closed or not.
    const std::vector<folders::Entry> found = {kEntries[1], kEntries[5], kEntries[7]};
    const auto searched = folders::arrange(found, kOrder, isOpen, true);
    CHECK(show(searched) == (std::vector<std::string>{"[Créature volante 2]", "1", "5", "[Abeilles 1]", "7"}));
    // Every folder open by default (no state): every element listed.
    size_t elements = 0;
    for (const folders::Row& r : folders::arrange(kEntries, kOrder, nullptr, false)) elements += r.header ? 0 : 1;
    CHECK(elements == kEntries.size());
}

TEST_CASE("folder list: the open state round-trips through its file, and a bad file gives every folder open") {
    folders::State s;
    CHECK(s.isOpen("admin.enemies", "Boss"));  // open by default
    s.setOpen("admin.enemies", "Boss", false);
    s.setOpen("admin.enemies", "Robot", false);
    s.setOpen("library.5", "Créature volante", false);
    CHECK(!s.isOpen("admin.enemies", "Boss") && !s.isOpen("library.5", "Créature volante"));
    CHECK(s.isOpen("library.5", "Boss") && s.isOpen("enemy_editor", "Robot"));  // per list
    s.setOpen("admin.enemies", "Robot", true);
    CHECK(s.isOpen("admin.enemies", "Robot"));
    CHECK(folders::State::fromJson(s.toJson()) == s);
    // Through a file.
    const fs::path dir = freshDir("cosmic_folders");
    const fs::path file = dir / "editor" / "folders.json";
    CHECK(s.save(file));
    FileUtil::flushWrites();
    const folders::State back = folders::State::load(file);
    CHECK(back == s);
    CHECK(!back.isOpen("admin.enemies", "Boss") && back.isOpen("admin.enemies", "Robot"));
    // Never trusted: no file, not JSON, the wrong shape, values of the wrong kind: every folder open (or what is
    // right in it kept).
    CHECK(folders::State::load(dir / "absent.json") == folders::State{});
    CHECK(FileUtil::writeTextAtomic(dir / "bad.json", "{\"closed\": {\"admin.enemies\": [\"Boss\""));
    CHECK(folders::State::load(dir / "bad.json") == folders::State{});
    for (const char* text : {"[]", "42", "null", "{\"closed\": []}", "{\"closed\": \"Boss\"}", "{\"closed\": {\"a\": \"Boss\"}}", "{\"closed\": {\"a\": {\"b\": 1}}}"}) {
        CHECK(FileUtil::writeTextAtomic(dir / "wrong.json", text));
        CHECK(folders::State::load(dir / "wrong.json") == folders::State{});
    }
    const folders::State mixed = folders::State::fromJson(Json::parse(R"({"closed": {"a": [1, null, "Boss", ["x"], {"y": 2}], "": ["Robot"]}})"));
    CHECK(!mixed.isOpen("a", "Boss") && mixed.isOpen("a", "1") && mixed.isOpen("", "Robot"));
    // Too long a name, too many lists or folders: ignored (the file stays small).
    Json huge = Json::object();
    for (int i = 0; i < 300; ++i) huge["list" + std::to_string(i)] = Json::array({"F"});
    huge["list0"] = Json::array();
    for (int i = 0; i < 1000; ++i) huge["list0"].push_back("f" + std::to_string(i));
    huge["list1"].push_back(std::string(5000, 'x'));
    const folders::State capped = folders::State::fromJson(Json{{"closed", huge}});
    CHECK(capped.toJson()["closed"].size() <= 64);
    CHECK(capped.toJson()["closed"]["list0"].size() <= 256);
    CHECK(capped.isOpen("list1", std::string(5000, 'x')));
    std::error_code ec;
    fs::remove_all(dir, ec);
}

TEST_CASE("folder list: an enemy's folder is its family or « Boss », in the editor's order; the decor's folders are its worlds") {
    EnemyDefinition d;
    d.family = EnemyFamily::Robot;
    CHECK(folders::enemyFolder(d) == "Robot");
    d.family = EnemyFamily::Caster;
    CHECK(folders::enemyFolder(d) == "Utilisateur de pouvoirs");
    d.family = EnemyFamily::MiniBoss;
    CHECK(folders::enemyFolder(d) == "Mini-boss");
    d.isBoss = true;
    CHECK(folders::enemyFolder(d) == "Boss");
    const auto& order = folders::enemyFolderOrder();
    // The families, « Boss », then the regions of L'Outremonde in the order of the world (not alphabetical).
    const size_t families = static_cast<size_t>(EnemyFamily::Count);
    CHECK(order.front() == "Créature terrestre" && order.at(families) == "Boss");
    CHECK(std::vector<std::string>(order.begin() + static_cast<std::ptrdiff_t>(families) + 1, order.end()) ==
          (std::vector<std::string>{"Outremonde › Racines suspendues", "Outremonde › Conduits", "Outremonde › Sables creux",
                                    "Outremonde › Forge noyée", "Outremonde › Lacs du dessous", "Outremonde › Cité des engrenages", "Outremonde › Mer de nuages",
                                    "Outremonde › Jardins à l'envers", "Outremonde › Galeries de poussière",
                                    "Outremonde › Archipel des lunes", "Outremonde › Ciel des épaves", "Outremonde › Cœur de l'Outremonde",
                                    "Outremonde › Cavernes de cristal"}));
    CHECK(show(folders::arrange({{"Outremonde › Lacs du dessous", "Souffleau", 0}, {"Outremonde › Forge noyée", "Lingotin", 1},
                                 {"Outremonde › Sables creux", "Crissel", 2}, {"Outremonde › Conduits", "Fuitard", 3},
                                 {"Outremonde › Racines suspendues", "Bogue", 4}, {"Boss", "Pyrrhax", 5}},
                                order, nullptr, false)) ==
          (std::vector<std::string>{"[Boss 1]", "5", "[Outremonde › Racines suspendues 1]", "4", "[Outremonde › Conduits 1]", "3",
                                    "[Outremonde › Sables creux 1]", "2", "[Outremonde › Forge noyée 1]", "1",
                                    "[Outremonde › Lacs du dessous 1]", "0"}));
    // A native of L'Outremonde, its guardian too: its region's folder.
    d.outremonde = "racines";
    CHECK(folders::enemyFolder(d) == "Outremonde › Racines suspendues");
    d.isBoss = false;
    CHECK(folders::enemyFolder(d) == "Outremonde › Racines suspendues");
    CHECK(explorer::validFolderPath(folders::enemyFolder(d)) && explorer::parentOf(folders::enemyFolder(d)).empty());  // one folder of the enemy editor's explorer
    d.outremonde = "conduits";
    CHECK(folders::enemyFolder(d) == "Outremonde › Conduits");
    d.isBoss = true;
    CHECK(folders::enemyFolder(d) == "Outremonde › Conduits");
    CHECK(explorer::validFolderPath(folders::enemyFolder(d)) && explorer::parentOf(folders::enemyFolder(d)).empty());
    d.outremonde = "sables";
    CHECK(folders::enemyFolder(d) == "Outremonde › Sables creux");
    d.isBoss = false;
    CHECK(folders::enemyFolder(d) == "Outremonde › Sables creux");
    CHECK(explorer::validFolderPath(folders::enemyFolder(d)) && explorer::parentOf(folders::enemyFolder(d)).empty());
    d.outremonde = "forge";
    CHECK(folders::enemyFolder(d) == "Outremonde › Forge noyée");
    d.isBoss = true;
    CHECK(folders::enemyFolder(d) == "Outremonde › Forge noyée");
    CHECK(explorer::validFolderPath(folders::enemyFolder(d)) && explorer::parentOf(folders::enemyFolder(d)).empty());
    d.outremonde = "lacs";
    CHECK(folders::enemyFolder(d) == "Outremonde › Lacs du dessous");
    d.isBoss = false;
    CHECK(folders::enemyFolder(d) == "Outremonde › Lacs du dessous");
    CHECK(explorer::validFolderPath(folders::enemyFolder(d)) && explorer::parentOf(folders::enemyFolder(d)).empty());
    d.outremonde = "archipel";  // 30 décembre: l'Archipel des lunes, its bestiary before its rooms
    CHECK(folders::enemyFolder(d) == "Outremonde › Archipel des lunes");
    CHECK(explorer::validFolderPath(folders::enemyFolder(d)) && explorer::parentOf(folders::enemyFolder(d)).empty());
    d.outremonde = "cite";
    CHECK(folders::enemyFolder(d) == "Outremonde › Cité des engrenages");
    d.isBoss = true;
    CHECK(folders::enemyFolder(d) == "Outremonde › Cité des engrenages");
    CHECK(explorer::validFolderPath(folders::enemyFolder(d)) && explorer::parentOf(folders::enemyFolder(d)).empty());
    d.isBoss = false;
    d.outremonde = "coeur";
    CHECK(folders::enemyFolder(d) == "Outremonde › Cœur de l'Outremonde");
    d.isBoss = true;
    CHECK(folders::enemyFolder(d) == "Outremonde › Cœur de l'Outremonde");
    CHECK(explorer::validFolderPath(folders::enemyFolder(d)) && explorer::parentOf(folders::enemyFolder(d)).empty());
    d.isBoss = false;
    d.outremonde = "ciel";  // Le Ciel des épaves, its creatures before its rooms
    CHECK(folders::enemyFolder(d) == "Outremonde › Ciel des épaves");
    d.isBoss = true;
    CHECK(folders::enemyFolder(d) == "Outremonde › Ciel des épaves");
    CHECK(explorer::validFolderPath(folders::enemyFolder(d)) && explorer::parentOf(folders::enemyFolder(d)).empty());
    d.outremonde = "region_sans_nom";
    CHECK(folders::enemyFolder(d) == "Outremonde");
    // The decor: each atlas of the game its world, in their order; another atlas its own name.
    std::vector<std::string> worlds;
    for (const std::string& a : DecorAtlas::builtinAtlases()) worlds.push_back(DecorAtlas::worldOf(a));
    CHECK(worlds == (std::vector<std::string>{"Sylvanox", "Pyralis", "Glacior", "Les Confins", "L'Horloger", "Asterion"}));
    CHECK(DecorAtlas::worldOf("mods/sprites/decor/nebula_decor.json") == "nebula");
    CHECK(DecorAtlas::worldOf("") == "");
}

TEST_CASE("folder list: the header row is measured in French and in English, opened and closed by Entrée and a click, kept in the user folder") {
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
        app.onSceneRender = [&g](bool covered) { g.ui.sceneInput = !covered; };
        app.pushScene(std::make_unique<Probe>(g, [](UIContext&) {}));
        app.runFrames(1);
        UIContext& ui = g.ui;
        // Its name never over its count, both inside the row; shortened with « … » when the room is short.
        for (const Language lang : {Language::French, Language::English}) {
            i18n::setLanguage(lang);
            for (const char* folder : {"Boss", "Utilisateur de pouvoirs", "Pas encore téléchargées", "Lumières & effets"})
                for (const int count : {0, 7, 12345})
                    for (const float w : {ui.s(90), ui.s(180), ui.s(420)}) {
                        const Rect row{ui.s(40), ui.s(50), w, ui.s(36)};
                        const folders::HeaderLayout L = folders::headerLayout(ui, row, folder, count, 16);
                        CHECK(L.count.right() <= row.right() + 0.5f && L.count.x >= row.x);
                        CHECK(L.name.x > L.chevron.x + L.chevronSize && L.name.right() <= L.count.x + 0.5f);
                        CHECK(ui.text().measure(L.nameShown, FontFace::Bold, ui.s(L.nameSize)).x <= L.name.w + 0.5f);
                        CHECK(ui.text().measure(L.countText, FontFace::Bold, ui.s(L.countSize)).x <= L.count.w + 0.5f);
                        CHECK(L.countText == std::to_string(count));
                        if (w >= ui.s(420)) CHECK(L.nameShown == folder);  // room enough: whole
                    }
        }
        i18n::setLanguage(Language::French);
        // A header among rows in a scrolled list: Entrée on it closes then opens it; a click too. The shared state
        // follows, written in the user folder (<user>/editor/folders.json).
        const std::string list = "test.folders";
        int toggles = 0;
        const Rect hr{100, 120, 400, 36};
        app.popScene();
        app.pushScene(std::make_unique<Probe>(g, [&](UIContext& u) {
            u.beginScroll("scroll", {100, 100, 420, 300}, 600);
            const bool open = folders::isOpen(list, "Robot");
            if (folders::header(u, "foldRobot", hr, "Robot", 3, open)) {
                folders::setOpen(list, "Robot", !open);
                ++toggles;
            }
            u.button("other", {100, 170, 400, 44}, "Autre");
            u.endScroll();
        }));
        app.runFrames(2);
        CHECK(folders::isOpen(list, "Robot"));
        ui.setFocus("foldRobot");
        app.runFrames(1);
        key(SDL_SCANCODE_RETURN, SDLK_RETURN);
        app.runFrames(2);
        CHECK(toggles == 1);
        CHECK(!folders::isOpen(list, "Robot"));
        FileUtil::flushWrites();
        CHECK(!folders::State::load(folders::stateFile()).isOpen(list, "Robot"));
        click(hr.center().x, hr.center().y);
        app.runFrames(2);
        CHECK(toggles == 2);
        CHECK(folders::isOpen(list, "Robot"));
        FileUtil::flushWrites();
        CHECK(folders::State::load(folders::stateFile()).isOpen(list, "Robot"));
        // Not interactive (a search shows every folder open): no stop, nothing toggled.
        app.popScene();
        int passive = 0;
        app.pushScene(std::make_unique<Probe>(g, [&](UIContext& u) {
            folders::HeaderOptions o;
            o.interactive = false;
            if (folders::header(u, "foldQuiet", hr, "Robot", 3, true, o)) ++passive;
            u.button("other", {100, 170, 400, 44}, "Autre");
        }));
        app.runFrames(1);
        ui.setFocus("foldQuiet");
        key(SDL_SCANCODE_RETURN, SDLK_RETURN);
        click(hr.center().x, hr.center().y);
        app.runFrames(2);
        CHECK(passive == 0 && !ui.focused("foldQuiet"));
        app.popScene();
        app.runFrames(1);
        g.online.shutdown();
    }
    app.onSceneRender = nullptr;
    app.shutdown();
}
