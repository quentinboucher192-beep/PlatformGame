// 2.129: the floating bar of a boss that fights without being the level's boss (an ambush's guardians, in the campaign
// and in the raids; docs/RAIDS.md « Barre flottante des boss d'embuscade »): over its boss, never under a panel of the
// HUD nor a scene's, never over another bar or a name; none for the level's boss (the HUD's big bar), none out of view,
// none when the option is off. Display only.

#include <SDL3/SDL.h>

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/Hud.h"
#include "game/gameplay/InputFrame.h"
#include "saves/Settings.h"
#include "tests/TestFramework.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

struct Blank : Scene {
    void render(float) override {}
};

/// A headless game.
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
        app.onSceneRender = [this](bool covered) { g->ui.sceneInput = !covered; };
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->progression.asterionFilmSeen = true;
        g->settings.language = "fr";
        g->applySettings();
    }
    ~Rig() {
        g->online.shutdown();
        app.shutdown();
        app.onSceneRender = nullptr;
        i18n::setLanguage(Language::French);
    }
    WorldServices ws() { return WorldServices{app.resources(), app.audio(), g->content, nullptr, 0.0f, 1.0f}; }
    void size(int w, int h) {
        app.setWindowSize(w, h);
        app.renderer().refreshOutputSize();
        app.runFrames(1);
        app.renderer().refreshOutputSize();
    }
};

/// The flat test level; `levelBoss`: an enemy object the level places as its boss (Reine sporale, far right).
std::unique_ptr<GameWorld> arena(Rig& rig, bool levelBoss = false) {
    LevelData l = LevelData::makeEmpty("test_boss_tags", "Test", "sylvanox");
    l.intro.steps.clear();
    if (levelBoss) {
        LevelObject o;
        o.id = "le_boss";
        o.type = "enemy";
        o.layer = "gameplay";
        o.rect = {1900, 736, 56, 64};
        o.props = {{"enemy", "spore_queen"}, {"boss", true}};
        l.objects.push_back(o);
    }
    auto w = std::make_unique<GameWorld>(rig.ws(), WorldMode::Play);
    w->load(l);
    w->seedGameplay(levelSeed("test_boss_tags"));
    for (int i = 0; i < 120; ++i) stepWorld(*w, InputFrame{}, kSimDt);
    return w;
}

/// Two campaign bosses brought into the fight (an ambush's guardians), awake and engaged, at x `a` and `b`.
std::vector<Enemy*> guardians(GameWorld& w, float a, float b) {
    Enemy* t = w.spawnEnemy("thornwarden", {a, 800.0f}, false);
    Enemy* m = w.spawnEnemy("echo_mycelia", {b, 800.0f}, true);
    CHECK(t != nullptr);
    CHECK(m != nullptr);
    stepWorld(w, InputFrame{}, kSimDt);  // they join the world's list
    std::vector<Enemy*> out;
    for (Enemy* e : {t, m}) {
        if (!e) continue;
        if (e->dormant()) e->wake(w);
        e->alert(w);
        out.push_back(e);
    }
    return out;
}

/// The HUD of `w` drawn once (the camera's view), its bars returned; `check`: nothing of them overlaps.
struct Drawn {
    std::vector<Hud::BossTag> tags;
    std::vector<Rect> blocks;
    Rect bigBar;
};
Drawn draw(Rig& rig, Hud& hud, GameWorld& w, const GameplaySettings& settings) {
    UIContext& ui = rig.g->ui;
    ui.begin(rig.app, 1.0f / 60.0f);
    const WorldView view = w.camera().view(static_cast<int>(ui.screenW()), static_cast<int>(ui.screenH()), 1.0f);
    hud.update(w, 1.0f / 60.0f);
    hud.render(ui, w, view, nullptr, settings);
    Drawn d;
    d.tags = hud.bossTags();
    for (int k = 0; k < Hud::kFadeBlocks; ++k)
        if (!hud.drawn(k).empty()) d.blocks.push_back(hud.drawn(k));
    d.bigBar = hud.drawn(static_cast<int>(HudElement::Boss));
    ui.end();
    return d;
}

void noOverlap(Rig& rig, const Drawn& d, const std::vector<Rect>& panels = {}) {
    const float W = rig.g->ui.screenW(), H = rig.g->ui.screenH();
    for (size_t i = 0; i < d.tags.size(); ++i) {
        const Rect& b = d.tags[i].box;
        CHECK(b.x >= 0.0f && b.y >= 0.0f && b.right() <= W && b.bottom() <= H);
        CHECK(b.x <= d.tags[i].bar.x + 0.5f && d.tags[i].bar.right() <= b.right() + 0.5f && d.tags[i].bar.bottom() <= b.bottom() + 0.5f);
        for (const Rect& k : d.blocks) {
            if (k.intersects(b)) std::printf("  barre flottante sous un bloc du HUD (%.0f x %.0f)\n", W, H);
            CHECK(!k.intersects(b));
        }
        for (const Rect& p : panels) CHECK(!p.intersects(b));
        for (size_t j = i + 1; j < d.tags.size(); ++j) CHECK(!d.tags[j].box.intersects(b));
    }
}

}  // namespace

TEST_CASE("boss tags: an ambush's two guardians each have their bar over them, apart, off the HUD, at every size") {
    Rig rig;
    rig.app.pushScene(std::make_unique<Blank>());
    auto w = arena(rig);
    std::vector<Enemy*> g = guardians(*w, 290.0f, 420.0f);
    CHECK(g.size() == 2);
    for (Enemy* e : g) CHECK(Hud::floatingBar(*w, *e));
    CHECK(w->activeBoss() == nullptr);
    GameplaySettings settings = rig.g->settings.gameplay;
    settings.focusMode = false;
    for (const Language lang : {Language::French, Language::English}) {
        i18n::setLanguage(lang);
        for (const Vec2 sz : {Vec2{1280, 720}, Vec2{1920, 1080}, Vec2{2560, 1440}}) {
            rig.size(static_cast<int>(sz.x), static_cast<int>(sz.y));
            Hud hud;
            draw(rig, hud, *w, settings);  // the blocks' places (the bars keep off them)
            const Drawn d = draw(rig, hud, *w, settings);
            CHECK(d.tags.size() == 2);
            noOverlap(rig, d);
            CHECK(d.bigBar.empty());  // no level boss: no big bar
            // Each over its own boss (its middle over the boss's, or as near as the screen allows).
            UIContext& ui = rig.g->ui;
            const WorldView view = w->camera().view(static_cast<int>(ui.screenW()), static_cast<int>(ui.screenH()), 1.0f);
            for (const Hud::BossTag& t : d.tags) {
                const Enemy* e = w->findEnemy(t.uid);
                CHECK(e != nullptr);
                if (!e) continue;
                const Rect body = view.toScreen(e->box);
                CHECK(t.box.bottom() <= body.y + 1.0f);  // above it
                CHECK(std::abs(t.bar.center().x - body.center().x) < t.bar.w * 0.5f);
            }
        }
    }
    i18n::setLanguage(Language::French);
}

TEST_CASE("boss tags: two guardians side by side stack their bars; a panel of the scene is never over one") {
    Rig rig;
    rig.app.pushScene(std::make_unique<Blank>());
    rig.size(1920, 1080);
    auto w = arena(rig);
    std::vector<Enemy*> g = guardians(*w, 330.0f, 345.0f);  // nearly on each other
    GameplaySettings settings = rig.g->settings.gameplay;
    Hud hud;
    draw(rig, hud, *w, settings);
    Drawn d = draw(rig, hud, *w, settings);
    CHECK(d.tags.size() == 2);
    noOverlap(rig, d);
    // A scene's panel where a bar was: the bar keeps off it (beside it, a little, else not shown); the raids' panels too.
    CHECK(!d.tags.empty());
    if (d.tags.empty()) return;
    const Rect where = d.tags.front().box;
    const std::vector<Rect> panel{Rect{where.x + where.w * 0.25f, where.y - 4.0f, where.w * 0.5f, where.h + 8.0f}};
    hud.setWorldLabelAvoid(panel);
    d = draw(rig, hud, *w, settings);
    noOverlap(rig, d, panel);
    hud.setWorldLabelAvoid({});
    hud.setRaidView(true);
    hud.setHintAvoid(panel);
    d = draw(rig, hud, *w, settings);
    noOverlap(rig, d, panel);
    hud.setRaidView(false);
    hud.setHintAvoid({});
    // The option off: no bar.
    settings.bossTags = false;
    d = draw(rig, hud, *w, settings);
    CHECK(d.tags.empty());
}

TEST_CASE("boss tags: the level's boss keeps the HUD's big bar only; a boss out of view has none") {
    Rig rig;
    rig.app.pushScene(std::make_unique<Blank>());
    rig.size(1920, 1080);
    auto w = arena(rig, true);
    std::vector<Enemy*> g = guardians(*w, 290.0f, 420.0f);
    GameplaySettings settings = rig.g->settings.gameplay;
    // The enemy the level places as its boss: never a floating bar, even engaged before its fight starts.
    Enemy* placed = nullptr;
    for (const auto& e : w->enemies())
        if (e->objectId() == "le_boss") placed = e.get();
    CHECK(placed != nullptr);
    if (placed) {
        if (placed->dormant()) placed->wake(*w);
        placed->alert(*w);
        CHECK(!Hud::floatingBar(*w, *placed));
    }
    // One of the two becomes the level's boss fight (the HUD's big bar): the other keeps its floating bar, no double bar.
    CHECK(g.size() == 2);
    if (g.size() != 2) return;
    w->startBoss(*g[0]);
    CHECK(!Hud::floatingBar(*w, *g[0]));
    CHECK(Hud::floatingBar(*w, *g[1]));
    Hud hud;
    draw(rig, hud, *w, settings);
    Drawn d = draw(rig, hud, *w, settings);
    CHECK(d.tags.size() == 1);
    if (!d.tags.empty()) CHECK(d.tags.front().uid == g[1]->uid());
    CHECK(!d.bigBar.empty());
    noOverlap(rig, d);
    // Out of view: no bar (its arrow shows it).
    g[1]->box.x += 1600.0f;
    g[1]->prevBox = g[1]->box;
    d = draw(rig, hud, *w, settings);
    CHECK(d.tags.empty());
}

TEST_CASE("boss tags: a title (a region's name) never lies over the boss's bar, wherever the player put it") {
    Rig rig;
    rig.app.pushScene(std::make_unique<Blank>());
    rig.size(1920, 1080);
    auto w = arena(rig, true);
    std::vector<Enemy*> g = guardians(*w, 290.0f, 420.0f);
    CHECK(!g.empty());
    if (g.empty()) return;
    w->startBoss(*g[0]);
    GameplaySettings settings = rig.g->settings.gameplay;
    for (float y : {0.24f, 0.3f, 0.5f, 0.93f}) {
        HudPlace& hp = settings.hud[HudElement::Boss];
        hp.custom = true;
        hp.x = 0.5f;
        hp.y = y;
        WorldMessage m;
        m.style = WorldMessage::Style::Title;
        m.text = "Le Cœur de l'Outremonde";
        m.duration = 4.0f;
        m.age = 1.0f;  // past its fade in
        w->message(m);
        Hud hud;
        draw(rig, hud, *w, settings);
        const Drawn d = draw(rig, hud, *w, settings);
        CHECK(!d.bigBar.empty());
        CHECK(hud.titleRects().size() == 1);
        for (const Rect& t : hud.titleRects()) {
            if (t.intersects(d.bigBar)) std::printf("  titre sur la barre du boss posée à %.2f de la hauteur\n", y);
            CHECK(!t.intersects(d.bigBar));
            CHECK(t.y >= 0.0f);
            CHECK(t.bottom() <= rig.g->ui.screenH());
        }
    }
}
