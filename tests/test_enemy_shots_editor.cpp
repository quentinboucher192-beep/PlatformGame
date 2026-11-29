// Projectiles à comportement in the enemy editor (editors/enemy_editor/EnemyEditorShots.cpp): an attack's section of
// fields, and its test arena, where « Tester : <attaque> » plays the attack, its shots and their rules included.

#include <SDL3/SDL.h>

#include "editors/enemy_editor/EnemyEditAccess.h"
#include "editors/enemy_editor/EnemyEditorScene.h"
#include "engine/core/Application.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/ShotRules.h"
#include "tests/TestFramework.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {
void clickAt(Vec2 at) {
    SDL_Event down{};
    down.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    down.button.button = SDL_BUTTON_LEFT;
    down.button.down = true;
    down.button.x = at.x;
    down.button.y = at.y;
    SDL_PushEvent(&down);
    SDL_Event up = down;
    up.type = SDL_EVENT_MOUSE_BUTTON_UP;
    up.button.down = false;
    SDL_PushEvent(&up);
}

const Projectile* ruledShot(const GameWorld* w) {
    if (!w) return nullptr;
    for (const Projectile& p : w->projectiles())
        if (p.alive && p.rules && !p.fromPlayer) return &p;
    return nullptr;
}
}  // namespace

TEST_CASE("Enemy editor: « Tester : <attaque> » plays a grenade's countdown and bounces in the arena") {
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
        // The player's own copy of an entity, its only attack a grenade: lobbed, it hops twice, lies, blows.
        EnemyDefinition copy = duplicateForEditing(g.content, *g.content.enemy("glowmite"));
        AttackDef a = copy.attacks.empty() ? AttackDef{} : copy.attacks.front();
        a.id = "grenade";
        a.name = "Grenade";
        a.type = AttackType::Arc;
        a.projectile = "grenade";
        a.projectileSpeed = 220.0f;
        a.gravity = 500.0f;
        a.explosionRadius = 36.0f;
        a.range = 300.0f;  // never chosen by itself in the arena (Nova starts farther)
        a.cooldown = 60.0f;
        a.telegraph = 0.2f;
        a.bounces = 2;
        a.shot.fuse = 2.5f;
        a.shot.bounceDamping = 0.4f;
        copy.attacks = {a};
        CHECK(g.content.saveUserEnemy(copy));
        app.pushScene(makeEnemyEditor(g, copy.id, 2));  // « Attaques »
        app.runFrames(3);
        auto* scene = dynamic_cast<EnemyEditorScene*>(app.topScene());
        CHECK(scene != nullptr);
        if (scene) {
            CHECK(scene->working().attacks.size() == 1 && scene->working().attacks[0].shot.fuse == 2.5f);
            Rect button;
            CHECK(g.ui.navigableRect("arena/attack", button));
            CHECK(ruledShot(scene->arenaWorld()) == nullptr);
            clickAt(button.center());
            bool fired = false, rested = false, counted = false;
            for (int i = 0; i < 30 * 4 && !(fired && rested && !ruledShot(scene->arenaWorld())); ++i) {
                app.runFrames(1);
                if (const Projectile* p = ruledShot(scene->arenaWorld())) {
                    fired = true;
                    rested = rested || p->st.resting;
                    counted = counted || (p->st.fuse > 0.0f && p->st.fuse < 2.5f);
                }
            }
            CHECK(fired);    // the attack played its shot, with its rules
            CHECK(counted);  // counting down
            CHECK(rested);   // it lay on the arena's floor after its hops
            CHECK(ruledShot(scene->arenaWorld()) == nullptr);  // then blew
        }
        app.popScene();
        app.runFrames(1);
        g.content.deleteUserEnemy(copy.id);
        app.shutdown();
        app.onSceneRender = nullptr;
    }
}
