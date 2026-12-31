// 2.169.1 « Œuf mystère »: the egg just won, told by an animation the player cannot skip (about 4.5 s): it falls,
// shakes in its light, bursts out in rays; then « Continuer ». Shown over the results of a level or the main menu
// (GameServices::eggReveal, set when the server's rewards bring an event egg). Display only.

#include <algorithm>
#include <cmath>

#include "game/GameServices.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "game/companion/Companion.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/CompanionView.h"
#include "ui/widgets/Glyphs.h"

namespace cosmic {

namespace {

constexpr float kLock = 4.6f;  // seconds before « Continuer »: the animation is not skippable
const Color kGold{255, 214, 90, 255};

class EggRevealScene : public Scene {
public:
    EggRevealScene(GameServices& g, std::string species) : g_(g), species_(std::move(species)) {}
    bool isOverlay() const override { return true; }

    void onEnter() override {
        const auto& all = Companion::allSpecies();
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i].id == species_) pose_.species = static_cast<int>(i);
        const std::vector<CompanionColour> pal = Companion::paletteOf(species_);
        if (!pal.empty()) pose_.core = pal.front().core, pose_.glow = pal.front().glow, pose_.shifting = pal.front().shifting;
        pose_.stage = 0;
        g_.uiSound("story_sing", 0.6f);
    }

    void update(float dt) override {
        const float was = t_;
        t_ += dt;
        auto at = [&](float s) { return was < s && t_ >= s; };
        if (at(1.25f)) g_.uiSound("story_egg_crack", 0.7f);
        if (at(2.35f)) g_.uiSound("story_egg_crack", 0.9f);
        if (at(3.4f)) g_.uiSound("power_unlock", 1.0f);
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        Renderer& r = ui.r();  // set by begin()
        ui.pushId("egg");
        const float W = ui.screenW(), H = ui.screenH(), u = std::min(W, H);
        art.flat({0, 0, W, H}, 0.0f, Color{4, 6, 14, static_cast<uint8_t>(235.0f * std::min(1.0f, t_ / 0.5f))});
        const Vec2 c{W * 0.5f, H * 0.42f};
        const float size = u * 0.2f;
        // The fall (0.3 → 1.1 s, a small bounce), the shaking in its light (1.1 → 3.4 s), the burst (3.4 s).
        float y = c.y;
        if (t_ < 1.1f) {
            const float k = std::clamp((t_ - 0.3f) / 0.8f, 0.0f, 1.0f);
            y = -size + (c.y + size) * (1.0f - (1.0f - k) * (1.0f - k));
        } else if (t_ < 1.4f) {
            y = c.y - std::sin((t_ - 1.1f) / 0.3f * 3.14159f) * size * 0.12f;
        }
        const float shake = t_ > 1.1f && t_ < 3.4f ? std::sin(t_ * 38.0f) * size * 0.05f * std::min(1.0f, (t_ - 1.1f) / 2.3f * 1.6f) : 0.0f;
        const float light = std::clamp((t_ - 1.1f) / 2.3f, 0.0f, 1.0f);
        if (t_ > 3.4f) {  // the rays, turning slowly
            const float k = std::min(1.0f, (t_ - 3.4f) / 0.4f);
            for (int i = 0; i < 12; ++i) {
                const float a = t_ * 0.35f + static_cast<float>(i) * 3.14159f / 6.0f;
                const Vec2 d{std::cos(a), std::sin(a)};
                art.line(c + d * (size * 0.7f), c + d * (size * (1.4f + 0.8f * k)), ui.s(6.0f), pose_.glow.withAlphaF(0.35f * k));
            }
        }
        r.drawGlow({c.x, y}, size * (1.8f + 1.6f * light), pose_.glow.withAlphaF(0.12f + 0.3f * light));
        CompanionPose p = pose_;
        p.hatch = 0.25f * light;  // cracks of light; it hatches later, in Compagnon
        drawCompanion(r, {c.x + shake, y}, size, p, t_);
        if (t_ > 3.4f && t_ < 3.9f) art.flat({0, 0, W, H}, 0.0f, Color::white().withAlphaF(0.85f * (1.0f - (t_ - 3.4f) / 0.5f)));
        // The words, measured to fit the screen.
        if (t_ > 3.5f) {
            const float a = std::min(1.0f, (t_ - 3.5f) / 0.4f), room = W - ui.s(60);
            const std::string title = "ŒUF MYSTÈRE DÉBLOQUÉ !";
            const float tf = ui.fitFont(title, FontFace::Title, 44, room, 0.4f);
            float ty = c.y + size * 1.25f;
            ui.label(title, {W * 0.5f, ty}, tf, kGold.withAlphaF(a), Align::Center, FontFace::Title, VAlign::Middle);
            ty += ui.s(tf) * 0.6f + ui.s(24);
            const std::string sub = std::string(Companion::speciesOf(species_).kind) + " · il éclora dans Compagnon (menu principal)";
            const float sf = ui.fitFont(sub, FontFace::Body, 20, room, 0.5f);
            ui.label(ui.elide(sub, FontFace::Body, sf, room), {W * 0.5f, ty}, sf, ui.theme().text.withAlphaF(a), Align::Center, FontFace::Body, VAlign::Middle);
        }
        bool leave = false;
        if (t_ >= kLock) {
            if (!focused_) ui.setFocus("egg/ok"), focused_ = true;
            UIContext::ButtonStyle st;
            st.primary = true;
            const float bw = std::max(ui.s(220), ui.text().measure("Continuer", FontFace::Bold, ui.s(20)).x + ui.s(60)), bh = ui.s(56);
            leave = ui.button("ok", {W * 0.5f - bw * 0.5f, std::min(H - bh - ui.s(24), H * 0.86f - bh * 0.5f), bw, bh}, "Continuer", st) || ui.backPressed();
        }
        ui.popId();
        ui.end();
        if (leave) g_.app.popScene();
    }

private:
    GameServices& g_;
    std::string species_;
    CompanionPose pose_;
    float t_ = 0.0f;
    bool focused_ = false;
};

}  // namespace

std::unique_ptr<Scene> makeEggReveal(GameServices& g, const std::string& species) { return std::make_unique<EggRevealScene>(g, species); }

}  // namespace cosmic
