#include "ui/online/OnlineToasts.h"

#include <algorithm>
#include <optional>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/Easing.h"
#include "game/GameServices.h"
#include "ui/online/RaidWidgets.h"

namespace cosmic {

namespace {
constexpr float kLife = 5.5f;
/// 0305: a banner stays this long shown (its time counted only while drawn), and waits this long at most for a free place
/// (afterwards the pause's « Invitation reçue » still answers it).
constexpr float kBannerLife = 9.0f;
constexpr float kBannerWait = 120.0f;
constexpr size_t kMaxBanners = 3;

Color kindColor(const UITheme& th, OnlineService::Notification::Kind k) {
    switch (k) {
        case OnlineService::Notification::Kind::Success: return th.success;
        case OnlineService::Notification::Kind::Warning: return th.warm;
        case OnlineService::Notification::Kind::Error: return th.danger;
        case OnlineService::Notification::Kind::Record: return Color{255, 206, 84, 255};
        case OnlineService::Notification::Kind::Friend: return Color{150, 170, 255, 255};
        case OnlineService::Notification::Kind::Message: return Color{120, 220, 255, 255};
        case OnlineService::Notification::Kind::Workshop: return Color{255, 170, 120, 255};
        default: return th.accent;
    }
}

constexpr float kTitleSize = 17.0f, kBodySize = 15.0f, kHintSize = 13.0f;
}  // namespace

void OnlineToasts::update(GameServices& g, float dt) {
    // During a run the notifications stay queued in the service and appear afterwards — but for the invitations, shown
    // at once as a banner kept off the HUD.
    Scene* top = g.app.topScene();
    bool hold = top && top->holdsNotifications();
    if (hold) {
        for (auto& n : g.online.takeInvitationNotifications()) {
            banners_.push_back({n, 0.0f, 0.0f, false});
            while (banners_.size() > kMaxBanners) banners_.pop_front();
        }
    } else {
        // The run is over (or its pause is a screen of its own): the invitations not shown yet become toasts.
        for (auto& b : banners_)
            if (b.t <= 0.0f) toasts_.push_back({b.n, 0.0f});
        banners_.clear();
    }
    for (auto& n : hold ? std::vector<OnlineService::Notification>{} : g.online.takeNotifications()) {
        toasts_.push_back({n, 0.0f});
        bool loud = n.kind == OnlineService::Notification::Kind::Record || n.kind == OnlineService::Notification::Kind::Friend ||
                    n.kind == OnlineService::Notification::Kind::Message || n.kind == OnlineService::Notification::Kind::Workshop;
        g.uiSound(loud ? "ui_confirm" : "ui_move", 0.5f);
    }
    for (auto& t : toasts_) t.t += dt;
    while (!toasts_.empty() && toasts_.front().t > kLife) toasts_.pop_front();
    while (toasts_.size() > 4) toasts_.pop_front();
    // The banner shown counts its time; the others wait (each a bounded time).
    for (size_t i = 0; i < banners_.size(); ++i) {
        Waiting& b = banners_[i];
        b.waited += dt;
        if (i == 0 && b.shown) {
            if (b.t <= 0.0f) g.uiSound("ui_confirm", 0.5f);
            b.t += dt;
        }
    }
    while (!banners_.empty() && (banners_.front().t > kBannerLife || banners_.front().waited > kBannerWait)) banners_.pop_front();
}

std::optional<Rect> OnlineToasts::placeBanner(Vec2 size, const std::vector<Rect>& avoid, float screenW, float maxY, float margin, float gap) {
    if (size.x <= 0.0f || size.y <= 0.0f || size.x > screenW - 2.0f * margin) return std::nullopt;
    const float xs[3] = {(screenW - size.x) * 0.5f, screenW - margin - size.x, margin};
    const float step = std::max(gap, size.y * 0.25f);
    for (float y = margin; y + size.y <= maxY; y += step)
        for (float x : xs) {
            const Rect r{x, y, size.x, size.y};
            const Rect wide{r.x - gap, r.y - gap, r.w + 2.0f * gap, r.h + 2.0f * gap};
            if (std::none_of(avoid.begin(), avoid.end(), [&](const Rect& a) { return !a.empty() && wide.intersects(a); })) return r;
        }
    return std::nullopt;
}

OnlineToasts::Banner OnlineToasts::layoutBanner(UIContext& ui, const OnlineService::Notification& n, float maxW) {
    Banner b;
    const float in = ui.s(14), textW = maxW - in * 2.0f - ui.s(6);
    b.titleSize = ui.fitFont(n.title, FontFace::Bold, kTitleSize, textW, 0.75f);
    b.body = raidui::wrap(ui, n.text, FontFace::Body, kBodySize, textW, 3);
    b.hint = raidui::wrap(ui, bannerHint(), FontFace::Body, kHintSize, textW, 2);
    const float titleH = ui.text().measure(n.title, FontFace::Bold, ui.s(b.titleSize)).y;
    const float bodyLine = ui.s(kBodySize) * 1.35f, hintLine = ui.s(kHintSize) * 1.35f;
    b.size = {maxW, in + titleH + ui.s(6) + bodyLine * static_cast<float>(b.body.size()) + ui.s(4) + hintLine * static_cast<float>(b.hint.size()) + in};
    return b;
}

void OnlineToasts::render(GameServices& g) {
    if (toasts_.empty() && banners_.empty()) return;
    UIContext& ui = g.ui;
    ui.begin(g.app, g.app.frameTime() / 1000.0f);
    HudArt art(ui.r(), ui.app().resources());
    float w = ui.s(420);
    float y = ui.s(78);
    for (const auto& t : toasts_) {
        // The text wraps: the toast grows instead of cutting the message.
        float textW = w - ui.s(36);
        float textH = ui.text().measureWrapped(t.n.text, FontFace::Body, ui.s(15), textW).y;
        float h = ui.s(44) + std::max(textH, ui.s(18)) + ui.s(10);
        float in = applyEase(Ease::OutCubic, std::clamp(t.t / 0.35f, 0.0f, 1.0f));
        float out = std::clamp((kLife - t.t) / 0.5f, 0.0f, 1.0f);
        float a = std::min(in, out);
        Rect r{ui.screenW() - ui.s(20) - w + (1.0f - in) * ui.s(60), y, w, h};
        Color c = kindColor(ui.theme(), t.n.kind);
        art.panel(r, ui.s(10), Color{10, 15, 34, static_cast<uint8_t>(252 * a)});
        art.panel({r.x, r.y, ui.s(5), r.h}, ui.s(2), c.withAlphaF(a));
        art.rim(r, ui.s(10), c.withAlphaF(0.5f * a), ui.s(1.2f));
        // The title on its line: smaller when long (a reward's name), never past the toast.
        float tf = ui.fitFont(t.n.title, FontFace::Bold, 18, textW, 0.7f);
        ui.label(ui.elide(t.n.title, FontFace::Bold, tf, textW), {r.x + ui.s(18), r.y + ui.s(22)}, tf, c.withAlphaF(a), Align::Left, FontFace::Bold,
                 VAlign::Middle);
        ui.labelWrapped(t.n.text, {r.x + ui.s(18), r.y + ui.s(38)}, textW, 15, ui.theme().text.withAlphaF(a));
        y += (h + ui.s(10)) * std::max(a, 0.2f);
    }
    if (banners_.empty()) return;
    // 0305: the first invitation waiting, as a compact banner in the first place free of the HUD (none: not now).
    Waiting& b = banners_.front();
    b.shown = false;
    const Scene* top = g.app.topScene();
    std::vector<Rect> avoid;
    if (!top || !top->holdsNotifications() || !top->notificationAvoid(avoid)) return;
    const float W = ui.screenW(), H = ui.screenH();
    const float bw = std::min(ui.s(520), W - ui.s(32));
    const Banner L = layoutBanner(ui, b.n, bw);
    const std::optional<Rect> at = placeBanner(L.size, avoid, W, H * 0.45f, ui.s(12), ui.s(8));
    if (!at) return;
    b.shown = true;
    const Rect r = *at;
    const float a = std::min(std::clamp(b.t / 0.3f, 0.0f, 1.0f), std::clamp((kBannerLife - b.t) / 0.5f, 0.0f, 1.0f));
    const float k = std::max(a, b.t <= 0.0f ? 0.0f : 0.15f);
    const Color c = kindColor(ui.theme(), b.n.kind);
    art.panel(r, ui.s(10), Color{10, 15, 34, static_cast<uint8_t>(240 * k)});
    art.panel({r.x, r.y, ui.s(5), r.h}, ui.s(2), c.withAlphaF(k));
    art.rim(r, ui.s(10), c.withAlphaF(0.6f * k), ui.s(1.2f));
    const float in = ui.s(14), x = r.x + in + ui.s(6), textW = r.w - in * 2.0f - ui.s(6);
    float ty = r.y + in;
    const float titleH = ui.text().measure(b.n.title, FontFace::Bold, ui.s(L.titleSize)).y;
    ui.label(ui.elide(b.n.title, FontFace::Bold, L.titleSize, textW), {x, ty + titleH * 0.5f}, L.titleSize, c.withAlphaF(k), Align::Left, FontFace::Bold,
             VAlign::Middle);
    ty += titleH + ui.s(6);
    const float bodyLine = ui.s(kBodySize) * 1.35f, hintLine = ui.s(kHintSize) * 1.35f;
    ty += raidui::drawLines(ui, L.body, {x, ty}, kBodySize, bodyLine, ui.theme().text.withAlphaF(k));
    ty += ui.s(4);
    raidui::drawLines(ui, L.hint, {x, ty}, kHintSize, hintLine, Color{255, 205, 110, 255}.withAlphaF(k));
}

}  // namespace cosmic
