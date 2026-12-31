// 2.174: a world or a level just opened, revealed once (Progression::revealed): the screen darkens, a comet falls to
// the centre and bursts (sprites: ui/events, ui/reveal), the planet spins in out of its shadow (its illustration) or the level's window opens on its
// own scenery (its background layers), in turning rays and sparkles; then its name. Several in a row, one after the
// other. Skippable after a moment (Entrée / clic / A), Échap skips them all. Display only.

#include <algorithm>
#include <cmath>

#include "engine/core/Easing.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "game/GameServices.h"
#include "ui/screens/Navigation.h"

namespace cosmic {

namespace {

constexpr float kLength = 4.4f;  // seconds an opening lasts when nothing is pressed
constexpr float kSkippable = 1.4f;
constexpr float kBurst = 0.85f;  // the star's burst, the picture coming out of it

float backOut(float k) {  // a little past 1, then back (the picture's arrival)
    const float c = 1.70158f, x = k - 1.0f;
    return 1.0f + (c + 1.0f) * x * x * x + c * x * x;
}

class UnlockRevealScene : public Scene {
public:
    UnlockRevealScene(GameServices& g, std::vector<UnlockReveal> items) : g_(g), items_(std::move(items)) {}
    bool isOverlay() const override { return true; }

    void onEnter() override { begin(); }

    void update(float dt) override {
        const float was = t_;
        t_ += dt;
        if (was < kBurst && t_ >= kBurst) g_.uiSound("power_unlock", 0.9f);
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        Renderer& r = ui.r();
        const float W = ui.screenW(), H = ui.screenH(), u = std::min(W, H);
        const UnlockReveal& it = items_[index_];
        const Color glow = it.color.a ? it.color : Color{120, 200, 255, 255};
        const float fadeOut = std::clamp((kLength - t_) / 0.35f, 0.0f, 1.0f);
        art.flat({0, 0, W, H}, 0.0f, Color{4, 6, 14, static_cast<uint8_t>(225.0f * std::min(1.0f, (t_ + (index_ > 0 ? 0.5f : 0.0f)) / 0.5f))});
        const Vec2 c{W * 0.5f, H * 0.44f};
        const float size = u * (it.planet ? 0.36f : 0.3f);
        // All drawn with sprites (ui/events, ui/reveal): the comet, its star, the shockwave, the rays, the frame, the plate.
        auto sprite = [&](const char* path, Vec2 at, Vec2 sz, Color tint, float angle = 0.0f, BlendMode blend = BlendMode::Alpha) {
            if (auto tex = g_.app.resources().texture(path, false)) r.drawTexture(*tex, nullptr, Rect::fromCenter(at, sz), tint, blend, false, false, angle);
        };
        // The comet: from the top right to the centre (0 → kBurst), its tail turned along its path.
        if (t_ < kBurst) {
            const float k = applyEase(Ease::OutCubic, std::clamp(t_ / kBurst, 0.0f, 1.0f));
            const Vec2 from{c.x + size * 0.9f, -size * 0.2f}, at = from + (c - from) * k;
            const float ang = std::atan2(c.y - from.y, c.x - from.x) * 57.2958f;
            const Vec2 back = (from - c) * (1.0f / std::max(1.0f, std::hypot(from.x - c.x, from.y - c.y)));
            sprite("ui/events/shooting_star.png", at + back * (size * 0.5f), {size * 1.1f, size * 0.2f}, Color::white(), ang + 180.0f, BlendMode::Additive);
            const float st = size * (0.4f + 0.3f * k);
            sprite("ui/events/star.png", at, {st, st}, Color::white(), t_ * 90.0f, BlendMode::Additive);
        }
        const float s = std::clamp((t_ - kBurst) / 0.75f, 0.0f, 1.0f);  // the picture's arrival
        if (t_ >= kBurst) {
            // The rays turning slowly behind, the shockwave, and the little stars thrown out by the burst.
            const float rk = std::min(1.0f, (t_ - kBurst) / 0.5f) * fadeOut;
            sprite("ui/reveal/rays.png", c, {size * 2.6f, size * 2.6f}, glow.withAlphaF(0.55f * rk), t_ * 17.0f, BlendMode::Additive);
            const float sw = std::min(1.0f, (t_ - kBurst) / 0.6f);
            if (sw < 1.0f) sprite("ui/events/shockwave.png", c, Vec2{1.0f, 1.0f} * (size * (0.6f + 2.2f * sw)), glow.withAlphaF(1.0f - sw), 0.0f, BlendMode::Additive);
            const float pk = std::clamp((t_ - kBurst) / 1.4f, 0.0f, 1.0f);
            for (int i = 0; i < 14; ++i) {
                const float a = static_cast<float>(i) * 2.39996f;  // golden angle: spread without randomness
                const float dist = size * (0.35f + 0.9f * applyEase(Ease::OutCubic, pk));
                const Vec2 p = c + Vec2{std::cos(a), std::sin(a)} * dist + Vec2{0.0f, size * 0.25f * pk * pk};
                const float st = ui.s(34.0f) * (1.0f - pk) + ui.s(8.0f);
                sprite("ui/events/star.png", p, {st, st}, Color::white().withAlphaF(1.0f - pk), 0.0f, BlendMode::Additive);
            }
            // The picture: out of its shadow into its colours.
            const float scale = std::max(0.0f, backOut(s));
            const float light = std::clamp((t_ - kBurst - 0.3f) / 0.8f, 0.0f, 1.0f);
            const uint8_t v = static_cast<uint8_t>(40 + 215 * light);
            const Color tint = Color{v, v, static_cast<uint8_t>(std::min(255, v + 30)), static_cast<uint8_t>(255 * fadeOut)};
            if (it.planet) {
                const float spin = (1.0f - applyEase(Ease::OutCubic, s)) * 540.0f;
                if (auto tex = g_.app.resources().texture(it.textures.empty() ? std::string{} : it.textures.front(), false))
                    r.drawTexture(*tex, nullptr, Rect::fromCenter(c, {size * scale, size * scale}), tint, BlendMode::Alpha, false, false, spin);
            } else {
                // The level's window: its sky and layers, drifting at their own pace, in its jewelled frame.
                const Rect win = Rect::fromCenter(c, {size * 1.6f * scale, size * 0.9f * scale});
                if (win.w > 2.0f && win.h > 2.0f) {
                    art.flat(win, 0.0f, Color{8, 12, 26, static_cast<uint8_t>(230 * fadeOut)});
                    r.pushClip(win);
                    for (size_t i = 0; i < it.textures.size(); ++i) {
                        auto tex = g_.app.resources().texture(it.textures[i], false);
                        if (!tex || tex->width() <= 0 || tex->height() <= 0) continue;
                        const float hh = win.h * (i == 0 ? 1.0f : 0.85f);
                        const float ww = std::max(win.w, hh * static_cast<float>(tex->width()) / static_cast<float>(tex->height()));
                        const float drift = std::fmod(t_ * ui.s(6.0f) * static_cast<float>(i), std::max(1.0f, ww - win.w + 1.0f));
                        r.drawTexture(*tex, nullptr, {win.x - drift, win.bottom() - hh, ww, hh}, tint);
                    }
                    r.popClip();
                    if (auto fr = g_.app.resources().texture("ui/reveal/frame.png", false)) {
                        const float bs = std::min(1.0f, std::min(win.w, win.h) / 120.0f);
                        r.drawNineSlice(*fr, {0, 0, static_cast<float>(fr->width()), static_cast<float>(fr->height())}, 40.0f,
                                        win.expanded(ui.s(18) * bs), ui.s(0.45f) * bs, Color::white().withAlphaF(fadeOut));
                    }
                }
            }
            if (t_ < kBurst + 0.25f) art.flat({0, 0, W, H}, 0.0f, Color::white().withAlphaF(0.8f * (1.0f - (t_ - kBurst) / 0.25f)));
        }
        // The words on their plate, measured to the screen's width.
        if (t_ > kBurst + 0.45f) {
            const float a = std::min(1.0f, (t_ - kBurst - 0.45f) / 0.4f) * fadeOut;
            const float plateW = std::min(W - ui.s(40), ui.s(560)), room = plateW - ui.s(56);
            const float kf = ui.fitFont(it.kicker, FontFace::Bold, 20, room, 0.5f);
            const float nf = ui.fitFont(it.name, FontFace::Title, 46, room, 0.4f);
            const float gap = ui.s(8), pad = ui.s(18);
            const Rect plate{W * 0.5f - plateW * 0.5f, c.y + size * (it.planet ? 0.62f : 0.6f) + ui.s(18), plateW,
                             pad * 2 + ui.s(kf) + gap + ui.s(nf)};
            if (auto pl = g_.app.resources().texture("ui/reveal/plate.png", false))
                r.drawNineSlice(*pl, {0, 0, static_cast<float>(pl->width()), static_cast<float>(pl->height())}, 36.0f, plate,
                                ui.s(0.5f), Color::white().withAlphaF(a));
            float ty = plate.y + pad + ui.s(kf) * 0.5f;
            ui.label(ui.elide(it.kicker, FontFace::Bold, kf, room), {W * 0.5f, ty}, kf, glow.withAlphaF(a), Align::Center, FontFace::Bold, VAlign::Middle);
            ty += ui.s(kf) * 0.5f + gap + ui.s(nf) * 0.5f;
            i18n::Verbatim verbatim;  // a name, already in the player's language
            ui.label(ui.elide(it.name, FontFace::Title, nf, room), {W * 0.5f, ty}, nf, Color{255, 226, 150, 255}.withAlphaF(a), Align::Center,
                     FontFace::Title, VAlign::Middle);
        }
        if (items_.size() > 1) {  // « 1 / 3 » in a corner
            i18n::Verbatim verbatim;
            ui.label(std::to_string(index_ + 1) + " / " + std::to_string(items_.size()), {W - ui.s(24), ui.s(24)}, 16,
                     ui.theme().textDim, Align::Right, FontFace::Bold, VAlign::Top);
        }
        InputManager& in = g_.app.input();
        const bool skipAll = ui.backPressed();
        const bool next = t_ >= kLength || (t_ >= kSkippable && (in.menuPressed(Action::MenuConfirm) || in.mousePressed(SDL_BUTTON_LEFT)));
        ui.end();
        if (skipAll) return finish();
        if (next) {
            if (++index_ >= items_.size()) return finish();
            begin();
        }
    }

private:
    void begin() {
        t_ = 0.0f;
        g_.uiSound("story_sing", 0.5f);
    }
    void finish() { g_.app.popScene(); }

    GameServices& g_;
    std::vector<UnlockReveal> items_;
    size_t index_ = 0;
    float t_ = 0.0f;
};

}  // namespace

std::unique_ptr<Scene> makeUnlockReveal(GameServices& g, std::vector<UnlockReveal> items) {
    return std::make_unique<UnlockRevealScene>(g, std::move(items));
}

}  // namespace cosmic
