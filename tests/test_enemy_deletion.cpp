// An entity made online deleted by an administrator (ADMINISTRATION › Ennemis, « Supprimer… », docs/ENEMY_FORMAT.md
// § 1; the server's side: server/test/enemyDeletion.test.ts). In the game: gone from every list and palette
// (ContentDatabase::enemies()) but still played by the level versions that hold it (enemy(), replays); the manifest's
// `deleted` kept for good with its files; a player's own level opened in the editor loses its objects once, its file
// saved without them, with the notice « N objets retirés : entité supprimée »; the windows' layouts (nothing overlaps).

#include <SDL3/SDL.h>

#include <memory>

#include "editors/level_editor/LevelEditorScene.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/core/Scene.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/DeletedEnemies.h"
#include "game/online/EnemyRevisions.h"
#include "tests/TestFramework.h"
#include "ui/screens/AdminEnemies.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

EnemyDefinition madeOnline(const std::string& id) {
    Json j = {{"format", "cosmic.enemy"}, {"id", id}, {"name", "Entité condamnée"}, {"animation", "animations/glowmite.json"}, {"hp", 3}};
    return EnemyDefinition::fromJson(j);
}

bool listed(const ContentDatabase& c, const std::string& id) {
    for (const EnemyDefinition* d : c.enemies())
        if (d->id == id) return true;
    return false;
}

LevelObject enemyObject(const std::string& objectId, const std::string& enemy, float x) {
    LevelObject o;
    o.id = objectId;
    o.type = "enemy";
    o.rect = {x, 400, 24, 24};
    o.props = {{"enemy", enemy}};
    return o;
}

bool inside(const Rect& outer, const Rect& in) { return in.w <= 0.0f || outer.expanded(0.5f).containsRect(in); }
bool apart(const Rect& a, const Rect& b) {
    if (a.w <= 0.0f || b.w <= 0.0f || a.h <= 0.0f || b.h <= 0.0f) return true;
    return !a.expanded(-0.25f).intersects(b.expanded(-0.25f));
}

struct Blank : Scene {
    void render(float) override {}
};

}  // namespace

TEST_CASE("Enemy deletion: a deleted entity leaves the lists and palettes, its definition kept for the old versions") {
    ContentDatabase content;
    content.reload();
    CHECK(content.setEnemyRevision(1, madeOnline("doomed_mob"), true));
    CHECK(content.setCreatedEnemy("doomed_mob", 1));
    CHECK(listed(content, "doomed_mob"));
    content.setDeletedEnemies({"doomed_mob", "glowmite"});  // a native is never deleted
    CHECK(content.isDeletedEnemy("doomed_mob") && !content.isDeletedEnemy("glowmite"));
    CHECK(!listed(content, "doomed_mob") && listed(content, "glowmite"));
    CHECK(content.enemy("doomed_mob") != nullptr);  // still played (a level version holding it, a replay)
    content.reload();
    CHECK(content.isDeletedEnemy("doomed_mob") && !listed(content, "doomed_mob"));

    // A player's level: its objects removed, the others kept; the level without one entity (a version online).
    LevelData level = LevelData::makeEmpty("lvl_suppr", "Niveau de test", "sylvanox");
    level.objects.push_back(enemyObject("a1", "doomed_mob", 300));
    level.objects.push_back(enemyObject("a2", "glowmite", 500));
    level.objects.push_back(enemyObject("a3", "doomed_mob", 700));
    CHECK(objectsPlacing(level, "doomed_mob") == 2);
    const LevelData without = withoutEntity(level, "doomed_mob");
    CHECK(objectsPlacing(without, "doomed_mob") == 0 && without.objects.size() == level.objects.size() - 2);
    const size_t before = level.objects.size();
    const auto removed = removeDeletedEnemies(level, content);
    CHECK(removed.size() == 2);
    CHECK(removed[0].objectId == "a1" && removed[0].enemyName == "Entité condamnée" && removed[1].objectId == "a3");
    CHECK(level.objects.size() == before - 2 && objectsPlacing(level, "glowmite") == 1);
    CHECK(removeDeletedEnemies(level, content).empty());  // once
}

TEST_CASE("Enemy deletion: the manifest's deleted entities are kept with their files, never forgotten") {
    const fs::path dir = Paths::userDir() / "deletion_store";
    std::error_code ec;
    fs::remove_all(dir, ec);
    ContentDatabase content;
    content.reload();
    EnemyRevisionStore store(dir);
    const Json first = {{"format", "cosmic.enemy_revisions"},
                        {"enemies", Json::array({{{"enemy_id", "doomed_mob"}, {"created", true}, {"name", "Entité condamnée"}, {"current", 1}, {"revisions", Json::array()}}})},
                        {"assets", Json::array()}};
    store.applyManifest(first, "https://serveur.test", content, "9.0.0");
    CHECK(store.createdEnemies("https://serveur.test").count("doomed_mob") == 1);
    CHECK(store.deletedEnemies().empty() && !content.isDeletedEnemy("doomed_mob"));
    // Deleted: the manifest no longer lists it, but says so; its name and revision stay known here.
    const Json second = {{"format", "cosmic.enemy_revisions"}, {"enemies", Json::array()}, {"deleted", Json::array({"doomed_mob", "glowmite"})}};
    store.applyManifest(second, "https://serveur.test", content, "9.0.0");
    CHECK(store.deletedEnemies() == std::set<std::string>{"doomed_mob"});
    CHECK(content.isDeletedEnemy("doomed_mob") && !content.isDeletedEnemy("glowmite"));
    CHECK(store.createdEnemies("https://serveur.test").count("doomed_mob") == 1);
    // Once deleted, always: a manifest without the list keeps it.
    store.applyManifest({{"format", "cosmic.enemy_revisions"}, {"enemies", Json::array()}}, "https://serveur.test", content, "9.0.0");
    CHECK(store.deletedEnemies().count("doomed_mob") == 1);
    // This game's own deletion, kept in its index.
    store.noteDeleted(content, "other_mob");
    EnemyRevisionStore again(dir);
    again.load();
    CHECK(again.deletedEnemies() == (std::set<std::string>{"doomed_mob", "other_mob"}));
}

TEST_CASE("Enemy deletion: a player's level opened in the editor loses its objects once, with the notice; the windows hold") {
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
        CHECK(g.content.setEnemyRevision(1, madeOnline("doomed_mob"), true));
        CHECK(g.content.setCreatedEnemy("doomed_mob", 1));
        LevelData level = LevelData::makeEmpty("lvl_suppr_editeur", "Niveau du joueur", "sylvanox");
        level.objects.push_back(enemyObject("a1", "doomed_mob", 300));
        level.objects.push_back(enemyObject("a2", "glowmite", 500));
        CHECK(g.content.saveUserLevel(level));
        g.content.reload();
        g.content.setDeletedEnemies({"doomed_mob"});
        auto editor = std::make_unique<LevelEditorScene>(g, "lvl_suppr_editeur");
        LevelEditorScene* scene = editor.get();
        app.pushScene(std::move(editor));
        app.runFrames(3);
        CHECK(scene->removedObjects().size() == 1 && scene->removedObjects()[0].objectId == "a1");
        CHECK(scene->deletedNoticeOpen());
        CHECK(g.ui.navigable("modal/deletedok"));
        // Saved without it: opened again, nothing to remove, no notice.
        auto saved = g.content.loadLevel("lvl_suppr_editeur");
        CHECK(saved && objectsPlacing(*saved, "doomed_mob") == 0 && objectsPlacing(*saved, "glowmite") == 1);
        app.popScene();
        app.runFrames(1);
        auto again = std::make_unique<LevelEditorScene>(g, "lvl_suppr_editeur");
        LevelEditorScene* second = again.get();
        app.pushScene(std::move(again));
        app.runFrames(2);
        CHECK(second->removedObjects().empty() && !second->deletedNoticeOpen());
        app.popScene();
        app.runFrames(1);

        // The layouts at 1280 × 720 and 1920 × 1080, in French and in English.
        for (const Language lang : {Language::French, Language::English}) {
            i18n::setLanguage(lang);
            for (const Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}}) {
                app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                app.renderer().refreshOutputSize();
                app.runFrames(1);
                UIContext& ui = g.ui;
                ui.begin(app, 1.0f / 60.0f);
                const Rect screen{0, 0, ui.screenW(), ui.screenH()};
                {
                    const auto L = AdminEnemies::deleteLayout(ui, "Supprimer « Gardien des Cristaux Chantants de la Forêt Profonde » ?",
                                                              "La supprimer la retire des listes et des palettes, et les nouveaux jeux ne la téléchargent plus.", 14,
                                                              "Tapez son identifiant « gardien_des_cristaux_chantants » pour confirmer :",
                                                              "Utilisée par d'autres entités : Invocateur. Modifiez-les d'abord : elle ne peut pas être supprimée.");
                    CHECK(inside(screen, L.d.panel));
                    std::vector<Rect> parts = {L.d.title, L.intro, L.list, L.confirmLabel, L.confirmField, L.message};
                    for (const Rect& b : L.d.buttons) parts.push_back(b);
                    for (size_t i = 0; i < parts.size(); ++i) {
                        CHECK(inside(L.d.panel, parts[i]));
                        for (size_t k = i + 1; k < parts.size(); ++k) CHECK(apart(parts[i], parts[k]));
                    }
                    CHECK(ui.text().measure("Tapez son identifiant « gardien_des_cristaux_chantants » pour confirmer :", FontFace::Body, ui.s(L.confirmSize)).x <=
                          L.confirmLabel.w);
                    CHECK(L.list.h >= ui.s(52) && L.confirmField.w >= ui.s(200));
                    for (size_t i = 0; i < 2; ++i)
                        CHECK(ui.text().measure(i == 0 ? "Supprimer définitivement" : "Annuler", FontFace::Bold, ui.s(12)).x <= L.d.buttons[i].w);
                }
                {
                    const std::string why = "Entité native : livrée avec le jeu, la campagne (générée par tools/levelgen) l'utilise. Elle ne se supprime pas.";
                    for (const Rect anchor : {Rect{40, 60, 140, 46}, Rect{ui.screenW() - 150, ui.screenH() - 50, 140, 46}}) {
                        const auto T = AdminEnemies::tooltipLayout(ui, anchor, why);
                        CHECK(inside(screen, T.box) && inside(T.box, T.text) && apart(T.box, anchor));
                        CHECK(ui.text().measureWrapped(why, FontFace::Body, ui.s(T.size), T.text.w).y <= T.text.h + 0.5f);
                    }
                }
                {
                    const Rect c{ui.screenW() * 0.5f - ui.s(380), ui.screenH() * 0.5f - ui.s(236), ui.s(760), ui.s(472)};
                    std::vector<std::string> lines;
                    for (int i = 0; i < 30; ++i) lines.push_back("« Gardien des Cristaux Chantants » (gardien_cristaux) · objet obj_" + std::to_string(i) + " · x 12345, y 678");
                    const auto L = LevelEditorScene::deletedNoticeLayout(ui, c, "30 objets retirés : entité supprimée",
                                                                         "Un administrateur a supprimé l'entité que ces objets plaçaient : elle n'existe plus pour les nouveaux niveaux.",
                                                                         lines);
                    for (const Rect& r : {L.title, L.text, L.list, L.ok}) CHECK(inside(c, r));
                    CHECK(apart(L.title, L.text) && apart(L.text, L.list) && apart(L.list, L.ok));
                    CHECK(L.lines.size() >= 2 && L.lines.size() <= lines.size());
                    CHECK(L.lines.back().find("autres") != std::string::npos);
                    for (const auto& l : L.lines) CHECK(ui.text().measure(l, FontFace::Body, ui.s(L.lineSize)).x <= c.w + 0.5f);
                    CHECK(ui.text().measure("Compris", FontFace::Bold, ui.s(L.okSize)).x <= L.ok.w - ui.s(20));
                }
                ui.end();
            }
        }
        i18n::setLanguage(Language::French);
        app.setWindowSize(1280, 720);
        app.renderer().refreshOutputSize();
    }
    app.shutdown();
}
