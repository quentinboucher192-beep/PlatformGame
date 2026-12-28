#include "ui/screens/ArenaTransition.h"

#include <algorithm>
#include <cmath>

#include "engine/animation/Animation.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/ArenaStyles.h"

namespace cosmic {

std::string ArenaTransition::sheetOf(int style) {
    if (style < 0 || style >= kRaidArenaStyles) return {};
    return std::string("animations/arena_entry_") + arenaStyleBoss(style) + ".json";
}

std::pair<const char*, int> ArenaTransition::frameAt(float t, int closeCount, int openCount) {
    if (t < kClose) {
        const int n = std::max(1, closeCount);
        return {"close", std::clamp(static_cast<int>(std::floor(std::max(0.0f, t) / kClose * static_cast<float>(n))), 0, n - 1)};
    }
    const int n = std::max(1, openCount);
    return {"open", std::clamp(static_cast<int>(std::floor((t - kClose) / kOpen * static_cast<float>(n))), 0, n - 1)};
}

void ArenaTransition::start(int style) {
    if (sheetOf(style).empty()) return;
    style_ = style;
    t_ = 0.0f;
}

void ArenaTransition::beginCapture(Renderer& r, bool on) {
    capturing_ = false;
    if (!on) return;
    if (!frame_ || frame_->stale() || frame_->width() != r.width() || frame_->height() != r.height()) frame_ = r.createTarget(r.width(), r.height(), true);
    if (!frame_) return;
    below_ = SDL_GetRenderTarget(r.sdl());
    r.setTarget(frame_);
    SDL_SetRenderDrawColor(r.sdl(), 0, 0, 0, 255);
    SDL_RenderClear(r.sdl());
    capturing_ = true;
}

void ArenaTransition::endCapture(Renderer& r) {
    if (!capturing_) return;
    capturing_ = false;
    SDL_SetRenderTarget(r.sdl(), below_);
    below_ = nullptr;
    captured_ = true;
    r.drawTexture(*frame_, nullptr, {0.0f, 0.0f, static_cast<float>(r.width()), static_cast<float>(r.height())});
}

void ArenaTransition::drawFrozen(Renderer& r) const {
    if (!frame_ || !captured_) return;
    r.drawTexture(*frame_, nullptr, {0.0f, 0.0f, static_cast<float>(r.width()), static_cast<float>(r.height())});
}

void ArenaTransition::draw(Renderer& r, ResourceManager& res) const {
    if (!active()) return;
    const std::string path = sheetOf(style_);
    AnimationSetPtr set = res.exists(path) ? res.animation(path) : nullptr;
    if (!set || set->texturePath.empty()) return;
    TexturePtr tex = res.texture(set->texturePath, false);  // smoothed: a full-screen image several times its size
    const AnimationClip* close = set->clip("close");
    const AnimationClip* open = set->clip("open");
    if (!tex || !close || !open) return;
    const auto [name, frame] = frameAt(t_, close->frameCount(), open->frameCount());
    const AnimationClip& c = std::string(name) == "close" ? *close : *open;
    const Rect src = set->frameRect(c, frame);
    // Covering the screen, centred (its own proportions kept).
    const float W = static_cast<float>(r.width()), H = static_cast<float>(r.height());
    const float k = std::max(W / std::max(1.0f, src.w), H / std::max(1.0f, src.h));
    const float w = src.w * k, h = src.h * k;
    r.drawTexture(*tex, &src, {(W - w) * 0.5f, (H - h) * 0.5f, w, h});
}

}  // namespace cosmic
