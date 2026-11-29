// The enemy editor's « <dev> » tab (editors/enemy_editor/EnemyEditorDev.cpp, docs/EDITORS.md): enemy.json and
// animation.json edited as text, checked live with the format's real rules, « Appliquer » giving them to the editor
// (the form's model), refused while the text has a new problem (invalid JSON, an unknown field), « Annuler les
// modifications »; the sheet replaced only by a PNG of exactly the size its animation says; a native read-only; the
// tab's layout at 1280 × 720 and 1920 × 1080 (nothing overlaps, every label holds in its button).

#include <SDL3/SDL.h>

#include <algorithm>
#include <memory>

#include "editors/enemy_editor/EnemyEditAccess.h"
#include "editors/enemy_editor/EnemyEditorScene.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/cosmetics/CreationImages.h"
#include "game/enemies/EnemyPackage.h"
#include "tests/TestFramework.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

std::string png(int w, int h) {
    std::vector<uint8_t> rgba(static_cast<size_t>(w) * h * 4, 200);
    const std::vector<uint8_t> b = encodePng(w, h, rgba);
    return std::string(b.begin(), b.end());
}

std::string replaced(std::string text, const std::string& from, const std::string& to) {
    const size_t at = text.find(from);
    if (at != std::string::npos) text.replace(at, from.size(), to);
    return text;
}

/// `"key": <value>` (its first occurrence) given another value: up to the comma or the end of its line.
std::string withValue(std::string text, const std::string& key, const std::string& value) {
    const std::string k = "\"" + key + "\": ";
    const size_t at = text.find(k);
    if (at == std::string::npos) return text;
    const size_t from = at + k.size(), end = text.find_first_of(",\n", from);
    text.replace(from, end - from, value);
    return text;
}

bool says(const std::vector<EnemyProblem>& ps, const std::string& part) {
    for (const EnemyProblem& p : ps)
        if (p.text.find(part) != std::string::npos) return true;
    return false;
}

bool inside(const Rect& outer, const Rect& in) { return in.w <= 0.0f || outer.expanded(0.5f).containsRect(in); }
bool apart(const Rect& a, const Rect& b) {
    if (a.w <= 0.0f || b.w <= 0.0f || a.h <= 0.0f || b.h <= 0.0f) return true;
    return !a.expanded(-0.25f).intersects(b.expanded(-0.25f));
}

}  // namespace

TEST_CASE("Enemy editor <dev>: JSON edited, checked, applied to the model; invalid text refused; the sheet replaced only when it fits") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    app.headlessDt = 1.0f / 30.0f;
    {
        GameServices g(app);
        g.loadAll();
        app.onSceneRender = [&g](bool covered) { g.ui.sceneInput = !covered; };
        g.progression.tutorial = "finished";
        g.settings.gameplay.attractTrailer = false;
        g.progression.asterionFilmSeen = true;
        app.pushScene(makeMainMenu(g));
        app.runFrames(2);
        // The player's own copy of an entity: every file may be changed.
        EnemyDefinition copy = duplicateForEditing(g.content, *g.content.enemy("glowmite"));
        CHECK(g.content.saveUserEnemy(copy));
        app.pushScene(makeEnemyEditor(g, copy.id, 7));
        app.runFrames(3);
        auto* scene = dynamic_cast<EnemyEditorScene*>(app.topScene());
        CHECK(scene != nullptr);
        if (scene) {
            CHECK(g.ui.navigable("props/dev/codedef") && g.ui.navigable("props/dev/apply") && g.ui.navigable("props/dev/revert"));
            const std::string def = scene->devText(0);
            CHECK(def.find("\"id\": \"" + copy.id + "\"") != std::string::npos);
            // JSON edited → « Appliquer » → the editor's model (the form shows it).
            CHECK(def.find("\"hp\": ") != std::string::npos);
            scene->devEdit(0, withValue(def, "hp", "42"));
            std::string err;
            CHECK(scene->devApply(&err));
            CHECK(static_cast<int>(scene->working().hp) == 42);
            CHECK(scene->devText(0).find("\"hp\": 42") != std::string::npos);
            // Invalid JSON: its problem with its line, « Appliquer » refused, the model unchanged.
            scene->devEdit(0, withValue(scene->devText(0), "hp", "7,"));
            const auto bad = scene->devProblems(0);
            CHECK(!bad.empty() && bad.front().line > 0 && says(bad, "JSON invalide"));
            CHECK(!scene->devApply(&err) && err.find("erreurs") != std::string::npos);
            CHECK(static_cast<int>(scene->working().hp) == 42);
            // An unknown field: refused too; « Annuler les modifications » goes back to the editor's text.
            scene->devRevert();
            scene->devEdit(0, withValue(scene->devText(0), "hp", "42,\n  \"colour\": \"#ff0000\""));
            CHECK(says(scene->devProblems(0), "champ inconnu"));
            CHECK(!scene->devApply());
            scene->devRevert();
            CHECK(scene->devText(0).find("colour") == std::string::npos && !says(scene->devProblems(0), "colour"));
            // The form edited: the text follows (it has no change of its own).
            app.runFrames(1);
            // The animation: the length of a clip's first frame changed and applied.
            const std::string anim = scene->devText(1);
            CHECK(anim.find("\"clips\"") != std::string::npos);
            const size_t durations = anim.find("\"durations\": [");
            CHECK(durations != std::string::npos);
            if (durations != std::string::npos) {
                const size_t first = anim.find_first_of("0123456789", durations + 14);
                const size_t end = anim.find_first_of(",\n]", first);
                std::string edited = anim;
                edited.replace(first, end - first, "0.375");
                scene->devEdit(1, edited);
                CHECK(!says(scene->devProblems(1), "durations"));
                CHECK(scene->devApply(&err));
                CHECK(scene->devText(1).find("0.375") != std::string::npos);
            }
            // The sheet: exactly the size its animation says, RGBA.
            EnemyCheck c;
            checkEnemyDefinition(EnemyRefs::ofGame(g.content, &app.resources()), scene->devText(0), c, scene->working().animation);
            checkEnemyAnimation(scene->devText(1), c);
            CHECK(c.frameW > 0 && c.columns > 0);
            const int w = c.frameW * c.columns, h = c.frameH * c.rows;
            CHECK(!scene->devReplaceSheet(png(w + 1, h), &err));
            CHECK(err.find("attendus") != std::string::npos);
            CHECK(!scene->devReplaceSheet("pas une image", &err));
            CHECK(scene->devReplaceSheet(png(w, h), &err));
            CHECK(scene->devProblems(2).empty());
        }
        app.popScene();
        app.runFrames(1);
        // A native: read-only (its definition published from the administration only, its sheet the game's).
        app.pushScene(makeEnemyEditor(g, "glowmite", 7));
        app.runFrames(3);
        scene = dynamic_cast<EnemyEditorScene*>(app.topScene());
        CHECK(scene != nullptr);
        if (scene) {
            std::string err;
            scene->devEdit(0, replaced(scene->devText(0), "\"name\": \"", "\"name\": \"X"));
            CHECK(!scene->devApply(&err) && err.find("Lecture seule") != std::string::npos);
            CHECK(!scene->devReplaceSheet(png(16, 16), &err) && err.find("Lecture seule") != std::string::npos);
        }
        app.popScene();
        app.runFrames(1);
        g.content.deleteUserEnemy(copy.id);

        // The layout of the tab, in the properties' room, at both sizes, in French and in English.
        for (const Language lang : {Language::French, Language::English}) {
            i18n::setLanguage(lang);
            for (const Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}}) {
                app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                app.renderer().refreshOutputSize();
                app.runFrames(1);
                UIContext& ui = g.ui;
                ui.begin(app, 1.0f / 60.0f);
                const Rect r{ui.screenW() - ui.s(470), ui.s(140), ui.s(460), ui.screenH() - ui.s(220)};
                for (int file = 0; file < 3; ++file)
                    for (bool retouch : {false, true}) {
                        const auto L = EnemyEditorScene::devLayout(ui, r, file, 9, retouch);
                        std::vector<Rect> parts = {L.files};
                        if (file < 2) {
                            for (const Rect& p : {L.code, L.problems, L.status, L.apply, L.revert}) parts.push_back(p);
                            CHECK(L.code.h >= ui.s(80) && L.problemRows >= 1);
                            CHECK(ui.text().measure("Annuler les modifications", FontFace::Bold, ui.s(L.buttonSize)).x <= L.revert.w - ui.s(20));
                            CHECK(ui.text().measure("Appliquer", FontFace::Bold, ui.s(L.buttonSize)).x <= L.apply.w - ui.s(20));
                        } else {
                            for (const Rect& p : {L.replace, L.exportPng, L.zoomOut, L.zoomIn, L.fit, L.sheet, L.message}) parts.push_back(p);
                            for (const Rect& t : L.tools) parts.push_back(t);
                            CHECK(L.tools.size() == (retouch ? 5u : 0u));
                            CHECK(ui.text().measure("Remplacer le PNG…", FontFace::Bold, ui.s(L.buttonSize)).x <= L.replace.w - ui.s(20));
                            CHECK(ui.text().measure("Exporter le PNG", FontFace::Bold, ui.s(L.buttonSize)).x <= L.exportPng.w - ui.s(20));
                            CHECK(ui.text().measure("Tout voir", FontFace::Bold, ui.s(L.buttonSize)).x <= L.fit.w - ui.s(20));
                            if (retouch)
                                for (size_t i : {0u, 1u, 2u, 4u}) {
                                    const char* labels[] = {"Crayon", "Gomme", "Pipette", "", "Annuler"};
                                    CHECK(ui.text().measure(labels[i], FontFace::Bold, ui.s(L.toolSize)).x <= L.tools[i].w - ui.s(20));
                                }
                            CHECK(L.sheet.h >= ui.s(60));
                        }
                        for (size_t i = 0; i < parts.size(); ++i) {
                            CHECK(inside(r, parts[i]));
                            for (size_t k = i + 1; k < parts.size(); ++k) CHECK(apart(parts[i], parts[k]));
                        }
                    }
                ui.end();
            }
        }
        i18n::setLanguage(Language::French);
        app.setWindowSize(1280, 720);
        app.renderer().refreshOutputSize();
        app.shutdown();
        app.onSceneRender = nullptr;
    }
}
