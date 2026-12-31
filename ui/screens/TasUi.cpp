#include "ui/screens/TasUi.h"

#include <algorithm>
#include <map>

#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/input/InputManager.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "game/ghost/GhostStore.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/Glyphs.h"
#include "ui/widgets/UIContext.h"

namespace cosmic::tasui {

void diamond(UIContext& ui, Vec2 c, float size, float line, float alpha) {
    // The frames « losange_plat » and « losange_bord » of ui/hud_parts.png (the rim 2.3 px of its 64 px frame).
    (void)line;
    const auto a = [&](uint8_t v) { return static_cast<uint8_t>(std::clamp(static_cast<float>(v) * alpha, 0.0f, 255.0f)); };
    HudArt art(ui.r(), ui.app().resources());
    art.sprite("losange_plat", c, size, kTas.withAlpha(a(56)));
    art.sprite("losange_bord", c, size, kTas.withAlpha(a(255)));
}

void drawGhost(Renderer& r, const Texture& tex, const Rect& src, const Rect& dst, bool flip, float alpha, float viewScale, float time) {
    if (src.h <= 0.0f || dst.h <= 0.0f || alpha <= 0.0f) return;
    const auto a = [&](float v) { return static_cast<uint8_t>(std::clamp(v * alpha, 0.0f, 255.0f)); };
    r.drawWorldGlow({dst.center().x, dst.center().y}, std::max(dst.w, dst.h) * 0.7f, kTas.withAlpha(a(55)));
    // The outline: the silhouette drawn around it, bright.
    const float o = 1.8f / std::max(0.25f, viewScale);
    const Vec2 offs[8] = {{-o, 0}, {o, 0}, {0, -o}, {0, o}, {-o, -o}, {o, -o}, {-o, o}, {o, o}};
    for (Vec2 d : offs) {
        Rect od = dst;
        od.x += d.x;
        od.y += d.y;
        r.drawWorldTexture(tex, &src, od, kTas.withAlpha(a(150)), BlendMode::Additive, flip);
    }
    // Barely filled: the body dark, a faint lime over it.
    r.drawWorldTexture(tex, &src, dst, Color{10, 16, 6, a(150)}, BlendMode::Alpha, flip);
    r.drawWorldTexture(tex, &src, dst, kTas.withAlpha(a(40)), BlendMode::Additive, flip);
    // Scan lines: one row of the frame in three, lit, running down it (masked by the frame itself).
    const float k = dst.h / src.h;
    const int phase = static_cast<int>(time * 12.0f) % 3;
    for (int row = phase; row < static_cast<int>(src.h); row += 3) {
        const Rect s1{src.x, src.y + static_cast<float>(row), src.w, 1.0f};
        const Rect d1{dst.x, dst.y + static_cast<float>(row) * k, dst.w, k};
        r.drawWorldTexture(tex, &s1, d1, kTas.withAlpha(a(185)), BlendMode::Additive, flip);
    }
}

float pill(UIContext& ui, const std::string& text, Vec2 leftMid, float size, bool draw) {
    HudArt art(ui.r(), ui.app().resources());
    const Vec2 ts = ui.text().measure(text, FontFace::Bold, ui.s(size));
    const float padX = ui.s(size * 0.75f);
    const Rect p{leftMid.x, leftMid.y - (ts.y + ui.s(size * 0.5f)) * 0.5f, ts.x + 2 * padX, ts.y + ui.s(size * 0.5f)};
    if (draw) {
        art.panel(p, p.h * 0.5f, kTasDeep);
        art.rim(p, p.h * 0.5f, kTasLine, std::max(1.0f, ui.s(1.2f)));
        ui.label(text, {p.x + padX, leftMid.y}, size, kTas, Align::Left, FontFace::Bold, VAlign::Middle);
    }
    return p.w;
}

float keyHint(UIContext& ui, const std::string& key, SDL_GamepadButton pad, const std::string& text, Vec2 leftMid, float height, float fontSize, bool draw) {
    const bool onPad = Glyphs::showsPad(ui);
    float w = 0.0f;
    if (onPad) {
        w = height;
        if (draw) Glyphs::drawPadButton(ui, PadBinding::button(pad), leftMid, height);
    } else {
        const float kw = ui.text().measure(key, FontFace::Bold, height * 0.55f).x;
        w = std::max(height, kw + height * 0.6f);
        if (draw) Glyphs::drawKeycap(ui, key, leftMid, height);
    }
    w += ui.s(8);
    const float tw = ui.text().measure(text, FontFace::Body, ui.s(fontSize)).x;
    if (draw) ui.label(text, {leftMid.x + w, leftMid.y}, fontSize, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
    return w + tw;
}

Pieces& pieces(const std::string& screen) {
    static std::map<std::string, Pieces> all;
    return all[screen];
}

std::string categoryName(RunCategory c) { return categoryLabel(c); }

std::string categoryShortRule(RunCategory c) {
    switch (c) {
        case RunCategory::AnyPercent: return "terminer le plus vite possible";
        case RunCategory::HundredPercent: return "tous les éclats et reliques";
        case RunCategory::NoDeath: return "terminer sans mourir";
        case RunCategory::NoDamage: return "terminer sans subir de dégât";
    }
    return {};
}

bool openSheet(GameServices& g, const std::string& levelId, RunCategory c, std::function<void(RunCategory)> onRace) {
    tas::TasCatalog& cat = tas::catalog();
    RunCategory pick = c;
    if (!cat.tasFor(g, levelId, pick)) {
        bool found = false;
        for (RunCategory k : kAllCategories)
            if (cat.tasFor(g, levelId, k)) {
                pick = k;
                found = true;
                break;
            }
        if (!found) return false;
    }
    SheetRequest req;
    req.levelId = levelId;
    req.category = pick;
    req.onRace = std::move(onRace);
    g.app.pushScene(makeSheet(g, std::move(req)));
    return true;
}

bool watch(GameServices& g, const tas::TasRun& t, double at) {
    // 2.126: read (exact, of this level version and simulation only) by the viewer's loading, off the main thread.
    const fs::path root = tas::catalog().root();
    std::error_code ec;
    if (!fs::is_regular_file(tasReplayPath(t, root), ec)) return false;
    g.app.pushScene(makeTasReplayViewer(g, t, root, at));
    return true;
}

void race(GameServices& g, const std::string& levelId, RunCategory c) {
    GhostSetupRequest req;
    req.tasCategory = categoryId(c);
    g.app.pushScene(makeGhostSetup(g, levelId, std::move(req)));
}

bool watchSegment(GameServices& g, const tas::TasRun& t, const std::string& from, const std::string& to, const std::string& name) {
    const int64_t a = t.at(from), b = to.empty() ? t.timeMs : t.at(to);
    if (a < 0 || b <= a) return false;
    MontageSegment m;
    m.from = from;
    m.to = to;
    m.duration = static_cast<float>(b - a) / 1000.0f;
    m.date = t.computedAt;
    m.file = Paths::toUtf8(t.replayFile);
    m.start = static_cast<float>(a) / 1000.0f;
    m.end = static_cast<float>(b) / 1000.0f;
    SobMontageRequest req;
    req.levelId = t.levelId;
    req.levelHash = t.levelHash;
    if (const LevelEntry* e = g.content.level(t.levelId)) req.levelName = e->name;
    req.plan.segments = {m};
    req.plan.total = m.duration;
    req.plan.withReplay = 1;
    req.names = {name};
    req.tas = true;
    g.app.pushScene(makeSobMontage(g, std::move(req)));
    return true;
}

}  // namespace cosmic::tasui
