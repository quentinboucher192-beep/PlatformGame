// 2.123.1: in a raid, the names over the players and their souls (Hud, game/gameplay/HudTeam.cpp) keep off the panels the
// raid's screen draws over the HUD afterwards (RaidGameScene::drawRaidHud: minimap, objectives, alerts, chat, the « TEST
// ADMIN » badge…): a name met by one is moved off it as off another name, or not drawn when no place is left — never under
// it (CLAUDE.md, « Aucun chevauchement »). Alone and in a team, nothing is kept out: nothing changes.

#include <SDL3/SDL.h>

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/Hud.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/LevelFingerprint.h"
#include "saves/RaidHudLayout.h"
#include "saves/Settings.h"
#include "tests/TestFramework.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

struct Blank : Scene {
    void render(float) override {}
};

/// A headless game at 1280 x 720.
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
        g->settings.gameplay.raidHud = RaidHudLayout{};  // never kept: the next tests start from the usual layout
        g->online.shutdown();
        app.shutdown();
        app.onSceneRender = nullptr;
        i18n::setLanguage(Language::French);
    }
    WorldServices ws() { return WorldServices{app.resources(), app.audio(), g->content, nullptr, 0.0f, 1.0f}; }
};

/// The label drawn over the player whose head is at screen x `x` (a name is centred over its player), or nullptr.
const Rect* labelAt(const std::vector<Rect>& labels, float x) {
    for (const Rect& r : labels)
        if (std::abs(r.center().x - x) < 2.0f) return &r;
    return nullptr;
}

/// Names of the raid screen's last frame drawn over one of its panels: of the panels it also drew the frame before (the
/// names keep off them as they were drawn then: a panel that appears or moves is avoided from the next frame on).
int namesUnderPanels(const RaidScreenDrawn& now, const std::vector<Rect>& before, int& checked) {
    int bad = 0;
    for (const Rect& p : now.panels) {
        bool stable = false;
        for (const Rect& b : before) stable = stable || b == p;
        if (!stable || p.empty()) continue;
        ++checked;
        for (const Rect& n : now.teamLabels)
            if (n.intersects(p)) {
                std::printf("  nom (%.0f, %.0f, %.0f x %.0f) sous un panneau (%.0f, %.0f, %.0f x %.0f)\n", n.x, n.y, n.w, n.h, p.x, p.y, p.w,
                            p.h);
                ++bad;
            }
    }
    return bad;
}

/// An administrator's test of a raid arena, 8 players (7 simulated), played `frames` frames: no name over a panel at any
/// frame; how many names were drawn in all (the check is not empty).
int playArena(Rig& rig, int frames, int& namesDrawn) {
    RaidTestSetup t;
    t.branch = "bras_droit";
    t.zone = 8;
    t.players = 8;
    t.capture = true;  // no account: solo, local, never reported
    rig.app.pushScene(makeRaidTest(*rig.g, t));
    int bad = 0, checked = 0, played = 0;
    std::vector<Rect> before;
    uint64_t seen = raidScreenDrawnLast().frames;
    for (int f = 0; f < frames; ++f) {
        rig.app.runFrames(1);
        const RaidScreenDrawn& d = raidScreenDrawnLast();
        if (d.frames == seen) continue;  // not in play yet (the zone loading)
        seen = d.frames;
        ++played;
        namesDrawn += static_cast<int>(d.teamLabels.size());
        bad += namesUnderPanels(d, before, checked);
        before = d.panels;
    }
    rig.app.popScene();
    rig.app.runFrames(2);
    CHECK(played > frames / 2);
    CHECK(checked > played);  // several panels checked at each frame
    return bad;
}

}  // namespace

TEST_CASE("raid labels (2.123.1): a name met by a panel of the raid's screen is moved off it, or not drawn; never under it") {
    Rig rig;
    rig.app.pushScene(std::make_unique<Blank>());
    LevelData l = LevelData::makeEmpty("test_raid_team_labels", "Test", "sylvanox");
    l.intro.steps.clear();
    auto w = std::make_unique<GameWorld>(rig.ws(), WorldMode::Play);
    w->setTeamSize(8);
    w->setKeysPerSlot(true);
    w->load(l);
    w->seedGameplay(levelSeed("test_raid_team_labels"));
    std::vector<InputFrame> idle(8);
    for (int i = 0; i < 60; ++i) stepTeam(*w, idle.data(), 8, kSimDt);

    UIContext& ui = rig.g->ui;
    ui.begin(rig.app, 1.0f / 60.0f);
    WorldView view;
    view.screenW = static_cast<int>(ui.screenW());
    view.screenH = static_cast<int>(ui.screenH());
    view.scale = ui.screenH() / Camera::kViewHeight;
    view.topLeft = {0.0f, w->playerAt(0).box.y - ui.screenH() * 0.45f / view.scale};
    // The eight players side by side across the screen, their names apart.
    std::vector<float> headX;
    for (int i = 0; i < 8; ++i) {
        headX.push_back((static_cast<float>(i) + 0.5f) * ui.screenW() / 8.0f);
        Player& p = w->playerAt(i);
        p.box.x = view.topLeft.x + headX.back() / view.scale - p.box.w * 0.5f;
        headX.back() = view.toScreen(Vec2{p.center().x, 0.0f}).x;
    }
    Hud hud;
    Hud::TeamInfo info;
    for (int i = 0; i < 8; ++i) {
        info.names.push_back("Joueur simulé " + std::to_string(i + 1));
        info.colors.push_back(Color{124, 240, 240, 255});
    }
    hud.setTeam(info);
    hud.setRaidView(true);
    GameplaySettings settings = rig.g->settings.gameplay;
    settings.focusMode = false;
    hud.update(*w, 1.0f / 60.0f);

    // Nothing kept out (alone, a team): each name over its player.
    hud.render(ui, *w, view, nullptr, settings);
    const std::vector<Rect> natural = hud.teamLabelRects();
    CHECK(natural.size() == 8u);
    std::vector<Rect> own(8);
    for (int i = 0; i < 8; ++i) {
        const Rect* r = labelAt(natural, headX[static_cast<size_t>(i)]);
        CHECK(r != nullptr);
        own[static_cast<size_t>(i)] = *r;
    }
    const float h = own[1].h;
    // The panels of a raid's screen: one at the top down to the middle of player 2's name (no room above it: just under
    // it, by its player), one at the top far past player 3's name (no room by its player: not drawn), one over the lower
    // half of player 4's name with room above it (moved up), one at the bottom left under player 1's name (moved up).
    const Rect top1{own[1].x - 10.0f, 0.0f, own[1].w + 20.0f, own[1].y + h * 0.5f};
    const Rect top2{own[2].x - 10.0f, 0.0f, own[2].w + 20.0f, own[2].bottom() + h * 3.0f};
    const Rect mid3{own[3].x - 10.0f, own[3].y + h * 0.5f, own[3].w + 20.0f, h * 3.0f};
    const Rect low0{0.0f, own[0].y + h * 0.3f, own[0].right() + 4.0f, ui.screenH() - own[0].y};
    const std::vector<Rect> panels{top1, top2, mid3, low0};
    hud.setLabelKeepOut(panels);
    hud.render(ui, *w, view, nullptr, settings);
    const std::vector<Rect> kept = hud.teamLabelRects();
    for (const Rect& n : kept)
        for (const Rect& p : panels) CHECK(!n.intersects(p));
    const Rect* n0 = labelAt(kept, own[0].center().x);
    const Rect* n1 = labelAt(kept, own[1].center().x);
    const Rect* n3 = labelAt(kept, own[3].center().x);
    CHECK(n0 != nullptr);
    CHECK(n0->bottom() <= low0.y);  // up, over the panel
    CHECK(n1 != nullptr);
    CHECK(n1->y >= top1.bottom() && n1->y - own[1].y <= h * 2.0f);  // just under the panel, by its player
    CHECK(labelAt(kept, own[2].center().x) == nullptr);              // no place by its player: not drawn
    CHECK(n3 != nullptr);
    CHECK(n3->bottom() <= mid3.y);  // up, over the panel
    for (int i = 4; i < 8; ++i) {   // the others, met by none: where they were
        const Rect* n = labelAt(kept, own[static_cast<size_t>(i)].center().x);
        CHECK(n != nullptr);
        CHECK(*n == own[static_cast<size_t>(i)]);
    }

    // Nothing kept out again: every name back over its player.
    hud.setLabelKeepOut({});
    hud.render(ui, *w, view, nullptr, settings);
    CHECK(hud.teamLabelRects() == natural);
    ui.end();
}

TEST_CASE("raid labels (2.123.1): in an arena of 8 players, no name over the players under a panel of the raid's screen") {
    Rig rig;
    int names = 0;
    CHECK(playArena(rig, 300, names) == 0);
    CHECK(names > 0);
}

TEST_CASE("raid labels (2.123.1): the minimap and the objectives placed over the players: their names keep off them") {
    Rig rig;
    // Paramètres › HUD › « Raids »: the minimap and the objectives moved and enlarged over the middle of the screen, where
    // the players stand (the camera follows this computer's player).
    RaidHudLayout& l = rig.g->settings.gameplay.raidHud;
    l[RaidHudElement::Minimap].custom = true;
    l[RaidHudElement::Minimap].x = 0.36f;
    l[RaidHudElement::Minimap].y = 0.30f;
    l[RaidHudElement::Minimap].scale = 2.0f;
    l[RaidHudElement::Objectives].custom = true;
    l[RaidHudElement::Objectives].x = 0.02f;
    l[RaidHudElement::Objectives].y = 0.42f;
    l[RaidHudElement::Objectives].scale = 1.5f;
    int names = 0;
    CHECK(playArena(rig, 300, names) == 0);
    CHECK(names > 0);
}
