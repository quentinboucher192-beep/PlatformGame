#include "ui/screens/LoadingScreen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/I18n.h"
#include "engine/core/Log.h"
#include "engine/core/Tasks.h"
#include "engine/rendering/Renderer.h"
#include "engine/rendering/Text.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/GameRenderer.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

// ------------------------------------------------------------------ the job

struct BackgroundLoad::Progress::State {
    std::atomic<float> fraction{0.0f};
    std::atomic<bool> cancel{false};
    std::atomic<bool> done{false};
    std::atomic<bool> outOfMemory{false};  // even the error's text could not be made
    mutable std::mutex m;  // step, error
    std::string step, error;
    float from = 0.0f, to = 1.0f;  // the worker's only
};

void BackgroundLoad::Progress::step(const std::string& label, float from, float to) {
    {
        std::lock_guard<std::mutex> lock(s_.m);
        s_.step = label;
    }
    s_.from = std::clamp(from, 0.0f, 1.0f);
    s_.to = std::clamp(std::max(from, to), 0.0f, 1.0f);
    within(0.0f);
}

void BackgroundLoad::Progress::within(float f) {
    // Never backwards: the bar only grows.
    const float v = s_.from + (s_.to - s_.from) * std::clamp(f, 0.0f, 1.0f);
    float now = s_.fraction.load();
    while (v > now && !s_.fraction.compare_exchange_weak(now, v)) {
    }
}

bool BackgroundLoad::Progress::cancelled() const { return s_.cancel.load(); }

BackgroundLoad::BackgroundLoad() = default;

BackgroundLoad::~BackgroundLoad() { cancel(); }

void BackgroundLoad::start(Work work) {
    cancel();
    state_ = std::make_shared<Progress::State>();
    ended_ = false;
    notStarted_ = false;
    auto body = [s = state_, work = std::move(work)]() noexcept {
        std::string err;
        // Every failure, even out of memory while its text is made, ends as an error: never an exception that
        // leaves the thread (the whole game ended), never a loading that looks done.
        try {
            Progress p(*s);
            try {
                err = work(p);
            } catch (const std::exception& e) {
                err = std::string("Erreur pendant le chargement : ") + e.what();
            } catch (...) {
                err = "Erreur pendant le chargement.";
            }
            if (err.empty() && s->cancel.load()) err = "Chargement annulé.";
        } catch (...) {
            err.clear();
            s->outOfMemory.store(true);
            task::noteFailureQuietly(__FILE__, __LINE__);
        }
        if (err.empty() && !s->outOfMemory.load()) s->fraction.store(std::max(s->fraction.load(), s->to));
        {
            std::lock_guard<std::mutex> lock(s->m);
            s->error = std::move(err);
        }
        s->done.store(true);
    };
    try {
        thread_ = std::thread(std::move(body));
    } catch (const std::exception& e) {  // no thread to be had: the loading fails, told as such
        Log::warn("Chargement impossible : {}", e.what());
        state_->outOfMemory.store(true);
        state_->done.store(true);
        notStarted_ = true;
    }
}

bool BackgroundLoad::running() const { return thread_.joinable() && !ended_; }

bool BackgroundLoad::poll() {
    if (notStarted_) {
        notStarted_ = false;
        ended_ = true;
        return true;
    }
    if (!thread_.joinable() || !state_ || !state_->done.load()) return false;
    thread_.join();  // what the worker built is the main thread's from here on
    ended_ = true;
    return true;
}

bool BackgroundLoad::failed() const { return ended_ && !error().empty(); }

std::string BackgroundLoad::error() const {
    if (!state_) return {};
    std::lock_guard<std::mutex> lock(state_->m);
    if (state_->error.empty() && state_->outOfMemory.load()) return "Erreur pendant le chargement : mémoire insuffisante.";
    return state_->error;
}

float BackgroundLoad::fraction() const { return state_ ? state_->fraction.load() : 0.0f; }

std::string BackgroundLoad::step() const {
    if (!state_) return {};
    std::lock_guard<std::mutex> lock(state_->m);
    return state_->step;
}

void BackgroundLoad::cancel() {
    if (state_) state_->cancel.store(true);
    if (thread_.joinable()) {
        thread_.join();
        ended_ = true;
    }
}

// ------------------------------------------------------------------ the main thread's part

void LoadingFinish::begin(ResourceManager& res, const GameRenderer* renderer) {
    total_ = res.deferredCount() + (renderer ? renderer->terrain().pendingChunks() : 0);
    done_ = 0.0f;
}

bool LoadingFinish::step(ResourceManager& res, Renderer& r, GameRenderer* renderer, double texturesMs, double terrainMs) {
    const size_t textures = res.finishDeferred(texturesMs);
    size_t chunks = renderer ? renderer->terrain().pendingChunks() : 0;
    // The terrain once its textures have their pixels (its chunks are drawn with them).
    if (textures == 0 && chunks > 0) chunks = renderer->bakeTerrain(r, terrainMs);
    const size_t left = textures + chunks;
    total_ = std::max(total_, left);
    done_ = std::max(done_, total_ ? 1.0f - static_cast<float>(left) / static_cast<float>(total_) : 1.0f);
    return left == 0;
}

// ------------------------------------------------------------------ the screen

namespace {

LoadingPieces gPieces;

/// Never below 11.5 pixels (small windows): below, the font loses its spaces.
float fz(const UIContext& ui, float size) { return std::max(size, 11.5f / ui.s(1.0f)); }

}  // namespace

const LoadingPieces& loadingScreenPieces() { return gPieces; }

std::string loadingMoment(double seconds) {
    const long tenths = std::lround(std::max(0.0, seconds) * 10.0);
    const long m = tenths / 600, s = (tenths / 10) % 60, d = tenths % 10;
    char buf[32];
    std::snprintf(buf, sizeof buf, "%ld:%02ld,%ld", m, s, d);
    return buf;
}

bool drawLoadingScreen(UIContext& ui, const LoadingView& v, const std::string& id) {
    HudArt art(ui.r(), ui.app().resources());
    const UITheme& th = ui.theme();
    const uint64_t frames = gPieces.frames + 1;
    gPieces = LoadingPieces{};
    gPieces.frames = frames;
    gPieces.fraction = std::clamp(v.fraction, 0.0f, 1.0f);
    gPieces.step = v.step;
    gPieces.error = v.error;
    art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, Color{6, 9, 20, 255});

    const float margin = std::max(16.0f, ui.s(28));
    const float panelW = std::max(ui.s(200), std::min(ui.screenW() - 2.0f * margin, ui.s(760)));
    const float pad = std::clamp(ui.s(34), 14.0f, panelW * 0.08f);
    const float inner = panelW - 2.0f * pad;
    const bool failed = !v.error.empty();

    // Everything measured first, placed one after the other.
    const float titleSize = ui.fitFont(v.title, FontFace::Title, 30, inner);
    const std::string title = ui.elide(v.title, FontFace::Title, titleSize, inner);  // never wider than its panel
    const Vec2 titleSz = ui.text().measure(title, FontFace::Title, ui.s(titleSize));
    const float detailSize = fz(ui, 16);
    std::string detail;
    Vec2 detailSz{0, 0};
    if (!v.detail.empty()) {
        if (v.detailVerbatim) {
            i18n::Verbatim words;
            detail = ui.elide(v.detail, FontFace::Body, detailSize, inner);
            detailSz = ui.text().measure(detail, FontFace::Body, ui.s(detailSize));
        } else {
            detail = ui.elide(v.detail, FontFace::Body, detailSize, inner);
            detailSz = ui.text().measure(detail, FontFace::Body, ui.s(detailSize));
        }
    }
    const float barH = std::max(8.0f, ui.s(16));
    const float lineSize = fz(ui, 17);
    const int percent = std::clamp(static_cast<int>(std::floor(v.fraction * 100.0f)), 0, 100);
    const std::string pct = std::to_string(percent) + " %";
    const Vec2 pctSz = ui.text().measure(pct, FontFace::Bold, ui.s(lineSize));
    const float gap = ui.s(14);
    const std::string step = ui.elide(v.step, FontFace::Body, lineSize, std::max(0.0f, inner - pctSz.x - gap));
    const Vec2 stepSz = step.empty() ? Vec2{0, 0} : ui.text().measure(step, FontFace::Body, ui.s(lineSize));
    const float errSize = fz(ui, 18);
    const Vec2 errSz = failed ? ui.text().measureWrapped(v.error, FontFace::Body, ui.s(errSize), inner) : Vec2{0, 0};
    const std::string button = failed ? "Retour" : "Annuler";
    const float btnSize = fz(ui, 20);
    const float btnH = std::max(ui.s(48), ui.text().measure(button, FontFace::Bold, ui.s(btnSize)).y + ui.s(16));
    const float btnW = std::min(inner, std::max(ui.s(220), ui.text().measure(button, FontFace::Bold, ui.s(btnSize)).x + ui.s(64)));

    float h = pad + titleSz.y;
    if (!detail.empty()) h += ui.s(8) + detailSz.y;
    h += ui.s(26);
    if (failed) h += errSz.y;
    else h += barH + ui.s(12) + std::max(pctSz.y, stepSz.y);
    h += ui.s(30) + btnH + pad;
    const Rect panel{(ui.screenW() - panelW) * 0.5f, std::max(margin * 0.5f, (ui.screenH() - h) * 0.5f), panelW, h};
    ui.panel(panel, true, 16);
    gPieces.frame = panel;

    const float x = panel.x + pad;
    float y = panel.y + pad;
    ui.label(title, {panel.center().x, y}, titleSize, th.text, Align::Center, FontFace::Title, VAlign::Top);
    gPieces.items.push_back({"title", {panel.center().x - titleSz.x * 0.5f, y, titleSz.x, titleSz.y}});
    y += titleSz.y;
    if (!detail.empty()) {
        y += ui.s(8);
        if (v.detailVerbatim) {
            i18n::Verbatim words;
            ui.label(detail, {panel.center().x, y}, detailSize, th.textDim, Align::Center, FontFace::Body, VAlign::Top);
        } else {
            ui.label(detail, {panel.center().x, y}, detailSize, th.textDim, Align::Center, FontFace::Body, VAlign::Top);
        }
        gPieces.items.push_back({"detail", {panel.center().x - detailSz.x * 0.5f, y, detailSz.x, detailSz.y}});
        y += detailSz.y;
    }
    y += ui.s(26);
    if (failed) {
        ui.labelWrapped(v.error, {x, y}, inner, errSize, th.danger);
        gPieces.items.push_back({"error", {x, y, std::min(inner, errSz.x), errSz.y}});
        y += errSz.y;
    } else {
        // The bar: what is done of the whole loading (the steps and the steps simulated).
        const Rect bar{x, y, inner, barH};
        art.panel(bar, barH * 0.5f, Color{4, 7, 18, 255});
        art.rim(bar, barH * 0.5f, th.border, std::max(1.0f, ui.s(1.2f)));
        const float k = std::clamp(v.fraction, 0.0f, 1.0f);
        if (k > 0.0f) art.panel({bar.x, bar.y, std::max(barH, bar.w * k), bar.h}, barH * 0.5f, th.accent);
        gPieces.items.push_back({"bar", bar});
        y += barH + ui.s(12);
        // Under it: the step under way on the left, the percentage on the right.
        const float lineH = std::max(pctSz.y, stepSz.y);
        if (!step.empty()) {
            ui.label(step, {x, y + lineH * 0.5f}, lineSize, th.textDim, Align::Left, FontFace::Body, VAlign::Middle);
            gPieces.items.push_back({"step", {x, y + (lineH - stepSz.y) * 0.5f, stepSz.x, stepSz.y}});
        }
        ui.label(pct, {x + inner, y + lineH * 0.5f}, lineSize, th.text, Align::Right, FontFace::Bold, VAlign::Middle);
        gPieces.items.push_back({"percent", {x + inner - pctSz.x, y + (lineH - pctSz.y) * 0.5f, pctSz.x, pctSz.y}});
        y += lineH;
    }
    y += ui.s(30);
    const Rect btn{panel.center().x - btnW * 0.5f, y, btnW, btnH};
    ui.pushId(id);
    ui.setFocus("cancel");  // the screen's only control: Entrée / A press it
    UIContext::ButtonStyle st;
    st.fontSize = ui.fitFont(button, FontFace::Bold, btnSize, btnW - ui.s(24));
    const bool pressed = ui.button("cancel", btn, button, st);
    ui.popId();
    gPieces.items.push_back({"button", btn});
    return pressed || ui.backPressed();
}

}  // namespace cosmic
