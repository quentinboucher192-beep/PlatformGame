// Horlogerie (simulation 23): the level editor's « Aperçu du cycle » — a time cursor (play / pause, back, forward, a
// slider; keyboard, gamepad and mouse) that shows where every clockwork mechanism of the level will be at a moment of
// its cycle, and the library's categories (« Horlogerie » among them).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

#include "editors/level_editor/LevelEditorScene.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "game/gameplay/LevelZones.h"
#include "game/gameplay/entities/ClockworkEntities.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {
const char* const kCycleButtons[5] = {"-1 s", "-0,1 s", "Lecture", "+0,1 s", "+1 s"};
}

const std::vector<std::string>& LevelEditorScene::libraryCategoryLabels() {
    static const std::vector<std::string> v = {"Plateformes", "Terrain", "Pièges", "Jeu", "Zones", "Ennemis", "Décors", "Horlogerie", "Favoris"};
    return v;
}

std::vector<Rect> LevelEditorScene::libraryCategoryRects(UIContext& ui, const Rect& r, float* listTop) {
    // Three rows of three: wide enough for each label at its size in both languages.
    const float gap = ui.s(6), ch = ui.s(32);
    const float cw = (r.w - 2.0f * gap) / 3.0f;
    std::vector<Rect> out;
    for (int i = 0; i < 9; ++i) out.push_back({r.x + (i % 3) * (cw + gap), r.y + (i / 3) * (ch + ui.s(5)), cw, ch});
    if (listTop) *listTop = r.y + 3.0f * ch + 2.0f * ui.s(5) + ui.s(8);
    return out;
}

LevelEditorScene::CyclePanelLayout LevelEditorScene::cyclePanelLayout(UIContext& ui, const Rect& vp, const Rect& avoid, bool open, bool playing) {
    CyclePanelLayout L;
    const float m = ui.s(14), pad = ui.s(10), bh = ui.s(36);
    L.buttonSize = 15.0f;
    if (!open) {
        const std::string t = "Aperçu du cycle";
        const float w = ui.text().measure(t, FontFace::Bold, ui.s(L.buttonSize)).x + ui.s(32);
        L.panel = {vp.x + m, vp.bottom() - m - ui.s(40), w, ui.s(40)};
        L.close = L.panel;
        if (avoid.w > 0.0f && L.panel.intersects(avoid)) L.panel.y = L.close.y = avoid.y - ui.s(10) - L.panel.h;
        return L;
    }
    const float h = pad * 3.0f + ui.s(26) + bh;
    float w = std::min(ui.s(820), vp.w - 2.0f * m);
    Rect panel{vp.x + m, vp.bottom() - m - h, w, h};
    if (avoid.w > 0.0f && panel.intersects(avoid)) {
        // Beside the map when there is room for the controls, else above it.
        const float room = avoid.x - ui.s(10) - panel.x;
        if (room >= ui.s(560)) panel.w = room;
        else panel.y = avoid.y - ui.s(10) - panel.h;
    }
    L.panel = panel;
    // First row: the title, the time, « Fermer ».
    const float ry = panel.y + pad, rh = ui.s(26);
    const std::string closeText = "Fermer";
    const float closeW = ui.text().measure(closeText, FontFace::Bold, ui.s(L.buttonSize)).x + ui.s(24);
    L.close = {panel.right() - pad - closeW, ry, closeW, rh};
    const float timeW = ui.text().measure("888,8 s / 888,8 s", FontFace::Body, ui.s(L.buttonSize)).x + ui.s(8);
    L.time = {L.close.x - ui.s(10) - timeW, ry, timeW, rh};
    L.title = {panel.x + pad, ry, std::max(0.0f, L.time.x - ui.s(10) - panel.x - pad), rh};
    L.titleSize = ui.fitFont("Aperçu du cycle", FontFace::Bold, 16, L.title.w);
    // Second row: the five buttons (each as wide as its widest label), then the slider.
    const float by = ry + rh + pad;
    float x = panel.x + pad;
    Rect* cells[5] = {&L.back1, &L.back, &L.play, &L.fwd, &L.fwd1};
    for (int i = 0; i < 5; ++i) {
        float tw = ui.text().measure(kCycleButtons[i], FontFace::Bold, ui.s(L.buttonSize)).x;
        if (i == 2) tw = std::max(tw, ui.text().measure("Pause", FontFace::Bold, ui.s(L.buttonSize)).x);
        const float bw = tw + ui.s(22);
        *cells[i] = {x, by, bw, bh};
        x += bw + ui.s(6);
    }
    (void)playing;
    L.slider = {x + ui.s(4), by, std::max(0.0f, panel.right() - pad - x - ui.s(4)), bh};
    return L;
}

bool LevelEditorScene::levelHasClockwork() const {
    for (const auto& o : level_.objects)
        if (LevelZones::clockwork(o.type)) return true;
    return false;
}

void LevelEditorScene::setCycleOpen(bool open) {
    if (open == cycleOpen_) return;
    cycleOpen_ = open;
    cyclePlay_ = false;
    if (open) {
        applyCyclePreview();
    } else {
        cycleTime_ = 0.0f;
        previewDirty_ = true;  // the preview as the level places everything
    }
}

void LevelEditorScene::stepCycle(float seconds) {
    if (!cycleOpen_) return;
    cycleTime_ = std::clamp(cycleTime_ + seconds, 0.0f, cycleSpan_);
    applyCyclePreview();
}

void LevelEditorScene::applyCyclePreview() {
    if (!world_) return;
    // The longest cycle of the level spans the slider (10 s at least, 2 min at most).
    float span = 10.0f;
    std::map<std::string, const WindingKeyEntity*> drivenBy;
    for (auto& e : world_->entities()) {
        auto* c = dynamic_cast<ClockworkEntity*>(e.get());
        if (!c) continue;
        span = std::max(span, std::min(120.0f, c->cycleLength() * 2.0f));
        if (auto* k = dynamic_cast<const WindingKeyEntity*>(c))
            for (const std::string& t : k->targets()) drivenBy[clockIdOf(t)] = k;
    }
    cycleSpan_ = std::ceil(span);
    cycleTime_ = std::clamp(cycleTime_, 0.0f, cycleSpan_);
    for (auto& e : world_->entities()) {
        auto* c = dynamic_cast<ClockworkEntity*>(e.get());
        if (!c) continue;
        float t = cycleTime_;
        // What a key drives runs at the pace of its spring, the key struck at the start: ∫ drive.
        if (auto it = drivenBy.find(c->id()); it != drivenBy.end()) {
            const float D = it->second->duration(), ramp = std::min(it->second->rampTime(), D);
            const float full = D - ramp;
            if (t > full) {
                const float u = std::min(t, D);
                t = full + (ramp > 0.0f ? ramp * 0.5f - (D - u) * (D - u) / (2.0f * ramp) : 0.0f);
            }
        }
        c->preview(*world_, t);
    }
}

void LevelEditorScene::updateCycle(float dt) {
    if (!cycleOpen_) return;
    if (!levelHasClockwork()) {
        setCycleOpen(false);
        return;
    }
    if (cyclePlay_) {
        cycleTime_ += dt;
        if (cycleTime_ > cycleSpan_) cycleTime_ = 0.0f;  // round again
    }
    applyCyclePreview();
}

void LevelEditorScene::drawCyclePanel(const Rect& vp) {
    cycleRect_ = {};
    if (!levelHasClockwork() || chatRect_.w > 0.0f) return;
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const Rect avoid = minimapOn_ && minimapRect_.w > 0.0f ? Rect{minimapRect_.x, minimapRect_.y - ui.s(20), minimapRect_.w, minimapRect_.h + ui.s(20)} : Rect{};
    const CyclePanelLayout L = cyclePanelLayout(ui, vp, avoid, cycleOpen_, cyclePlay_);
    cycleRect_ = L.panel;
    ui.pushId("cycle");
    UIContext::ButtonStyle st;
    st.small = true;
    st.fontSize = L.buttonSize;
    if (!cycleOpen_) {
        if (ui.button("open", L.panel, "Aperçu du cycle", st)) setCycleOpen(true);
        ui.popId();
        return;
    }
    art.panel(L.panel, ui.s(10), {8, 12, 26, 235});
    art.rim(L.panel, ui.s(10), {226, 178, 74, 200}, 1.5f);
    ui.label("Aperçu du cycle", {L.title.x, L.title.center().y}, L.titleSize, {251, 224, 138, 255}, Align::Left, FontFace::Bold, VAlign::Middle);
    char tl[48];
    std::snprintf(tl, sizeof tl, "%.1f s / %.0f s", cycleTime_, cycleSpan_);
    std::string ts = tl;
    if (i18n::language() == Language::French)
        for (char& c : ts)
            if (c == '.') c = ',';
    {
        i18n::Verbatim numbers;  // a time, written in the language's own way just above
        ui.label(ts, {L.time.right(), L.time.center().y}, L.buttonSize, ui.theme().text, Align::Right, FontFace::Body, VAlign::Middle);
    }
    if (ui.button("close", L.close, "Fermer", st)) {
        setCycleOpen(false);
        ui.popId();
        return;
    }
    if (ui.button("b1", L.back1, kCycleButtons[0], st)) stepCycle(-1.0f);
    if (ui.button("b", L.back, kCycleButtons[1], st)) stepCycle(-0.1f);
    UIContext::ButtonStyle ps = st;
    ps.primary = true;
    if (ui.button("play", L.play, cyclePlay_ ? "Pause" : "Lecture", ps)) cyclePlay_ = !cyclePlay_;
    if (ui.button("f", L.fwd, kCycleButtons[3], st)) stepCycle(0.1f);
    if (ui.button("f1", L.fwd1, kCycleButtons[4], st)) stepCycle(1.0f);
    float t = cycleTime_;
    // Its value is the panel's own time (written the language's way, above): the slider shows none.
    if (ui.slider("time", L.slider, "Temps", t, 0.0f, cycleSpan_, 0.1f, "")) {
        cycleTime_ = t;
        cyclePlay_ = false;
        applyCyclePreview();
    }
    ui.popId();
}

}  // namespace cosmic
