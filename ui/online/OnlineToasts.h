#pragma once

#include <deque>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "game/online/OnlineService.h"

namespace cosmic {

class GameServices;
class UIContext;

/// In-game notifications of Cosmic Online (new record, record verified or refused, record
/// beaten, synchronisation...), drawn above every screen without blocking it.
///
/// 0305: during a run (a scene that holds the notifications) they wait, but for the invitations waiting for an answer
/// (OnlineService::Notification::invitation): one at a time, a compact banner at the top of the screen in the first
/// place free of the HUD (Scene::notificationAvoid), never over it — none free: it waits, its time not counted. It says
/// how to answer (the pause's « Invitation reçue »).
class OnlineToasts {
public:
    void update(GameServices& g, float dt);
    void render(GameServices& g);

    /// Where a banner of `size` goes: the first place of the top band (the middle, the right, the left; then lower, down
    /// to `maxY`) that meets none of `avoid` (kept `gap` away) and stays in the screen; nullopt when none is free.
    static std::optional<Rect> placeBanner(Vec2 size, const std::vector<Rect>& avoid, float screenW, float maxY, float margin, float gap);
    /// The banner's size and lines for `n` in `maxW` (measured as it is drawn).
    struct Banner {
        Vec2 size;
        float titleSize = 0.0f;
        std::vector<std::string> body, hint;
    };
    static Banner layoutBanner(UIContext& ui, const OnlineService::Notification& n, float maxW);
    /// The hint under an invitation's text in a banner.
    static const char* bannerHint() { return "Mettez le jeu en pause pour répondre (« Invitation reçue »)."; }

private:
    struct Toast {
        OnlineService::Notification n;
        float t = 0.0f;
    };
    std::deque<Toast> toasts_;
    // 0305: the invitations held by a run: the first one shown as a banner (`t`: its time shown; `waited`: since it came).
    struct Waiting {
        OnlineService::Notification n;
        float t = 0.0f, waited = 0.0f;
        bool shown = false;  // drawn at the last frame
    };
    std::deque<Waiting> banners_;
};

}  // namespace cosmic
