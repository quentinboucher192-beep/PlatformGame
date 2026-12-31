#include "ui/screens/TutorialScenes.h"

#include <algorithm>
#include <cmath>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/animation/Animation.h"
#include "engine/core/Easing.h"
#include "engine/core/Log.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/outremonde/Outremonde.h"
#include "game/powers/PowerKeys.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/MenuBackground.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/Glyphs.h"

namespace cosmic {

namespace {

// The tutorial's soft palette (the validated mock-up): a cream card, ink text, mint and pink.
constexpr Color kCream{255, 248, 239, 255};
constexpr Color kInk{42, 33, 80, 255};
constexpr Color kInkDim{98, 84, 140, 255};  // 6.2:1 on the cream
constexpr Color kMint{143, 243, 234, 255};
constexpr Color kPink{255, 179, 217, 255};
constexpr Color kGold{255, 210, 122, 255};
constexpr Color kLilac{239, 232, 255, 255};
constexpr Color kGrass{127, 211, 139, 255};

/// A font size in pixels: `base` at the reference 1920×1080, never under `least` pixels.
float px(UIContext& ui, float base, float least = 12.0f) { return std::max(ui.s(base), least); }

/// A button of the tutorial's cards: drawn by hand (cream world), focus, mouse, keyboard and
/// gamepad through UIContext::hotspot. `ready` false: shown, not yet answering.
bool softButton(UIContext& ui, const std::string& name, const Rect& r, const std::string& text, float textPx, bool primary, bool ready = true,
                bool danger = false, Action glyph = Action::Count, float glyphH = 0.0f) {
    HudArt art(ui.r(), ui.app().resources());
    bool hovered = false;
    const bool hit = ui.hotspot(name, r, &hovered) && ready;
    const bool focus = ui.focused(name);
    const float rad = std::min(r.h * 0.3f, ui.s(18));
    if (focus) art.panel(r.expanded(ui.s(5)), rad + ui.s(5), kPink.withAlphaF(0.85f));
    Color fill = danger ? Color{255, 208, 216, 255} : primary ? kMint : kLilac;
    if (!ready) fill = fill.withAlphaF(0.55f);
    art.panel(r, rad, fill);
    art.rim(r, rad, kInk, std::max(1.5f, ui.s(focus || hovered ? 4.0f : 3.0f)));
    const float gw = glyph != Action::Count ? Glyphs::measureAction(ui, glyph, glyphH) : 0.0f;
    const float gap = gw > 0.0f ? ui.s(14) : 0.0f;
    const float room = r.w - ui.s(28) - gw - gap;
    const float fs = ui.fitFont(text, FontFace::Bold, textPx / ui.scale(), room, 0.6f);
    const float tw = std::min(room, ui.text().measure(text, FontFace::Bold, ui.s(fs)).x);
    const float x0 = r.center().x - (tw + gap + gw) * 0.5f;
    ui.label(ui.elide(text, FontFace::Bold, fs, room), {x0, r.center().y}, fs, kInk.withAlphaF(ready ? 1.0f : 0.6f), Align::Left, FontFace::Bold,
             VAlign::Middle);
    if (gw > 0.0f) Glyphs::drawAction(ui, glyph, {x0 + tw + gap, r.center().y}, glyphH);
    return hit;
}

/// A sprite of the previews (its own animator, clip changed only when asked).
struct Sprite {
    AnimationSetPtr set;
    Animator anim;
    std::string clip;
    void load(ResourceManager& res, const std::string& path, const std::string& c) {
        set = res.animation(path);
        if (set) anim.setSet(set);
        play(c);
    }
    void play(const std::string& c) {
        if (!set || c == clip || !anim.has(c)) return;
        clip = c;
        anim.play(c, true);
    }
    void draw(Renderer& r, Vec2 feet, float scale, bool flip = false, Color tint = Color::white()) const {
        if (!set || !set->texture) return;
        Rect src = anim.sourceRect();
        Rect dst = anim.destRect(feet, flip, scale);
        r.drawTexture(*set->texture, &src, dst, tint, BlendMode::Alpha, flip, false);
    }
};

ResourceManager* g_tutorialRes = nullptr;  // lot D of the textures (setTutorialResources)

float pingPong(float t) {
    float f = t - std::floor(t);
    return f < 0.5f ? f * 2.0f : 2.0f - f * 2.0f;
}

}  // namespace

bool sheetFrame(const char* anim, const char* clip, bool soft, std::shared_ptr<Texture>& tex, Rect& src, float time) {
    if (!g_tutorialRes) return false;
    const AnimationSetPtr set = g_tutorialRes->animation(anim);
    const AnimationClip* c = set ? set->clip(clip) : nullptr;
    if (!c || c->frameCount() <= 0) return false;
    tex = soft && !set->texturePath.empty() ? g_tutorialRes->texture(set->texturePath, false) : set->texture;
    if (!tex) return false;
    int frame = 0;
    if (time > 0.0f && c->frameCount() > 1) {  // its loop at `time`
        float u = std::fmod(time, c->totalDuration());
        while (frame + 1 < c->frameCount() && u >= c->durations[static_cast<size_t>(frame)]) u -= c->durations[static_cast<size_t>(frame++)];
    }
    src = set->frameRect(*c, frame);
    return true;
}

// ====================================================================== Bip

void setTutorialResources(ResourceManager* res) { g_tutorialRes = res; }

void drawBip(Renderer& r, Vec2 c, float size, float time, float alpha) {
    const float s = size * 0.5f;
    c.y += std::sin(time * 3.0f) * s * 0.12f;
    r.drawGlow({c.x, c.y + s * 1.05f}, s * 0.9f, kMint.withAlphaF(0.45f * alpha));  // its little engine
    r.drawGlow(c, s * 2.2f, kMint.withAlphaF(0.22f * alpha));
    // The light of its antenna (1.4 of its half body above its centre), blinking.
    const float blink = 0.6f + 0.4f * std::sin(time * 5.0f);
    r.drawGlow({c.x, c.y - s * 1.4f}, s * 0.5f, kGold.withAlphaF(0.5f * blink * alpha));
    // Its drawing (ui/bip.png, smooth: its body 27 px of half width in its 96-px frame, centred), eyes shut every few seconds.
    const bool shut = std::fmod(time, 3.6f) > 3.45f;
    std::shared_ptr<Texture> tex;
    Rect src;
    if (alpha <= 0.0f || !sheetFrame("animations/bip.json", shut ? "bip_blink" : "bip", true, tex, src)) return;
    const float w = src.w * s / 27.0f, h = src.h * s / 27.0f;
    r.drawTexture(*tex, &src, {c.x - w * 0.5f, c.y - h * 0.5f, w, h}, Color::white().withAlphaF(alpha), BlendMode::Alpha);
}

void drawSleepZ(Renderer& r, Vec2 c, float s, Color col) {
    std::shared_ptr<Texture> tex;
    Rect src;
    if (col.a == 0 || s <= 0.0f || !sheetFrame("animations/object_fx.json", "sleep_z", true, tex, src)) return;
    const float side = src.w * s / 40.0f;  // the z is 40 px of its 64-px frame
    r.drawTexture(*tex, &src, {c.x - side * 0.5f, c.y - side * 0.5f, side, side}, col, BlendMode::Alpha);
}

// ====================================================================== card layout

float tutorialKeyRowWidth(UIContext& ui, const tutorial::KeyRow& row, const PowerKeyMap* keys, float labelPx, float glyphH, bool draw, Vec2 at) {
    const std::string label = row.label + " :";
    float x = at.x;
    const float lw = ui.text().measure(label, FontFace::Bold, labelPx).x;
    if (draw) ui.label(label, {x, at.y}, labelPx / ui.scale(), kInk, Align::Left, FontFace::Bold, VAlign::Middle);
    x += lw + ui.s(10);
    if (!row.power.empty()) {
        static const PowerKeyMap none;
        const ResolvedPowerKey* k = (keys ? keys : &none)->find(row.power);
        const ResolvedPowerKey empty;
        x += Glyphs::drawPowerKey(ui, k ? *k : empty, {x, at.y}, glyphH, draw);
    }
    for (size_t i = 0; i < row.actions.size(); ++i) {
        if (i > 0) {
            const char* sep = row.ensemble ? "+" : "/";  // pressed together, or either one
            const float sw = ui.text().measure(sep, FontFace::Body, labelPx).x;
            if (draw) ui.label(sep, {x + ui.s(6), at.y}, labelPx / ui.scale(), kInkDim, Align::Left, FontFace::Body, VAlign::Middle);
            x += sw + ui.s(12);
        }
        x += draw ? Glyphs::drawAction(ui, row.actions[i], {x, at.y}, glyphH) : Glyphs::measureAction(ui, row.actions[i], glyphH);
    }
    return x - at.x;
}

TutorialCardLayout layoutTutorialCard(UIContext& ui, const tutorial::Card& card, const std::string& kicker, const PowerKeyMap* keys) {
    TutorialCardLayout L;
    const float W = ui.screenW(), H = ui.screenH();
    const float pad = ui.s(40), gap = ui.s(24);
    const float panelW = std::min(W - ui.s(60), ui.s(1100));
    const float inner = panelW - 2.0f * pad;
    // Header: Bip, then the kicker (« BIP T'EXPLIQUE · 3 / 9 ») over the title.
    const float bip = ui.s(96);
    L.kickerPx = px(ui, 20);
    const float headRoom = inner - bip - ui.s(22);
    L.titlePx = ui.s(ui.fitFont(card.title, FontFace::Title, std::max(40.0f, 17.0f / ui.scale()), headRoom, 0.5f));
    const float kickerH = ui.text().measure(kicker, FontFace::Bold, L.kickerPx).y;
    const float titleH = ui.text().measure(card.title, FontFace::Title, L.titlePx).y;
    const float headH = std::max(bip, kickerH + ui.s(6) + titleH);
    // Body: the animated preview, the text at its right (the largest size that keeps it about as
    // tall as the preview).
    const float previewW = std::min(ui.s(360), inner * 0.4f), previewH = previewW * 0.6f;
    const float textRoom = inner - previewW - ui.s(30);
    float textH = 0.0f;
    for (float base : {27.0f, 25.0f, 23.0f, 21.0f, 19.0f}) {
        L.textPx = px(ui, base, 13.0f);
        textH = ui.text().measureWrapped(card.text, FontFace::Body, L.textPx, textRoom).y;
        if (textH <= previewH * 1.15f) break;
    }
    const float bodyH = std::max(previewH, textH);
    // Keys: each row « Sauter : [Espace] », side by side while they fit, else on the next line.
    L.keyPx = px(ui, 21);
    L.glyphH = std::max(ui.s(40), L.keyPx * 1.6f);
    const float keyLineH = L.glyphH + ui.s(10);
    std::vector<Vec2> keyPos;  // relative to the keys block
    float kx = 0.0f, ky = 0.0f;
    for (const auto& row : card.keys) {
        const float w = std::min(inner, tutorialKeyRowWidth(ui, row, keys, L.keyPx, L.glyphH));
        if (kx > 0.0f && kx + w > inner) {
            kx = 0.0f;
            ky += keyLineH;
        }
        keyPos.push_back({kx, ky});
        L.keys.push_back({0, 0, w, keyLineH - ui.s(10)});
        kx += w + ui.s(36);
    }
    const float keysH = card.keys.empty() ? 0.0f : ky + keyLineH - ui.s(10);
    // Footer: the note, then « Compris, je continue » and its key; side by side when they fit.
    L.notePx = px(ui, 19);
    L.buttonPx = px(ui, 26, 14.0f);
    const float glyphH = std::max(ui.s(36), L.buttonPx * 1.3f);
    L.buttonGlyphW = Glyphs::measureAction(ui, Action::MenuConfirm, glyphH);
    const float btnTextW = ui.text().measure(kTutorialContinue, FontFace::Bold, L.buttonPx).x;
    const float btnW = std::min(inner, btnTextW + ui.s(14) + L.buttonGlyphW + ui.s(56));
    const float btnH = std::max(ui.s(76), glyphH + ui.s(20));
    const float noteW = ui.text().measure(kTutorialPauseNote, FontFace::Body, L.notePx).x;
    const bool side = noteW + ui.s(24) + btnW <= inner;
    const float noteH = side ? ui.text().measure(kTutorialPauseNote, FontFace::Body, L.notePx).y
                             : ui.text().measureWrapped(kTutorialPauseNote, FontFace::Body, L.notePx, inner).y;
    const float footH = side ? btnH : noteH + ui.s(14) + btnH;
    const float panelH = pad + headH + gap + bodyH + (keysH > 0.0f ? gap + keysH : 0.0f) + gap + footH + pad;
    L.panel = {(W - panelW) * 0.5f, std::max(ui.s(10), (H - panelH) * 0.5f), panelW, panelH};
    const float x0 = L.panel.x + pad;
    float y = L.panel.y + pad;
    L.bip = {x0, y + (headH - bip) * 0.5f, bip, bip};
    const float tx = x0 + bip + ui.s(22);
    const float hy = y + (headH - kickerH - ui.s(6) - titleH) * 0.5f;
    L.kicker = {tx, hy, std::min(headRoom, ui.text().measure(kicker, FontFace::Bold, L.kickerPx).x), kickerH};
    L.title = {tx, hy + kickerH + ui.s(6), std::min(headRoom, ui.text().measure(card.title, FontFace::Title, L.titlePx).x), titleH};
    y += headH + gap;
    L.preview = {x0, y + (bodyH - previewH) * 0.5f, previewW, previewH};
    L.text = {x0 + previewW + ui.s(30), y + (bodyH - textH) * 0.5f, textRoom, textH};
    y += bodyH;
    if (keysH > 0.0f) {
        y += gap;
        for (size_t i = 0; i < L.keys.size(); ++i) {
            L.keys[i].x = x0 + keyPos[i].x;
            L.keys[i].y = y + keyPos[i].y;
        }
        y += keysH;
    }
    y += gap;
    if (side) {
        L.button = {x0 + inner - btnW, y, btnW, btnH};
        L.note = {x0, y + (btnH - noteH) * 0.5f, noteW, noteH};
    } else {
        L.note = {x0, y, inner, noteH};
        L.button = {x0 + inner - btnW, y + noteH + ui.s(14), btnW, btnH};
    }
    L.buttonText = {L.button.center().x - (btnTextW + ui.s(14) + L.buttonGlyphW) * 0.5f, L.button.y, btnTextW, btnH};
    return L;
}

// ====================================================================== the explanation card

namespace {

class TutorialCardScene : public Scene {
public:
    TutorialCardScene(GameServices& g, GameScene& game, std::string card) : g_(g), game_(game), id_(std::move(card)) {}

    void onEnter() override {
        card_ = tutorial::card(id_);
        g_.app.audio().setMusicDuck(0.45f);
        g_.uiSound("ui_confirm", 0.5f);
        ResourceManager& res = g_.app.resources();
        nova_.load(res, "animations/nova.json", "idle");
        if (const char* other = kOtherSprite(); *other) other_.load(res, other, "idle");
        shard_.load(res, "animations/shard.json", "spin");
        g_.ui.setFocus("tcard/ok");
    }
    void onExit() override { g_.app.audio().setMusicDuck(1.0f); }
    void update(float dt) override {
        t_ += dt;
        nova_.anim.update(dt);
        other_.anim.update(dt);
        shard_.anim.update(dt);
    }
    bool isOverlay() const override { return true; }
    void render(float) override;

private:
    const char* kOtherSprite() const {
        if (!card_) return "";
        switch (card_->preview) {
            case tutorial::Preview::Bounce: return "animations/bounce_pad.json";
            case tutorial::Preview::Attack: return "animations/gloop.json";
            case tutorial::Preview::Lantern: return "animations/checkpoint.json";
            case tutorial::Preview::Boss: return "animations/mycelia.json";
            case tutorial::Preview::Bourse: return "animations/outremonde_epicerie.json";
            case tutorial::Preview::Annonce: return "animations/marcotte.json";
            default: return "";
        }
    }
    void close() {
        if (closed_) return;
        closed_ = true;
        g_.uiSound("ui_confirm", 0.6f);
        g_.app.popScene();
    }
    void drawPreview(const Rect& P);
    static constexpr const char* kCartes = "animations/outremonde_cartes.json";  // tools/assetgen/outremonde_cartes.py
    /// A frame of a generated sheet, `h` pixels tall, centred on `c`, at `time` of its clip (`once`: it stays on its last).
    void drawSheet(const char* anim, const char* clip, Vec2 c, float h, float time = 0.0f, bool once = false) {
        std::shared_ptr<Texture> tex;
        Rect src;
        if (once) {
            const AnimationSetPtr set = g_tutorialRes ? g_tutorialRes->animation(anim) : nullptr;
            const AnimationClip* cl = set ? set->clip(clip) : nullptr;
            time = cl ? std::clamp(time, 0.0f, std::max(0.0f, cl->totalDuration() - 0.001f)) : 0.0f;
        }
        if (h <= 0.0f || !sheetFrame(anim, clip, false, tex, src, time) || src.h <= 0.0f) return;
        const float w = src.w * h / src.h;
        g_.ui.r().drawTexture(*tex, &src, {c.x - w * 0.5f, c.y - h * 0.5f, w, h}, Color::white(), BlendMode::Alpha);
    }

    GameServices& g_;
    GameScene& game_;
    std::string id_;
    const tutorial::Card* card_ = nullptr;
    Sprite nova_, other_, shard_;
    float t_ = 0.0f;
    bool closed_ = false;
};

void TutorialCardScene::drawPreview(const Rect& P) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    Renderer& r = ui.r();
    const float rad = ui.s(18);
    art.gauge(P, rad, Color{74, 58, 138, 255}, Color{122, 90, 176, 255});
    r.pushClip(P);
    const float groundH = P.h * 0.18f, gy = P.bottom() - groundH;
    const auto pv = card_->preview;
    if (pv == tutorial::Preview::Bubble) art.flat({P.x, gy + groundH * 0.3f, P.w, groundH}, 0.0f, Color{154, 215, 255, 255});
    else if (pv != tutorial::Preview::Sac) {  // the bag is no place
        art.flat({P.x, gy, P.w, groundH}, 0.0f, kGrass);
        art.flat({P.x, gy, P.w, std::max(2.0f, groundH * 0.18f)}, 0.0f, Color{168, 240, 168, 255});
    }
    const float k = P.h / 72.0f;  // Nova about 40 % of the picture's height
    const float t = t_;
    switch (pv) {
        case tutorial::Preview::Walk: {
            const float f = pingPong(t / 3.2f);
            const bool right = std::fmod(t / 3.2f, 1.0f) < 0.5f;
            nova_.play("run");
            nova_.draw(r, {P.x + P.w * (0.18f + 0.64f * f), gy}, k, !right);
            break;
        }
        case tutorial::Preview::Jump: {
            // A short tap, then a long press: the same jump, held longer, goes higher.
            const float cyc = std::fmod(t, 2.4f);
            const bool big = cyc >= 1.2f;
            const float ph = std::fmod(cyc, 1.2f) / 0.75f;
            const float h = ph < 1.0f ? std::sin(ph * kPi) * P.h * (big ? 0.5f : 0.22f) : 0.0f;
            nova_.play(ph >= 1.0f ? "idle" : ph < 0.5f ? "jump" : "fall");
            art.panel({P.x + P.w * 0.68f, gy - P.h * 0.36f, P.w * 0.2f, P.h * 0.36f}, ui.s(6), Color{168, 240, 168, 255});
            nova_.draw(r, {P.x + P.w * 0.42f, gy - h}, k);
            break;
        }
        case tutorial::Preview::Bounce: {
            const float ph = std::fmod(t, 1.3f) / 1.3f;
            const float h = std::sin(ph * kPi) * P.h * 0.6f;
            other_.play(ph < 0.12f ? "bounce" : "idle");
            other_.draw(r, {P.center().x, gy}, k * 1.2f);
            for (int i = 0; i < 3; ++i) shard_.draw(r, {P.x + P.w * (0.3f + 0.2f * i), P.y + P.h * 0.2f + ui.s(4) * std::sin(t * 2 + i)}, k * 1.3f);
            nova_.play(ph < 0.5f ? "jump" : "fall");
            nova_.draw(r, {P.center().x, gy - P.h * 0.1f - h}, k);
            break;
        }
        case tutorial::Preview::Shards: {
            const float f = std::fmod(t / 3.0f, 1.0f);
            for (int i = 0; i < 5; ++i) {
                const float sx = P.x + P.w * (0.15f + 0.17f * i);
                const bool taken = f * 1.1f > 0.08f + 0.17f * i + 0.05f;
                if (!taken) shard_.draw(r, {sx, gy - P.h * 0.32f + ui.s(4) * std::sin(t * 2 + i)}, k * 1.4f);
            }
            nova_.play("run");
            nova_.draw(r, {P.x + P.w * (0.05f + 0.95f * f), gy}, k);
            break;
        }
        case tutorial::Preview::Attack: {
            const float ph = std::fmod(t, 1.1f);
            nova_.play(ph < 0.35f ? "attack" : "idle");
            if (ph < 0.02f) nova_.anim.play("attack", true);
            const bool hit = ph > 0.12f && ph < 0.32f;
            other_.draw(r, {P.x + P.w * 0.64f, gy}, k * 1.6f, true, hit ? Color{255, 255, 255, 140} : Color{255, 196, 230, 255});
            drawSleepZ(r, {P.x + P.w * 0.7f, gy - P.h * 0.45f - ui.s(6) * pingPong(t * 0.7f)}, ui.s(12), Color{255, 255, 255, 220});
            nova_.draw(r, {P.x + P.w * 0.38f, gy}, k);
            break;
        }
        case tutorial::Preview::Dash: {
            const float cyc = std::fmod(t, 1.6f);
            const float f = std::clamp(cyc / 0.45f, 0.0f, 1.0f);
            const float x = P.x + P.w * (0.15f + 0.65f * applyEase(Ease::OutCubic, f));
            nova_.play(f < 1.0f ? "dash" : "idle");
            std::shared_ptr<Texture> tex;
            Rect src;
            // Its speed streaks: the soft capsule of the gauges (object_fx « bar »: 63 px long, 13 px thick of its frame).
            if (f < 1.0f && sheetFrame("animations/object_fx.json", "bar", true, tex, src))
                for (int i = 1; i <= 4; ++i) {
                    const float len = ui.s(30) * src.w / 63.0f, thick = std::max(1.5f, ui.s(3)) * src.h / 13.0f;
                    const Vec2 mid{x - ui.s(14) * i - ui.s(15), gy - P.h * (0.1f + 0.06f * i)};
                    r.drawTexture(*tex, &src, {mid.x - len * 0.5f, mid.y - thick * 0.5f, len, thick}, kMint.withAlphaF(0.8f - 0.15f * i),
                                  BlendMode::Alpha);
                }
            nova_.draw(r, {x, gy}, k);
            break;
        }
        case tutorial::Preview::Bubble: {
            const float f = std::fmod(t / 3.0f, 1.0f);
            const float bx = P.x + P.w * (0.1f + 0.8f * f), br = P.h * 0.16f;
            const Vec2 c{bx, gy - br * 0.2f};
            // The bubble of the levels (object_fx: its film's rim at 27 px of its 64-px frame, its shine).
            std::shared_ptr<Texture> tex;
            Rect src;
            const float side = br * 64.0f / 27.0f;
            const Rect dst{c.x - side * 0.5f, c.y - side * 0.5f, side, side};
            if (sheetFrame("animations/object_fx.json", "bubble", true, tex, src)) r.drawTexture(*tex, &src, dst, Color{170, 228, 255, 235}, BlendMode::Alpha);
            if (sheetFrame("animations/object_fx.json", "bubble_shine", true, tex, src))
                r.drawTexture(*tex, &src, dst, Color{255, 255, 255, 220}, BlendMode::Additive);
            nova_.play("idle");
            nova_.draw(r, {bx, c.y - br}, k);
            break;
        }
        case tutorial::Preview::Lantern: {
            const float glow = 0.6f + 0.4f * std::sin(t * 2.5f);
            r.drawGlow({P.center().x + P.w * 0.12f, gy - P.h * 0.3f}, P.h * 0.4f, kGold.withAlphaF(0.5f * glow));
            other_.play("active");
            other_.draw(r, {P.center().x + P.w * 0.12f, gy}, k * 0.9f);
            const float ph = std::fmod(t, 2.4f);
            nova_.play(ph < 0.8f ? "respawn" : "idle");
            if (ph < 0.02f) nova_.anim.play("respawn", true);
            nova_.draw(r, {P.x + P.w * 0.32f, gy}, k);
            break;
        }
        case tutorial::Preview::Boss: {
            const float cyc = std::fmod(t, 2.6f);
            const bool warn = cyc > 1.0f && cyc < 1.9f;
            other_.play(warn ? "telegraph" : "idle");
            if (warn) r.drawGlow({P.x + P.w * 0.72f, gy - P.h * 0.3f}, P.h * (0.35f + 0.1f * std::sin(t * 12.0f)), Color{255, 160, 200, 150});
            other_.draw(r, {P.x + P.w * 0.72f, gy}, k * 0.42f, true, Color{255, 196, 230, 255});
            const float jp = std::clamp((cyc - 1.6f) / 0.7f, 0.0f, 1.0f);
            const float h = jp > 0.0f && jp < 1.0f ? std::sin(jp * kPi) * P.h * 0.4f : 0.0f;
            nova_.play(h > 0.0f ? (jp < 0.5f ? "jump" : "fall") : "idle");
            nova_.draw(r, {P.x + P.w * 0.26f, gy - h}, k);
            break;
        }
        case tutorial::Preview::Salles: {
            // Three rooms side by side: each one lights up as Nova enters it.
            const float f = std::fmod(t / 3.6f, 1.0f);
            const float x = P.x + P.w * (0.06f + 0.88f * f);
            const float rh = std::min(P.w * 0.28f, P.h * 0.52f), rw = rh;  // a square frame of the sheet
            for (int i = 0; i < 3; ++i) {
                const Rect room{P.x + P.w * (0.04f + 0.32f * static_cast<float>(i)), gy - rh, rw, rh};
                drawSheet(kCartes, x >= room.x ? "salle_allumee" : "salle_eteinte", room.center(), rh, t);
            }
            nova_.play("run");
            nova_.draw(r, {x, gy}, k);
            break;
        }
        case tutorial::Preview::Bourse: {
            // Shards picked up on the way, then Lumen greets at her stall.
            const float f = std::fmod(t / 3.6f, 1.0f);
            const float nx = P.x + P.w * (0.06f + 0.5f * std::min(1.0f, f / 0.6f));
            for (int i = 0; i < 3; ++i) {
                const float sx = P.x + P.w * (0.18f + 0.13f * static_cast<float>(i));
                if (nx < sx) shard_.draw(r, {sx, gy - P.h * 0.3f + ui.s(4) * std::sin(t * 2 + static_cast<float>(i))}, k * 1.4f);
            }
            other_.play(f > 0.6f ? "salut" : "idle");
            other_.draw(r, {P.x + P.w * 0.8f, gy}, k * 0.7f);
            nova_.play(f < 0.6f ? "run" : "idle");
            nova_.draw(r, {nx, gy}, k);
            break;
        }
        case tutorial::Preview::Coffre: {
            // The bronze key comes down to its wooden chest, which opens.
            const float cyc = std::fmod(t, 3.4f);
            const float ch = P.h * 0.44f;
            const Vec2 chest{P.x + P.w * 0.6f, gy - ch * 0.5f};
            const char* sheet = "animations/outremonde_coffre.json";
            if (cyc < 1.2f) {
                const float u = applyEase(Ease::OutCubic, cyc / 1.2f);
                const Vec2 from{P.x + P.w * 0.22f, P.y + P.h * 0.26f};
                drawSheet(sheet, "bois_ferme", chest, ch);
                drawSheet("animations/outremonde_objets.json", "clebronze", from + (chest - from) * u, P.h * 0.32f, t);
            } else {
                r.drawGlow({chest.x, chest.y - ch * 0.3f}, ch * 0.9f, kGold.withAlphaF(0.45f));
                drawSheet(sheet, "bois_ouvre", chest, ch, cyc - 1.2f, true);
            }
            break;
        }
        case tutorial::Preview::Sac: {
            // Four slots of the bag: the frost vial goes to the quick one (the gold ring).
            // Four slots and three gaps are 4.54 sides: bounded by the width too, or the first and the gold one are cut by the frame.
            const float side = std::min(P.h * 0.38f, P.w * 0.2f), gap = side * 0.18f;
            const float x0 = P.center().x - (4.0f * side + 3.0f * gap) * 0.5f, y0 = P.center().y - side * 0.5f;
            auto slot = [&](int i) { return Rect{x0 + static_cast<float>(i) * (side + gap), y0, side, side}; };
            for (int i = 0; i < 4; ++i) {
                drawSheet(kCartes, i == 3 ? "case_or" : "case", slot(i).center(), side, t + 0.3f * static_cast<float>(i));
            }
            const float cyc = std::fmod(t, 3.0f);
            const float u = applyEase(Ease::OutCubic, std::clamp((cyc - 0.7f) / 0.9f, 0.0f, 1.0f));
            drawSheet("animations/outremonde_objets.json", "fiole", slot(1).center(), side * 0.8f, t);
            if (u >= 1.0f) r.drawGlow(slot(3).center(), side * 0.8f, kGold.withAlphaF(0.4f));
            drawSheet("animations/outremonde_objets.json", "fgivre", slot(0).center() + (slot(3).center() - slot(0).center()) * u, side * 0.8f, t);
            break;
        }
        case tutorial::Preview::Vif: {
            // A room entered, a creature beaten: grains fly to the drop of vif; full, it turns into a plate of armour.
            const char* vif = "animations/outremonde_cartes_vif.json";
            const float cyc = std::fmod(t, 4.0f);
            const float side = P.h * 0.46f;
            const Vec2 drop{P.x + P.w * 0.5f, P.y + P.h * 0.34f};
            nova_.play("idle");
            nova_.draw(r, {P.x + P.w * 0.2f, gy}, k);
            if (cyc < 2.4f) {
                for (int i = 0; i < 3; ++i) {
                    const float u = std::clamp((cyc - 0.5f * static_cast<float>(i)) / 0.9f, 0.0f, 1.0f);
                    const Vec2 from{P.x + P.w * 0.86f, gy - P.h * 0.12f};
                    if (u > 0.0f && u < 1.0f) drawSheet(vif, "grains", from + (drop - from) * applyEase(Ease::OutCubic, u), side * 0.7f, t);
                }
                drawSheet(vif, "goutte", drop, side, t);
                if (cyc > 1.9f) drawSheet(vif, "anneau", drop, side, t);
            } else {
                r.drawGlow(drop, side * 0.9f, kGold.withAlphaF(0.4f));
                drawSheet(vif, "ramure", drop, side * 1.15f, t);
            }
            break;
        }
        case tutorial::Preview::Seuil: {
            // The Seuil: the Brocante greets, a fountain of the base runs, a companion's role waits over Nova.
            const float cyc = std::fmod(t, 3.2f);
            drawSheet("animations/outremonde_meubles.json", "fontaine", {P.x + P.w * 0.16f, gy - P.h * 0.2f}, P.h * 0.4f, t);
            drawSheet("animations/outremonde_brocante.json", cyc > 1.6f ? "salut" : "idle", {P.x + P.w * 0.76f, gy - P.h * 0.3f}, P.h * 0.6f,
                      cyc > 1.6f ? cyc - 1.6f : t);
            nova_.play("idle");
            nova_.draw(r, {P.x + P.w * 0.42f, gy}, k);
            drawSheet("animations/outremonde_compagnons.json", "role_scout", {P.x + P.w * 0.42f, gy - P.h * 0.62f + ui.s(3) * std::sin(t * 2.0f)}, P.h * 0.34f, t);
            break;
        }
        case tutorial::Preview::Annonce: {
            // The Marcotte's heart swells and whitens, then it strikes: Nova jumps at that moment.
            const float cyc = std::fmod(t, 2.6f);
            const bool warn = cyc > 1.0f && cyc < 1.9f, strike = cyc >= 1.9f && cyc < 2.3f;
            other_.play(warn ? "telegraph" : strike ? "attack" : "idle");
            const Vec2 feet{P.x + P.w * 0.7f, gy};
            if (warn) r.drawGlow({feet.x, feet.y - P.h * 0.16f}, P.h * (0.24f + 0.06f * std::sin(t * 12.0f)), Color{255, 255, 255, 150});
            other_.draw(r, feet, k * 1.3f, true);
            const float jp = std::clamp((cyc - 1.6f) / 0.7f, 0.0f, 1.0f);
            const float h = jp > 0.0f && jp < 1.0f ? std::sin(jp * kPi) * P.h * 0.4f : 0.0f;
            nova_.play(h > 0.0f ? (jp < 0.5f ? "jump" : "fall") : "idle");
            nova_.draw(r, {P.x + P.w * 0.28f, gy - h}, k);
            break;
        }
    }
    r.popClip();
    art.rim(P, rad, kInk, std::max(1.5f, ui.s(3)));
}

void TutorialCardScene::render(float) {
    UIContext& ui = g_.ui;
    ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
    HudArt art(ui.r(), ui.app().resources());
    if (!card_) {
        close();
        ui.end();
        return;
    }
    const float k = std::min(1.0f, t_ / 0.25f);
    art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, Color{10, 8, 30, 255}.withAlphaF(0.6f * k));
    auto [rank, total] = game_.tutorialCardRank(id_);
    const std::string kicker = total > 0 && rank > 0 ? "BIP T'EXPLIQUE · " + std::to_string(rank) + " / " + std::to_string(total) : "BIP T'EXPLIQUE";
    TutorialCardLayout L = layoutTutorialCard(ui, *card_, kicker, &game_.powerKeys());
    const float lift = (1.0f - applyEase(Ease::OutCubic, k)) * ui.s(30);
    auto up = [&](Rect r) { return Rect{r.x, r.y + lift, r.w, r.h}; };
    Renderer& r = ui.r();
    const Rect panel = up(L.panel);
    art.panel(panel.expanded(ui.s(4)), ui.s(30), kPink);
    art.panel(panel, ui.s(26), kCream);
    drawBip(r, up(L.bip).center(), L.bip.w * 0.7f, t_);
    ui.label(kicker, up(L.kicker).pos(), L.kickerPx / ui.scale(), kInkDim, Align::Left, FontFace::Bold);
    ui.label(card_->title, up(L.title).pos(), L.titlePx / ui.scale(), kInk, Align::Left, FontFace::Title);
    drawPreview(up(L.preview));
    {
        TextStyle st;
        st.face = FontFace::Body;
        st.size = L.textPx;
        st.color = kInk;
        ui.text().drawWrapped(card_->text, up(L.text).pos(), L.text.w, st);
    }
    for (size_t i = 0; i < L.keys.size() && i < card_->keys.size(); ++i) {
        const Rect kr = up(L.keys[i]);
        art.panel(kr.expanded(ui.s(8)), ui.s(12), kLilac);
        tutorialKeyRowWidth(ui, card_->keys[i], &game_.powerKeys(), L.keyPx, L.glyphH, true, {kr.x, kr.center().y});
    }
    {
        TextStyle st;
        st.face = FontFace::Body;
        st.size = L.notePx;
        st.color = kInkDim;
        ui.text().drawWrapped(kTutorialPauseNote, up(L.note).pos(), L.note.w + 1.0f, st);
    }
    // Ready after a short moment: a jump pressed as the card opens never closes it unread.
    const bool ready = t_ > 0.6f;
    ui.pushId("tcard");
    const float glyphH = std::max(ui.s(36), L.buttonPx * 1.3f);
    bool ok = softButton(ui, "ok", up(L.button), kTutorialContinue, L.buttonPx, true, ready, false, Action::MenuConfirm, glyphH);
    ui.popId();
    if (ok || (ready && ui.backPressed())) close();
    ui.end();
}

}  // namespace

std::unique_ptr<Scene> makeTutorialCard(GameServices& g, GameScene& game, const std::string& card) {
    return std::make_unique<TutorialCardScene>(g, game, card);
}

// ====================================================================== the end card

namespace {
/// 2.81: the end card's texts for the player, or for an administrator's replay.
const char* endStartText(bool replay) { return replay ? "Retour à l'administration" : "Commencer l'aventure"; }
const char* endReminder(bool replay) {
    return replay ? "Didacticiel rejoué par un administrateur : rien n'a été enregistré, ni progression, ni souvenir, ni record, ni succès."
                  : "Le didacticiel ne se rejoue pas. Les pouvoirs restent expliqués dans le Guide des pouvoirs (menu Pause).";
}
}  // namespace

TutorialEndLayout layoutTutorialEnd(UIContext& ui, bool replay) {
    TutorialEndLayout L;
    const float W = ui.screenW(), H = ui.screenH();
    const float pad = ui.s(44), gap = ui.s(22);
    const float panelW = std::min(W - ui.s(60), ui.s(1100));
    const float inner = panelW - 2.0f * pad;
    const float bip = ui.s(100);
    const std::string title = "Bravo, Nova !";
    const std::string sub = "La gardienne câline est apaisée : tu es prête pour l'aventure.";
    L.titlePx = ui.s(ui.fitFont(title, FontFace::Title, std::max(52.0f, 20.0f / ui.scale()), inner - bip - ui.s(22), 0.5f));
    L.subtitlePx = px(ui, 22, 13.0f);
    const float titleH = ui.text().measure(title, FontFace::Title, L.titlePx).y;
    const float subH = ui.text().measureWrapped(sub, FontFace::Body, L.subtitlePx, inner - bip - ui.s(22)).y;
    const float headH = std::max(bip, titleH + ui.s(6) + subH);
    // What was learnt: two columns of chips.
    L.itemPx = px(ui, 21, 12.5f);
    const float colW = (inner - ui.s(14)) * 0.5f;
    const float itemH = std::max(ui.s(50), L.itemPx * 2.0f);
    const auto& items = tutorial::learnt();
    const int rows = static_cast<int>((items.size() + 1) / 2);
    const float learntTitleH = ui.text().measure("Ce que tu as appris", FontFace::Bold, L.itemPx).y;
    const float gridH = learntTitleH + ui.s(12) + rows * itemH + (rows - 1) * ui.s(10);
    // The souvenir: « Souvenir », the title's pill, where it is.
    L.souvenirPx = px(ui, 20, 12.5f);
    const float souvenirH = replay ? 0.0f : std::max(ui.s(64), L.souvenirPx * 2.6f);  // 2.81: a replay gives none
    // Footer: the reminder (wrapped, left), the buttons (right).
    L.reminderPx = px(ui, 18, 12.0f);
    L.buttonPx = px(ui, 24, 13.0f);
    const float btnH = std::max(ui.s(70), L.buttonPx * 2.4f);
    const float startW = std::min(inner, ui.text().measure(endStartText(replay), FontFace::Bold, L.buttonPx).x + ui.s(64));
    const float wearW = replay ? 0.0f
                               : std::min(inner, std::max(ui.text().measure("Porter ce titre", FontFace::Bold, L.buttonPx).x,
                                                          ui.text().measure("Titre porté", FontFace::Bold, L.buttonPx).x) +
                                                     ui.s(56));
    const std::string reminder = endReminder(replay);
    const float buttonsW = startW + (replay ? 0.0f : ui.s(16)) + wearW;
    const float remRoom = inner - buttonsW - ui.s(28);
    const bool side = remRoom >= ui.s(420);
    const float remW = side ? remRoom : inner;
    const float remH = ui.text().measureWrapped(reminder, FontFace::Body, L.reminderPx, remW).y;
    const float footH = side ? std::max(btnH, remH) : remH + ui.s(14) + btnH;
    const float panelH = pad + headH + gap + gridH + gap + (replay ? 0.0f : souvenirH + gap) + footH + pad;
    L.panel = {(W - panelW) * 0.5f, std::max(ui.s(10), (H - panelH) * 0.5f), panelW, panelH};
    const float x0 = L.panel.x + pad;
    float y = L.panel.y + pad;
    L.bip = {x0, y + (headH - bip) * 0.5f, bip, bip};
    const float tx = x0 + bip + ui.s(22);
    const float hy = y + (headH - titleH - ui.s(6) - subH) * 0.5f;
    L.title = {tx, hy, ui.text().measure(title, FontFace::Title, L.titlePx).x, titleH};
    L.subtitle = {tx, hy + titleH + ui.s(6), inner - bip - ui.s(22), subH};
    y += headH + gap;
    L.learntTitle = {x0, y, ui.text().measure("Ce que tu as appris", FontFace::Bold, L.itemPx).x, learntTitleH};
    y += learntTitleH + ui.s(12);
    for (size_t i = 0; i < items.size(); ++i) {
        const int row = static_cast<int>(i / 2), col = static_cast<int>(i % 2);
        L.learnt.push_back({x0 + col * (colW + ui.s(14)), y + row * (itemH + ui.s(10)), colW, itemH});
    }
    y += rows * itemH + (rows - 1) * ui.s(10) + gap;
    L.souvenirBox = {x0, y, inner, souvenirH};
    if (!replay) {
        const float sx = x0 + ui.s(20), cy = y + souvenirH * 0.5f;
        const float lw = ui.text().measure("Souvenir", FontFace::Bold, L.souvenirPx).x;
        const float lh = ui.text().measure("Souvenir", FontFace::Bold, L.souvenirPx).y;
        L.souvenirLabel = {sx, cy - lh * 0.5f, lw, lh};
        const std::string pill = "Titre « Premier envol »";
        const float pw = ui.text().measure(pill, FontFace::Bold, L.souvenirPx).x + ui.s(28);
        const float ph = lh + ui.s(14);
        L.souvenirPill = {sx + lw + ui.s(18), cy - ph * 0.5f, pw, ph};
        const float wx = L.souvenirPill.right() + ui.s(16);
        L.souvenirWhere = {wx, cy - lh * 0.5f, std::max(0.0f, x0 + inner - ui.s(20) - wx), lh};
    }
    if (!replay) y += souvenirH + gap;
    if (side) {
        L.reminder = {x0, y + (footH - remH) * 0.5f, remW, remH};
        L.start = {x0 + inner - startW, y + (footH - btnH) * 0.5f, startW, btnH};
        L.wear = {L.start.x - ui.s(16) - wearW, L.start.y, wearW, btnH};
    } else {
        L.reminder = {x0, y, remW, remH};
        L.start = {x0 + inner - startW, y + remH + ui.s(14), startW, btnH};
        L.wear = {L.start.x - ui.s(16) - wearW, L.start.y, wearW, btnH};
    }
    return L;
}

Accueil accueilOutremonde() { return outremonde::Save::load().visited.empty() ? Accueil::Outremonde : Accueil::OutremondeReprise; }

TutorialWelcomeLayout layoutTutorialWelcome(UIContext& ui, bool confirm, Accueil a) {
    TutorialWelcomeLayout L;
    const float W = ui.screenW(), H = ui.screenH();
    const float pad = ui.s(44), panelW = std::min(W - ui.s(60), ui.s(1000)), inner = panelW - 2 * pad;
    const float bip = ui.s(110);
    L.title = confirm ? "Passer le didacticiel ?" : "Bienvenue, Nova !";
    L.text = confirm ? "Il ne sera plus proposé, même plus tard. Les pouvoirs restent expliqués dans le Guide des pouvoirs (menu Pause) : tu "
                       "pourras t'y reporter à tout moment."
                     : "Je suis Bip, ton petit robot. Avant la grande aventure, je te propose un premier vol tout doux, d'environ six minutes, "
                       "pour découvrir le jeu. Rien n'y est compté, et il ne se joue qu'une fois.";
    L.startText = confirm ? "Non, je le fais" : "Commencer le didacticiel";
    L.skipText = confirm ? "Oui, passer" : "Passer le didacticiel";
    if (a != Accueil::Envol) {  // the Outremonde's: nothing to confirm, its second button is no farewell
        L.title = "L'Outremonde s'ouvre";
        L.text = "Derrière le portail, les règles changent : des vies, un sac, des coffres, et aucune ligne d'arrivée. Je te propose de les "
                 "essayer d'abord, en trois minutes environ. Rien n'y touche à ta partie, et tu pourras le refaire depuis la pause.";
        L.startText = "Commencer le didacticiel";
        L.skipText = a == Accueil::OutremondeReprise ? "Reprendre ma partie" : "Aller au Seuil";
    }
    const float room = inner - bip - ui.s(24);
    L.titlePx = ui.s(ui.fitFont(L.title, FontFace::Title, std::max(48.0f, 19.0f / ui.scale()), room, 0.5f));
    L.textPx = px(ui, 23, 13.0f);
    const float titleH = ui.text().measure(L.title, FontFace::Title, L.titlePx).y;
    const float textH = ui.text().measureWrapped(L.text, FontFace::Body, L.textPx, room).y;
    const float headH = std::max(bip, titleH + ui.s(12) + textH);
    L.buttonPx = px(ui, 24, 13.0f);
    const float btnH = std::max(ui.s(70), L.buttonPx * 2.4f);
    float aw = ui.text().measure(L.startText, FontFace::Bold, L.buttonPx).x + ui.s(64);
    float bw = ui.text().measure(L.skipText, FontFace::Bold, L.buttonPx).x + ui.s(64);
    const bool side = aw + bw + ui.s(18) <= inner;
    if (!side) aw = bw = inner;
    const float buttonsH = side ? btnH : btnH * 2 + ui.s(14);
    const float panelH = pad + headH + ui.s(30) + buttonsH + pad;
    L.panel = {(W - panelW) * 0.5f, std::max(ui.s(10), (H - panelH) * 0.5f), panelW, panelH};
    const float x0 = L.panel.x + pad;
    float y = L.panel.y + pad;
    L.bip = {x0, y + (headH - bip) * 0.5f, bip, bip};
    const float tx = x0 + bip + ui.s(24);
    const float hy = y + (headH - titleH - ui.s(12) - textH) * 0.5f;
    L.titleRect = {tx, hy, std::min(room, ui.text().measure(L.title, FontFace::Title, L.titlePx).x), titleH};
    L.textRect = {tx, hy + titleH + ui.s(12), room, textH};
    y += headH + ui.s(30);
    if (side) {
        L.start = {x0 + inner - aw, y, aw, btnH};
        L.skip = {L.start.x - ui.s(18) - bw, y, bw, btnH};
    } else {
        L.start = {x0, y, inner, btnH};
        L.skip = {x0, y + btnH + ui.s(14), inner, btnH};
    }
    return L;
}

namespace {

class TutorialEndScene : public Scene {
public:
    explicit TutorialEndScene(GameServices& g, bool replay = false) : g_(g), replay_(replay) {}
    void onEnter() override { g_.ui.setFocus("tend/start"); }
    void update(float dt) override { t_ += dt; }
    bool isOverlay() const override { return true; }
    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        const float k = std::min(1.0f, t_ / 0.4f);
        Renderer& r = ui.r();
        art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, Color{27, 35, 80, 255}.withAlphaF(0.85f * k));
        r.drawGlow({ui.screenW() * 0.5f, ui.screenH() * 0.3f}, ui.screenH() * 0.7f, Color{90, 74, 176, 255}.withAlphaF(0.5f * k));
        const TutorialEndLayout L = layoutTutorialEnd(ui, replay_);
        art.panel(L.panel.expanded(ui.s(4)), ui.s(34), kGold);
        art.panel(L.panel, ui.s(30), kCream);
        drawBip(r, L.bip.center(), L.bip.w * 0.72f, t_);
        ui.label("Bravo, Nova !", L.title.pos(), L.titlePx / ui.scale(), kInk, Align::Left, FontFace::Title);
        TextStyle st;
        st.size = L.subtitlePx;
        st.color = kInkDim;
        ui.text().drawWrapped("La gardienne câline est apaisée : tu es prête pour l'aventure.", L.subtitle.pos(), L.subtitle.w, st);
        ui.label("Ce que tu as appris", L.learntTitle.pos(), L.itemPx / ui.scale(), kInk, Align::Left, FontFace::Bold);
        const auto& items = tutorial::learnt();
        for (size_t i = 0; i < items.size() && i < L.learnt.size(); ++i) {
            const Rect& c = L.learnt[i];
            art.panel(c, ui.s(14), kLilac);
            const float d = std::min(c.h * 0.5f, ui.s(26));
            const Vec2 mc{c.x + ui.s(14) + d * 0.5f, c.center().y};
            art.dot(mc, d * 0.5f, Color{47, 168, 79, 255});
            art.line({mc.x - d * 0.22f, mc.y}, {mc.x - d * 0.04f, mc.y + d * 0.2f}, std::max(1.5f, ui.s(3)), Color::white());
            art.line({mc.x - d * 0.04f, mc.y + d * 0.2f}, {mc.x + d * 0.26f, mc.y - d * 0.2f}, std::max(1.5f, ui.s(3)), Color::white());
            const float tx = mc.x + d * 0.5f + ui.s(12), room = c.right() - ui.s(12) - tx;
            const float fs = ui.fitFont(items[i], FontFace::Body, L.itemPx / ui.scale(), room, 0.7f);
            ui.label(ui.elide(items[i], FontFace::Body, fs, room), {tx, c.center().y}, fs, kInk, Align::Left, FontFace::Body, VAlign::Middle);
        }
        if (!replay_) {  // 2.81: an administrator's replay gives no souvenir
            art.panel(L.souvenirBox, ui.s(16), Color{255, 241, 201, 255});
            art.rim(L.souvenirBox, ui.s(16), kGold, std::max(1.0f, ui.s(2)));
            ui.label("Souvenir", L.souvenirLabel.pos(), L.souvenirPx / ui.scale(), kInk, Align::Left, FontFace::Bold);
            r.drawGlow(L.souvenirPill.center(), L.souvenirPill.w * 0.6f, Color{255, 180, 84, 90});
            art.panel(L.souvenirPill, ui.s(12), Color::white());
            art.rim(L.souvenirPill, ui.s(12), Color{255, 180, 84, 255}, std::max(1.0f, ui.s(2)));
            ui.label("Titre « Premier envol »", L.souvenirPill.center(), L.souvenirPx / ui.scale(), kInk, Align::Center, FontFace::Bold, VAlign::Middle);
            if (L.souvenirWhere.w > ui.s(40)) {
                const std::string where = "dans le Vestiaire de la Collection";
                const float fs = ui.fitFont(where, FontFace::Body, L.souvenirPx / ui.scale(), L.souvenirWhere.w, 0.7f);
                ui.label(ui.elide(where, FontFace::Body, fs, L.souvenirWhere.w), {L.souvenirWhere.x, L.souvenirWhere.center().y}, fs, kInkDim, Align::Left,
                         FontFace::Body, VAlign::Middle);
            }
        }
        TextStyle rs;
        rs.size = L.reminderPx;
        rs.color = kInkDim;
        ui.text().drawWrapped(endReminder(replay_), L.reminder.pos(), L.reminder.w, rs);
        const bool ready = t_ > 0.8f;
        ui.pushId("tend");
        const bool worn = g_.collection.equippedId("title") == tutorial::kSouvenirTitle;
        if (!replay_ && softButton(ui, "wear", L.wear, worn ? "Titre porté" : "Porter ce titre", L.buttonPx, false, ready) && !worn) {
            g_.collection.equip("title", tutorial::kSouvenirTitle);
            g_.collection.save();
            g_.syncCosmetics();
            g_.uiSound("ui_confirm", 0.6f);
        }
        const bool start = softButton(ui, "start", L.start, endStartText(replay_), L.buttonPx, true, ready);
        ui.popId();
        if (start && !leaving_ && replay_) {  // 2.81: back to ADMINISTRATION › Films
            leaving_ = true;
            g_.app.switchScene(makeAdmin(g_, "films"), 0.6f);
        } else if (start && !leaving_) {
            // The adventure starts on Sylvanox, its levels' map.
            leaving_ = true;
            g_.app.switchScene(makeLevelSelect(g_, "sylvanox"), 0.6f);
        }
        ui.end();
    }

private:
    GameServices& g_;
    bool replay_ = false;
    float t_ = 0.0f;
    bool leaving_ = false;
};

// ====================================================================== the welcome

class TutorialWelcomeScene : public Scene {
public:
    explicit TutorialWelcomeScene(GameServices& g, bool outremonde = false) : g_(g), outremonde_(outremonde) {}
    void onEnter() override {
        bg_.init(g_);
        if (outremonde_) {
            // A player who already has a game there is offered the trial once too: « Reprendre ma partie » in one press.
            accueil_ = accueilOutremonde();
        } else {
            g_.playMusic("music/menu_theme.ogg");
        }
        g_.ui.setFocus("twel/start");
    }
    void update(float dt) override {
        t_ += dt;
        bg_.update(dt);
    }
    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        bg_.render(g_, 0.45f);
        Renderer& r = ui.r();
        const TutorialWelcomeLayout L = layoutTutorialWelcome(ui, confirm_, accueil_);
        art.panel(L.panel.expanded(ui.s(4)), ui.s(34), confirm_ ? kGold : kPink);
        art.panel(L.panel, ui.s(30), kCream);
        drawBip(r, L.bip.center(), L.bip.w * 0.72f, t_);
        ui.label(L.title, L.titleRect.pos(), L.titlePx / ui.scale(), kInk, Align::Left, FontFace::Title);
        TextStyle st;
        st.size = L.textPx;
        st.color = kInk;
        ui.text().drawWrapped(L.text, L.textRect.pos(), L.textRect.w, st);
        const std::string& a = L.startText;
        const std::string& b = L.skipText;
        const Rect ra = L.start, rb = L.skip;
        const float btnPx = L.buttonPx;
        const bool ready = t_ > 0.5f;
        ui.pushId("twel");
        const bool pa = softButton(ui, "start", ra, a, btnPx, true, ready);
        const bool pb = softButton(ui, "skip", rb, b, btnPx, false, ready, confirm_);
        ui.popId();
        if (!leaving_ && ready && outremonde_) {
            if (pa) startOutremonde();
            else if (pb) toSeuil();
            else if (ui.backPressed()) {  // nothing is decided: the welcome will come back
                leaving_ = true;
                g_.uiSound("ui_back", 0.5f);
                g_.app.switchScene(makePlanetMap(g_), 0.4f);
            }
        } else if (!leaving_ && ready) {
            if (pa && !confirm_) {
                start();
            } else if (pa && confirm_) {
                confirm_ = false;  // « Non, je le fais »: back to the welcome
                g_.ui.setFocus("twel/start");
            } else if (pb && !confirm_) {
                confirm_ = true;
                g_.ui.setFocus("twel/start");  // the safe answer first
                g_.uiSound("ui_back", 0.5f);
            } else if (pb && confirm_) {
                skip();
            } else if (confirm_ && ui.backPressed()) {
                confirm_ = false;
            }
        }
        ui.end();
    }

private:
    void start() {
        leaving_ = true;
        g_.uiSound("ui_confirm", 0.6f);
        if (auto run = makeTutorialRun(g_)) {
            g_.app.switchScene(std::move(run), 0.6f);
        } else {
            g_.progression.tutorial = "skipped";  // unreadable: never in the way of the game
            g_.progression.save();
            g_.app.switchScene(makeMainMenu(g_), 0.5f);
        }
    }
    void skip() {
        leaving_ = true;
        g_.progression.tutorial = "skipped";
        g_.progression.save();
        g_.uiSound("ui_back", 0.6f);
        g_.app.switchScene(makeMainMenu(g_), 0.5f);
    }

    void startOutremonde() {
        leaving_ = true;
        g_.uiSound("ui_confirm", 0.6f);
        if (auto run = makeOutremondeEssai(g_)) g_.app.switchScene(std::move(run), 0.6f);
        else toSeuil();  // unreadable: never in the way of the Outremonde
    }
    void toSeuil() {
        leaving_ = true;
        g_.progression.outremondeTutorial = Progression::furthestTutorial(g_.progression.outremondeTutorial, "skipped");
        g_.progression.save();
        g_.uiSound("ui_confirm", 0.6f);
        g_.app.switchScene(makeSeuil(g_), 0.5f);
    }

    GameServices& g_;
    bool outremonde_ = false;
    Accueil accueil_ = Accueil::Envol;
    MenuBackground bg_;
    float t_ = 0.0f;
    bool confirm_ = false;
    bool leaving_ = false;
};

}  // namespace

std::unique_ptr<Scene> makeTutorialEnd(GameServices& g, bool replay) { return std::make_unique<TutorialEndScene>(g, replay); }

std::unique_ptr<Scene> makeTutorialWelcome(GameServices& g, bool outremonde) { return std::make_unique<TutorialWelcomeScene>(g, outremonde); }

std::unique_ptr<Scene> makeTutorialRun(GameServices& g) {
    std::string error;
    auto level = tutorial::loadLevel(&error);
    if (!level) {
        Log::error("Didacticiel illisible : {}", error);
        return nullptr;
    }
    PlayOptions opt;
    opt.level = std::move(*level);
    opt.tutorial = true;
    const std::string id = opt.level->id;
    return makeGameScene(g, id, std::move(opt));
}

std::unique_ptr<Scene> makeTutorialReplay(GameServices& g) {
    std::string error;
    auto level = tutorial::loadLevel(&error);
    if (!level) {
        Log::error("Didacticiel illisible : {}", error);
        return nullptr;
    }
    PlayOptions opt;
    opt.level = std::move(*level);
    opt.tutorial = true;
    opt.tutorialReplay = true;  // nothing of it is kept (GameScene)
    const std::string id = opt.level->id;
    return makeGameScene(g, id, std::move(opt));
}

}  // namespace cosmic
