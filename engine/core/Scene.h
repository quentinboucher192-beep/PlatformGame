#pragma once

#include <memory>

#include <SDL3/SDL.h>

#include <vector>

#include "engine/core/Math.h"

namespace cosmic {

class Application;

/// A screen of the game (menu, gameplay, editor...). Scenes form a stack managed by
/// the Application; overlays (pause menu, dialogs) render on top of the scene below.
class Scene {
public:
    virtual ~Scene() = default;

    virtual void onEnter() {}
    virtual void onExit() {}
    /// 2.144: the scene leaves the stack for good (after onExit); `self` owns it. A scene may move itself elsewhere
    /// (a coop game kept for its rejoin window, docs/COOP.md « Partie suspendue »): left as is, it is destroyed.
    virtual void onDiscard(std::unique_ptr<Scene>& /*self*/) {}
    /// Called when the scene above this one was removed.
    virtual void onResume() {}
    virtual void handleEvent(const SDL_Event& /*e*/) {}
    /// Fixed-rate simulation step (Application::kFixedDt).
    virtual void fixedUpdate(float /*dt*/) {}
    /// Variable-rate update (visual effects, UI).
    virtual void update(float /*dt*/) {}
    /// `alpha` = interpolation factor between the two last fixed steps.
    virtual void render(float alpha) = 0;
    /// Extra lines for the debug overlay (F3).
    virtual void renderDebug() {}

    /// Overlays let the scene below render (and optionally update).
    virtual bool isOverlay() const { return false; }
    virtual bool updatesSceneBelow() const { return false; }
    /// A game that must go on whatever covers it (a team online or on the local network, a raid: the others play
    /// on, its frames must be sent): stepped and updated even under screens opened over it (the keys of its pause).
    /// It then reads no menu input of its own while it is not on top.
    virtual bool updatesWhenCovered() const { return false; }
    /// While this scene is on top, non-essential popups (online notifications) wait.
    virtual bool holdsNotifications() const { return false; }
    /// 0305: while this scene holds the notifications, where an invitation's banner may not go (screen pixels: the parts of
    /// its HUD drawn at the last frame, its panels). `out` gets them; return false to keep every banner away for now (a
    /// menu of the scene covers the screen: its pause shows « Invitation reçue » itself).
    virtual bool notificationAvoid(std::vector<Rect>& /*out*/) const { return true; }
    /// While this scene is on top, the mouse pointer is hidden (a level being played); it comes
    /// back as soon as a menu (pause, results...) is on top or the scene shows its own menu.
    virtual bool hidesCursor() const { return false; }
    /// 2.149 (docs/ASSET_OVERRIDES.md « Moment sûr »): a menu where the game's textures may be replaced now, by its
    /// name in the whitelist (assetovr::safeScreens()); "" for every other screen (a level even paused, a raid, a team's
    /// game or room, a replay, a ghost, a film, a story, the TAS, an editor…). The modal « Nouvelles textures » opens
    /// only while every scene of the stack gives a name of that list.
    virtual const char* safeMomentName() const { return ""; }
    /// 2.170: whether an event's introduction (ui/screens/EventIntroScene) may open over this scene when it is on top:
    /// 0 never (a level, a film, a modal…), 1 a menu (only with no level, coop game or raid under it), 2 the end of a
    /// run (its results, even over the level just finished). The menus of the « moment sûr » by default.
    virtual int announcementMoment() const { return *safeMomentName() ? 1 : 0; }

    void attach(Application* app) { app_ = app; }
    Application& app() { return *app_; }

protected:
    Application* app_ = nullptr;
};

}  // namespace cosmic
