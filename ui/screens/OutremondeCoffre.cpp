#include "ui/screens/OutremondeCoffre.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "engine/core/Easing.h"
#include "game/GameServices.h"
#include "game/outremonde/Objets.h"
#include "game/outremonde/Partie.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/GiftArt.h"
#include "ui/screens/OutremondeHud.h"
#include "ui/screens/OutremondeOutils.h"
#include "ui/widgets/UIContext.h"

// A chest of the world opened (wood, iron, crystal): the opening the gifts have (ui/screens/GiftsScene.cpp), with the
// chest's own sprite — it shakes harder and harder, light leaks from it, it bursts open, and what it held rises from
// it, each object with its name. Display only: the world gave everything before this screen opened
// (CoffreEntity::interact) and waits under it.

namespace cosmic {

using namespace outremonde::outils;

namespace {

constexpr float kPi = 3.14159265f;
constexpr float kDeg = 180.0f / kPi;
constexpr const char* kSheet = "sprites/objects/outremonde_coffre.png";
constexpr float kCell = 32.0f;
constexpr int kFrames = 8;
constexpr float kTitleSize = 40.0f, kNameSize = 26.0f, kCountSize = 24.0f;
constexpr float kLid = 12.0f;  // the mouth of an open chest above its base, in pixels of the sheet

int kindOf(const std::string& sorte) { return sorte == "fer" ? 1 : sorte == "cristal" ? 2 : 0; }
Color lightOf(int kind) { return kind == 1 ? Color{205, 225, 255, 255} : kind == 2 ? Color{110, 240, 255, 255} : Color{255, 196, 110, 255}; }
const char* nameOf(int kind) { return kind == 1 ? "Coffre en fer" : kind == 2 ? "Coffre en cristal" : "Coffre en bois"; }

/// A number in [0, 1) from a spark's rank: the same burst every time, no randomness.
float frac(int i, float k) {
    const float v = std::sin(static_cast<float>(i) * k) * 43758.5453f;
    return v - std::floor(v);
}

class CoffreScene : public Scene {
public:
    CoffreScene(GameServices& g, GameScene& game, std::string sorte, std::vector<outremonde::Pile> butin)
        : g_(g), game_(game), kind_(kindOf(sorte)), butin_(std::move(butin)) {
        // What the catalogue does not know never got into the bag: not shown either.
        const outremonde::Catalogue& cat = outremonde::Catalogue::jeu();
        std::erase_if(butin_, [&](const outremonde::Pile& p) { return p.vide() || !cat.objet(p.id); });
    }

    bool isOverlay() const override { return true; }
    void onEnter() override {
        g_.uiSound("story_stone", 0.5f);
        g_.ui.setFocus("omchest/skip");
    }

    void update(float dt) override {
        t_ += std::min(dt, 0.05f);
        if (t_ >= outremondecoffre::kBoom && !boomed_) {
            boomed_ = true;
            g_.uiSound("story_reveal", 0.6f);
        }
        if (t_ >= outremondecoffre::kReveal && !revealed_) {
            revealed_ = true;
            g_.ui.setFocus("omchest/next");
        }
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        if (!game_.outremondePartie() || game_.outremondeLeaving()) {
            close();
            ui.end();
            return;
        }
        const outremondecoffre::Layout L = outremondecoffre::layout(ui, static_cast<int>(butin_.size()));
        drawScene(ui, L);
        ui.pushId("omchest");
        bool done = false;
        const bool interact = ui.acceptsInput() && ui.input().menuPressed(Action::Interact);
        if (revealed_) {
            drawLoot(ui, L);
            // « Interagir », the press that opened the chest (E, Y of a gamepad), answers too.
            done = bouton(ui, "next", L.button, "Continuer", true, 24.0f) || ui.backPressed() || (interact && t_ > outremondecoffre::kReveal + 0.15f);
        } else {
            // A press anywhere (confirm, back, a click) skips the wait, never the content.
            const bool press = ui.hotspot("skip", {0, 0, ui.screenW(), ui.screenH()}) || ui.backPressed() || interact;
            if (press && t_ > 0.15f) t_ = outremondecoffre::kReveal;
        }
        ui.popId();
        if (done) {
            g_.uiSound("ui_confirm", 0.5f);
            close();
        }
        ui.end();
    }

private:
    void close() {
        if (closed_) return;
        closed_ = true;
        g_.app.popScene();
    }

    void rays(Renderer& r, Vec2 c, float alpha, float len, Color light) {
        if (alpha <= 0.0f) return;
        std::vector<SDL_Vertex> v;
        std::vector<int> idx;
        const SDL_FColor in{light.r / 255.0f, light.g / 255.0f, light.b / 255.0f, alpha}, out{light.r / 255.0f, light.g / 255.0f, light.b / 255.0f, 0.0f};
        for (int i = 0; i < 16; ++i) {
            const float a = t_ * 0.25f + static_cast<float>(i + 1) * 2.0f * kPi / 16.0f, wd = std::atan(i % 2 ? 0.05f : 0.09f);
            const int b = static_cast<int>(v.size());
            v.push_back({{c.x, c.y}, in, {0, 0}});
            v.push_back({{c.x + std::cos(a - wd) * len, c.y + std::sin(a - wd) * len}, out, {0, 0}});
            v.push_back({{c.x + std::cos(a + wd) * len, c.y + std::sin(a + wd) * len}, out, {0, 0}});
            idx.insert(idx.end(), {b, b + 1, b + 2});
        }
        r.drawGeometry(nullptr, v, idx, BlendMode::Additive);
    }

    /// The chest: `row` 0 closed, 1 opening, 2 open; standing on `base`, turned around the middle of its bottom edge.
    void chest(Renderer& r, int row, int frame, Vec2 base, float px, float rot, float sx, float sy) {
        TexturePtr tex = g_.app.resources().texture(kSheet);
        if (!tex) return;
        const Rect src{static_cast<float>(frame % kFrames) * kCell, static_cast<float>(kind_ * 3 + row) * kCell, kCell, kCell};
        const float w = kCell * px * sx, h = kCell * px * sy;
        const Vec2 pivot{w * 0.5f, h};
        r.drawTexture(*tex, &src, {base.x - w * 0.5f, base.y - h, w, h}, Color::white(), BlendMode::Alpha, false, false, rot * kDeg, &pivot);
    }

    void drawScene(UIContext& ui, const outremondecoffre::Layout& L) {
        using namespace outremondecoffre;
        Renderer& r = ui.r();
        const float W = ui.screenW(), H = ui.screenH(), t = t_;
        const float shake = std::clamp(g_.settings.graphics.screenShake, 0.0f, 1.0f);
        const Color light = lightOf(kind_);
        const float px = L.px, k = px / 6.0f;  // k: the scene's size against the gifts' (6 pixels a pixel of the sheet)
        const Vec2 base = L.base;
        const Vec2 heart{base.x, base.y - kCell * px * 0.5f};
        r.fillRect({0, 0, W, H}, Color{4, 6, 18, 255}.withAlphaF(std::min(0.97f, 0.4f + t * 0.9f)));
        r.drawGlow(heart, 520.0f * k, light.withAlphaF(std::min(0.2f, t * 0.12f) + (t > kBoom ? 0.12f : 0.0f)));
        float rayA = t < kBoom ? std::max(0.0f, (t - 0.2f) / kBoom) * 0.18f : std::min(0.5f, 0.18f + (t - kBoom) * 1.2f);
        if (t > kBoom + 1.2f) rayA *= 0.75f + 0.25f * std::sin(t * 2.0f);
        rays(r, heart, rayA, std::max(W, H), light);
        if (t < kBoom) {
            // Anticipation: harder and harder shaking, hops and squash, light leaking from under the lid.
            const float a = t / kBoom, wob = std::sin(t * (10.0f + a * 30.0f));
            const float rot = wob * (0.02f + a * 0.08f) * shake;
            const float hop = -std::abs(std::sin(t * kPi * 2.4f)) * (a > 0.35f ? 2.0f * a : 0.0f) * shake * px;
            const float sq = 1.0f + wob * 0.03f * a * shake;
            const Vec2 b{base.x, base.y + hop};
            chest(r, 0, static_cast<int>(t * 8.0f), b, px, rot, 1.0f / sq, sq);
            const float la = std::max(0.0f, a - 0.25f) / 0.75f;
            if (la > 0.0f) {
                const float seam = b.y - kLid * px;
                r.fillGradientV({b.x - 11.0f * px, seam - 5.0f * px * la, 22.0f * px, 5.0f * px * la + px * 0.5f}, Color{255, 255, 255, 0}, light.withAlphaF(0.85f * la),
                                BlendMode::Additive);
                for (int i = 0; i < 12; ++i) {  // sparks rising
                    const float p = std::fmod(t * 0.9f + static_cast<float>(i) * 0.137f, 1.0f);
                    const Vec2 c{b.x + std::sin(static_cast<float>(i) * 7.3f + t) * 16.0f * px * p + static_cast<float>(i - 6) * 1.6f * px, seam - p * 30.0f * px};
                    giftart::star(r, c, (0.5f + 0.2f * static_cast<float>(i % 3)) * px, t * 3.0f + static_cast<float>(i), light.withAlphaF((1.0f - p) * la),
                                  BlendMode::Additive);
                }
            }
            return;
        }
        const float u = t - kBoom;
        const int f = static_cast<int>(u * 14.0f);
        chest(r, f < kFrames ? 1 : 2, f < kFrames ? f : static_cast<int>(u * 8.0f), base, px, 0.0f, 1.0f, 1.0f);
        const Vec2 mouth{base.x, base.y - kLid * px};
        r.drawGlow(mouth, 26.0f * px, light.withAlphaF(0.35f + 0.1f * std::sin(t * 3.0f)));
        r.drawGlow(mouth, 70.0f * px, Color::white().withAlphaF(std::max(0.0f, 0.5f - u * 1.6f)));  // the flash of the opening
        // The burst: stars thrown from the mouth, falling back.
        for (int i = 0; i < 40; ++i) {
            const float life = 0.9f + frac(i, 12.9898f) * 0.8f;
            if (u > life) continue;
            const float ang = -kPi * (0.12f + 0.76f * frac(i, 78.233f)), sp = (28.0f + 46.0f * frac(i, 37.719f)) * px;
            const Vec2 c{mouth.x + std::cos(ang) * sp * u, mouth.y + std::sin(ang) * sp * u + 42.0f * px * u * u};
            const Color col = i % 3 == 0 ? Color::white() : light;
            giftart::star(r, c, (0.5f + 0.6f * frac(i, 4.123f)) * px, u * 5.0f + static_cast<float>(i), col.withAlphaF(1.0f - u / life), BlendMode::Additive);
        }
        // What it held, rising from the mouth to its place, one after the other.
        outremonde::Partie* p = game_.outremondePartie();
        for (size_t i = 0; i < butin_.size() && i < L.icons.size(); ++i) {
            const outremonde::Objet* o = p->catalogue().objet(butin_[i].id);
            if (!o) continue;
            const float a = std::clamp((u - 0.12f - static_cast<float>(i) * kStagger) / 0.55f, 0.0f, 1.0f);
            if (a <= 0.0f) continue;
            const float e = applyEase(Ease::OutCubic, a);
            const Rect& to = L.icons[i];
            const float size = to.w * (0.25f + 0.75f * e);
            const Vec2 c{mouth.x + (to.center().x - mouth.x) * e, mouth.y + (to.center().y - mouth.y) * e + (a >= 1.0f ? std::sin(t * 2.2f + static_cast<float>(i)) * ui.s(3) : 0.0f)};
            r.drawGlow(c, size * 0.9f, light.withAlphaF(0.25f * e));
            outremonde::icone(ui, outremonde::kIconSheet, outremonde::Catalogue::cell(*o, t), {c.x - size * 0.5f, c.y - size * 0.5f, size, size},
                              Color::white().withAlphaF(std::min(1.0f, a * 3.0f)));
        }
    }

    /// The texts, once everything is out: the chest's name, each object's name and how many.
    void drawLoot(UIContext& ui, const outremondecoffre::Layout& L) {
        const float a = std::clamp((t_ - outremondecoffre::kReveal) / 0.25f, 0.0f, 1.0f);
        ligne(ui, nameOf(kind_), L.title.center(), kTitleSize, L.title.w, kOr.withAlphaF(a), FontFace::Title, Align::Center);
        outremonde::Partie* p = game_.outremondePartie();
        for (size_t i = 0; i < butin_.size() && i < L.names.size(); ++i) {
            const outremonde::Objet* o = p->catalogue().objet(butin_[i].id);
            if (!o) continue;
            const std::string name = butin_[i].id == "eclat" && butin_[i].n > 1 ? std::string("Éclats") : o->name;
            ligne(ui, name, L.names[i].center(), kNameSize, L.names[i].w, ui.theme().text.withAlphaF(a), FontFace::Bold, Align::Center);
            if (butin_[i].n > 1)
                ligne(ui, "× " + outremonde::nombre(butin_[i].n), L.counts[i].center(), kCountSize, L.counts[i].w, kCyan.withAlphaF(a), FontFace::Bold, Align::Center);
        }
    }

    GameServices& g_;
    GameScene& game_;
    int kind_;
    std::vector<outremonde::Pile> butin_;
    float t_ = 0.0f;
    bool boomed_ = false, revealed_ = false, closed_ = false;
};

}  // namespace

namespace outremondecoffre {

Layout layout(UIContext& ui, int n) {
    Layout L;
    const float W = ui.screenW(), H = ui.screenH();
    const float pad = ui.s(28);
    n = std::max(1, n);
    const float gap = ui.s(12);
    const float colW = std::min(ui.s(300), (W - 2.0f * pad - static_cast<float>(n - 1) * gap) / static_cast<float>(n));
    const float th = lineHeight(ui, FontFace::Title, kTitleSize), nh = lineHeight(ui, FontFace::Bold, kNameSize), ch = lineHeight(ui, FontFace::Bold, kCountSize);
    // From the bottom: « Continuer », the chest standing above it.
    const float bw = std::min(ui.s(320), W - 2.0f * pad), bh = ui.s(56);
    L.button = {(W - bw) * 0.5f, H - pad - bh, bw, bh};
    L.base = {W * 0.5f, L.button.y - ui.s(16)};
    // Above the chest, one under the other: its name, the icons, each object's name, how many. The icons take the
    // room the rest leaves (the chest keeps a quarter of the height at least), then the whole stands just over the chest.
    const float texts = ui.s(8) + nh + ch;
    const float above = th + ui.s(16) + texts + ui.s(20);  // all but the icons, down to the chest's lid
    const float room = L.base.y - pad - above;             // for the icons and the chest
    const float ic = std::clamp(room * 0.36f, ui.s(28), std::min(ui.s(150), colW - ui.s(8)));
    L.px = std::max(1.0f, std::min(6.0f * std::min(W / 1280.0f, H / 720.0f), (room - ic) / kCell));
    float y = std::max(pad, L.base.y - kCell * L.px - above - ic - (room - ic - kCell * L.px) * 0.35f);
    L.title = {pad, y, W - 2.0f * pad, th};
    y += th + ui.s(16);
    const float x0 = (W - (static_cast<float>(n) * colW + static_cast<float>(n - 1) * gap)) * 0.5f;
    for (int i = 0; i < n; ++i) {
        const float x = x0 + static_cast<float>(i) * (colW + gap);
        L.icons.push_back({x + (colW - ic) * 0.5f, y, ic, ic});
        L.names.push_back({x, y + ic + ui.s(8), colW, nh});
        L.counts.push_back({x, y + ic + ui.s(8) + nh, colW, ch});
    }
    return L;
}

}  // namespace outremondecoffre

std::unique_ptr<Scene> makeOutremondeCoffre(GameServices& g, GameScene& game, const std::string& sorte, std::vector<outremonde::Pile> butin) {
    return std::make_unique<CoffreScene>(g, game, sorte, std::move(butin));
}

}  // namespace cosmic
