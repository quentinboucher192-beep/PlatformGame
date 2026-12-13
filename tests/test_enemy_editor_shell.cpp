// The enemy editor in the editors' shell (docs/EDITORS.md « Éditeur d'ennemis »): the entities open in tabs, each
// keeping its whole state (its changes, its history, its animation's timings — only the tab shown has its own in the
// shared animation cache), closing a tab with changes asks first, the explorer's sections, and the window's layout
// (panels inside the window and apart, every text of the editor's own in its place; 1280 x 720 and 1920 x 1080, FR / EN,
// the player's entity, a native, the administration, no entity open).

#include <SDL3/SDL.h>

#include <cstdio>
#include <memory>
#include <string>

#include "editors/enemy_editor/EnemyEditAccess.h"
#include "editors/enemy_editor/EnemyEditorScene.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "tests/TestFramework.h"
#include "ui/screens/Navigation.h"

using namespace cosmic;

namespace {

bool overlaps(const Rect& a, const Rect& b) {
    const float e = 0.5f;
    return a.w > 0 && a.h > 0 && b.w > 0 && b.h > 0 && a.x < b.right() - e && b.x < a.right() - e && a.y < b.bottom() - e &&
           b.y < a.bottom() - e;
}

bool inside(const Rect& in, const Rect& out) {
    const float e = 0.5f;
    return in.x >= out.x - e && in.y >= out.y - e && in.right() <= out.right() + e && in.bottom() <= out.bottom() + e;
}

/// The frames per second of a clip of the animation as the shared cache has it.
float cacheFps(Application& app, const std::string& animation, const std::string& clip) {
    AnimationSetPtr a = app.resources().animation(animation);
    const AnimationClip* c = a ? a->clip(clip) : nullptr;
    return c && !c->durations.empty() ? 1.0f / c->durations[0] : 0.0f;
}

bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }

/// The definition text with "hp" set to `value`.
std::string withHp(const std::string& text, const std::string& value) {
    const size_t at = text.find("\"hp\": ");
    if (at == std::string::npos) return text;
    const size_t from = at + 6, end = text.find_first_of(",\n}", from);
    std::string out = text;
    out.replace(from, end - from, value);
    return out;
}

struct EditorHarness {
    Application app;
    std::unique_ptr<GameServices> g;
    bool ok = false;
    EditorHarness() {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = 1280;
        cfg.height = 720;
        cfg.vsync = false;
        ok = app.init(cfg);
        app.headlessDt = 1.0f / 30.0f;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        i18n::setLanguage(Language::French);  // whatever the settings an earlier test left say
        app.onSceneRender = [this](bool covered) { g->ui.sceneInput = !covered; };
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->progression.asterionFilmSeen = true;
        app.pushScene(makeMainMenu(*g));  // under the editor, as when it is opened from the menus
        app.runFrames(2);
    }
    ~EditorHarness() {
        i18n::setLanguage(Language::French);
        app.setWindowSize(1280, 720);
        app.renderer().refreshOutputSize();
        app.onSceneRender = nullptr;
        g.reset();
        app.shutdown();
    }
};

}  // namespace

TEST_CASE("enemy editor shell: each tab keeps its entity's state; only the tab shown has its timings in the animation cache") {
    EditorHarness h;
    CHECK(h.ok);
    GameServices& g = *h.g;
    const EnemyDefinition* glowmite = g.content.enemy("glowmite");
    CHECK(glowmite != nullptr);
    if (!glowmite) return;
    const std::string animation = glowmite->animation;
    // The player's copy of the glowmite: the same sheet, the same animation file.
    EnemyDefinition copy = duplicateForEditing(g.content, *glowmite);
    CHECK(g.content.saveUserEnemy(copy));
    h.app.pushScene(makeEnemyEditor(g, copy.id, 0));
    h.app.runFrames(3);
    auto* scene = dynamic_cast<EnemyEditorScene*>(h.app.topScene());
    CHECK(scene != nullptr);
    if (!scene) return;
    CHECK(scene->docCount() == 1 && scene->docId(0) == copy.id && !scene->docDirty(0));
    const float original = scene->previewFps();
    CHECK(original > 0.0f && near(cacheFps(h.app, animation, "idle"), original));

    // Its idle clip at 20 images / s: in the cache (the arena plays it), the tab marked.
    scene->setPreviewFps(20.0f);
    CHECK(near(scene->previewFps(), 20.0f) && near(cacheFps(h.app, animation, "idle"), 20.0f));
    CHECK(scene->docDirty(0) && scene->anyDirty());

    // The native glowmite in a new tab: its own timings, the cache back to the file's.
    CHECK(scene->openEntity("glowmite", true));
    h.app.runFrames(2);
    CHECK(scene->docCount() == 2 && scene->activeDoc() == 1 && scene->docId(1) == "glowmite");
    CHECK(near(scene->previewFps(), original) && near(cacheFps(h.app, animation, "idle"), original));
    CHECK(scene->docDirty(0) && !scene->docDirty(1));

    // Back to the copy: its 20 images / s again, in the cache too; then the native again: the file's.
    scene->switchDoc(0);
    h.app.runFrames(1);
    CHECK(scene->activeDoc() == 0 && near(scene->previewFps(), 20.0f) && near(cacheFps(h.app, animation, "idle"), 20.0f));
    scene->switchDoc(1);
    CHECK(near(scene->previewFps(), original) && near(cacheFps(h.app, animation, "idle"), original));

    // Its tab closed: asked first (it has changes); « Ne pas enregistrer » closes it, nothing kept anywhere.
    scene->closeDoc(0);
    CHECK(scene->editorShell().confirm.isOpen() && scene->docCount() == 2);
    scene->editorShell().confirm.close();
    scene->discardAndClose(copy.id);
    CHECK(scene->docCount() == 1 && scene->docId(0) == "glowmite" && scene->activeDoc() == 0);
    CHECK(near(cacheFps(h.app, animation, "idle"), original));
    // A tab without changes closes at once.
    scene->openEntity(copy.id, true);
    CHECK(scene->docCount() == 2);
    scene->closeDoc(1);
    CHECK(!scene->editorShell().confirm.isOpen() && scene->docCount() == 1);

    // Opened from the explorer while the tab shown has no change: it takes that tab's place.
    CHECK(scene->openEntity(copy.id, false));
    CHECK(scene->docCount() == 1 && scene->docId(0) == copy.id);

    // A change and its history kept while another entity is shown (opened beside it: the tab shown has changes).
    scene->devEdit(0, withHp(scene->devText(0), "42"));
    std::string err;
    CHECK(scene->devApply(&err));
    CHECK(static_cast<int>(scene->working().hp) == 42 && scene->docDirty(0));
    CHECK(scene->openEntity("voidworm", false));
    CHECK(scene->docCount() == 2 && scene->docId(1) == "voidworm" && static_cast<int>(scene->working().hp) != 42);
    h.app.runFrames(1);
    scene->switchDoc(0);
    CHECK(static_cast<int>(scene->working().hp) == 42 && scene->docDirty(0));
    // « Enregistrer » from the question: written, closed.
    scene->saveAndClose(copy.id);
    CHECK(scene->docCount() == 1 && scene->docId(0) == "voidworm");
    const EnemyDefinition* saved = g.content.enemy(copy.id);
    CHECK(saved && static_cast<int>(saved->hp) == 42);

    // The explorer: the player's entity among « Mes entités » (its own words), the natives read-only, the open ones marked,
    // the recent ones listed.
    h.app.runFrames(1);
    bool mine = false, native = false, recent = false;
    for (const explorer::Item& it : scene->explorerItems()) {
        if (it.id == "mine:" + copy.id) mine = it.verbatim && !it.readOnly && !it.marked && it.detail.find("PV") != std::string::npos;
        if (it.id == "native:voidworm") native = it.readOnly && it.marked && !it.folder.empty();
        if (it.id == "recent:" + copy.id) recent = true;
    }
    if (!(mine && native && recent)) std::printf("  explorateur : mes entités %d, natives %d, récents %d\n", mine, native, recent);
    CHECK(mine && native && recent);

    // Eight tabs at most: the ninth entity is refused, with a message.
    std::vector<std::string> ids;
    for (const EnemyDefinition* d : g.content.enemies()) ids.push_back(d->id);
    int opened = scene->docCount();
    for (const std::string& id : ids) {
        if (opened >= 8) break;
        if (scene->openEntity(id, true)) opened = scene->docCount();
    }
    CHECK(scene->docCount() == 8);
    for (const std::string& id : ids)
        if (!scene->explorerItems().empty() && scene->docCount() == 8) {
            bool isOpen = false;
            for (int k = 0; k < scene->docCount(); ++k) isOpen = isOpen || scene->docId(k) == id;
            if (isOpen) continue;
            CHECK(!scene->openEntity(id, true));
            CHECK(scene->docCount() == 8);
            break;
        }
    h.app.runFrames(2);  // eight tabs drawn

    // Every tab closed: the editor shows that nothing is open (and keeps working).
    while (scene->docCount() > 0) scene->closeDoc(scene->docCount() - 1);
    h.app.runFrames(2);
    CHECK(scene->docCount() == 0 && !scene->anyDirty());
    h.app.popScene();
    h.app.runFrames(1);
    g.content.deleteUserEnemy(copy.id);
}

TEST_CASE("enemy editor shell: panels inside the window and apart, every text in its place (1280 x 720, 1920 x 1080, FR / EN)") {
    EditorHarness h;
    CHECK(h.ok);
    GameServices& g = *h.g;
    EnemyDefinition copy = duplicateForEditing(g.content, *g.content.enemy("pyrrhax"));
    CHECK(g.content.saveUserEnemy(copy));
    struct Case {
        std::string id;
        bool admin;
        bool empty;
    };
    const std::vector<Case> cases = {{copy.id, false, false}, {"pyrrhax", false, false}, {"voidworm", true, false}, {copy.id, false, true}};
    int texts = 0;
    for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}})
        for (Language lang : {Language::French, Language::English})
            for (const Case& c : cases) {
                h.app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                h.app.renderer().refreshOutputSize();
                i18n::setLanguage(lang);
                h.app.pushScene(c.admin ? makeEnemyEditorAdmin(g, c.id, 0) : makeEnemyEditor(g, c.id, 0));
                h.app.runFrames(3);
                auto* scene = dynamic_cast<EnemyEditorScene*>(h.app.topScene());
                CHECK(scene != nullptr);
                if (!scene) continue;
                if (c.empty) {
                    while (scene->docCount() > 0) scene->closeDoc(0);
                    h.app.runFrames(2);
                }
                const EnemyEditorScene::ShellLayout& L = scene->shellLayout();
                const Rect screen{0, 0, size.x, size.y};
                const char* what = c.admin ? "administration" : c.empty ? "aucune entité" : c.id.c_str();
                auto say = [&](const char* m) { std::printf("  %s %gx%g %s : %s\n", what, size.x, size.y, i18n::code(lang), m); };
                // The window's panels: inside it, apart.
                const std::vector<Rect> panels = {L.bar, L.tabs, L.left, L.center, L.props, L.status};
                for (const Rect& p : panels) {
                    if (!inside(p, screen)) say("un panneau sort de la fenêtre");
                    CHECK(inside(p, screen));
                }
                for (size_t i = 0; i < panels.size(); ++i)
                    for (size_t j = i + 1; j < panels.size(); ++j) {
                        if (overlaps(panels[i], panels[j])) say("deux panneaux se chevauchent");
                        CHECK(!overlaps(panels[i], panels[j]));
                    }
                CHECK(c.admin ? L.tabs.h == 0.0f : L.tabs.h > 0.0f);
                // The left column: the explorer above the card.
                if (!c.admin) {
                    CHECK(L.explorer.w > 0 && inside(L.explorer, L.left));
                    if (L.info.w > 0) {
                        CHECK(inside(L.info, L.left) && !overlaps(L.explorer, L.info));
                        for (const Rect& r : L.infoLines) CHECK(inside(r, L.info));
                        for (size_t i = 0; i < L.infoLines.size(); ++i)
                            for (size_t j = i + 1; j < L.infoLines.size(); ++j) CHECK(!overlaps(L.infoLines[i], L.infoLines[j]));
                    }
                }
                // The middle: the banner, the preview, the arena's bar, the arena, one under the other.
                if (!c.empty) {
                    const std::vector<Rect> mid = {L.banner, L.preview, L.arenaBar, L.arena};
                    for (const Rect& r : mid)
                        if (r.w > 0) CHECK(inside(r, L.center));
                    for (size_t i = 0; i < mid.size(); ++i)
                        for (size_t j = i + 1; j < mid.size(); ++j) {
                            if (overlaps(mid[i], mid[j])) say("le milieu se chevauche");
                            CHECK(!overlaps(mid[i], mid[j]));
                        }
                    CHECK(L.preview.w > 0 && L.arena.w > 0 && L.arenaButtons.size() >= 3);
                    CHECK(inside(L.previewStage, L.preview) && inside(L.previewControls, L.preview) && !overlaps(L.previewStage, L.previewControls));
                    for (size_t i = 0; i < L.arenaButtons.size(); ++i) {
                        CHECK(inside(L.arenaButtons[i], L.arenaBar));
                        for (size_t j = i + 1; j < L.arenaButtons.size(); ++j) CHECK(!overlaps(L.arenaButtons[i], L.arenaButtons[j]));
                    }
                    CHECK(c.id != "pyrrhax" || L.banner.w > 0);  // a native: its read-only banner
                }
                // The explorer's second lines, in the player's language (drawn as they are).
                if (!c.admin)
                    for (const explorer::Item& it : scene->explorerItems())
                        if (it.id == "native:pyrrhax") {
                            const bool en = lang == Language::English;
                            CHECK(it.detail.find(en ? "HP" : "PV") != std::string::npos);
                            CHECK(it.detail.find(en ? "PV" : "HP") == std::string::npos);
                        }
                // The top bar: the menus, then its buttons, apart, inside it.
                for (size_t i = 0; i < L.barButtons.size(); ++i) {
                    CHECK(inside(L.barButtons[i], L.bar));
                    if (overlaps(L.barButtons[i], L.menus)) say("un bouton recouvre les menus");
                    CHECK(!overlaps(L.barButtons[i], L.menus));
                    for (size_t j = i + 1; j < L.barButtons.size(); ++j) CHECK(!overlaps(L.barButtons[i], L.barButtons[j]));
                }
                // The editor's own texts: each in its room.
                for (const auto& t : L.texts) {
                    i18n::Verbatim words(t.verbatim);
                    const Vec2 m = g.ui.text().measureWrapped(t.text, t.face, t.px, t.r.w + 0.5f);
                    if (m.x > t.r.w + 0.5f || m.y > t.r.h + 0.5f)
                        std::printf("  %s %gx%g : « %s » %.1f x %.1f dans %.1f x %.1f\n", what, size.x, size.y, t.text.c_str(), m.x, m.y, t.r.w, t.r.h);
                    CHECK(m.x <= t.r.w + 0.5f);
                    CHECK(m.y <= t.r.h + 0.5f);
                    CHECK(inside(t.r, screen));
                    ++texts;
                }
                h.app.popScene();
                h.app.runFrames(1);
            }
    std::printf("  %d textes vérifiés\n", texts);
    CHECK(texts > 100);
    g.content.deleteUserEnemy(copy.id);
}

TEST_CASE("enemy editor shell: « Renommer » writes the name at once, « Supprimer… » asks, then removes the file and its tab") {
    EditorHarness h;
    CHECK(h.ok);
    GameServices& g = *h.g;
    EnemyDefinition copy = duplicateForEditing(g.content, *g.content.enemy("glowmite"));
    CHECK(g.content.saveUserEnemy(copy));
    const std::string file = g.content.enemy(copy.id)->sourcePath;
    h.app.pushScene(makeEnemyEditor(g, copy.id, 0));
    h.app.runFrames(3);
    auto* scene = dynamic_cast<EnemyEditorScene*>(h.app.topScene());
    CHECK(scene != nullptr);
    if (!scene) return;
    // A native is never renamed nor deleted.
    CHECK(!scene->renameEntity("glowmite", "Autre nom"));
    scene->askDelete("glowmite");
    CHECK(!scene->editorShell().confirm.isOpen() && g.content.enemy("glowmite"));
    // The tab open with a change of its own: renamed, the change kept (not saved), the file holds the new name only.
    scene->devEdit(0, withHp(scene->devText(0), "37"));
    CHECK(scene->devApply());
    CHECK(!scene->renameEntity(copy.id, "   "));
    CHECK(scene->renameEntity(copy.id, "  Luciole de test  "));
    CHECK(scene->working().name == "Luciole de test" && static_cast<int>(scene->working().hp) == 37 && scene->docDirty(0));
    const EnemyDefinition* saved = g.content.enemy(copy.id);
    CHECK(saved && saved->name == "Luciole de test" && static_cast<int>(saved->hp) != 37);
    h.app.runFrames(1);
    bool listed = false;
    for (const explorer::Item& it : scene->explorerItems()) listed = listed || (it.id == "mine:" + copy.id && it.name == "Luciole de test");
    CHECK(listed);
    // « Supprimer… »: asked first (its changes are lost), then the file removed, its tab closed, the explorer told.
    scene->openEntity("voidworm", true);
    CHECK(scene->docCount() == 2);
    scene->askDelete(copy.id);
    CHECK(scene->editorShell().confirm.isOpen() && g.content.enemy(copy.id));
    scene->editorShell().confirm.close();
    scene->deleteEntityNow(copy.id);
    CHECK(!g.content.enemy(copy.id));
    std::error_code ec;
    CHECK(!fs::exists(Paths::fromUtf8(file), ec));
    CHECK(scene->docCount() == 1 && scene->docId(0) == "voidworm");
    h.app.runFrames(1);
    for (const explorer::Item& it : scene->explorerItems()) CHECK(it.ref != copy.id);
    h.app.popScene();
    h.app.runFrames(1);
}
