// 2.170: the introduction of an event of Cosmic Online that has just begun (docs/online/EVENTS.md « Introduction »):
// an animation of its kind made of textures (assets/ui/events, tools/assetgen/event_intro.py: shooting stars, fireworks, an
// eclipse, a comet, a boss's shock waves; the mystery egg its companion's sprite),
// « NOUVEL ÉVÉNEMENT », its title and text as the site gave them, the time left, then « Continuer ». Shown once per
// event (Progression::eventIntros), at a menu or at the end of a run (Scene::announcementMoment: never during a
// level, a coop game or a raid still being played). An event that ended before is never shown. Display only.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

#include "engine/core/I18n.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "game/GameServices.h"
#include "game/companion/Companion.h"
#include "game/content/ContentDatabase.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/CompanionView.h"

namespace cosmic {

namespace {

constexpr float kSkip = 1.2f;  // seconds before it can be closed
constexpr float kPi = 3.14159265f;
const Color kGold{255, 214, 90, 255};

float frac(float x) { return x - std::floor(x); }

class EventIntroScene : public Scene {
public:
    EventIntroScene(GameServices& g, LiveEvent e) : g_(g), e_(std::move(e)) {}
    bool isOverlay() const override { return true; }

    void onEnter() override {
        g_.uiSound("story_sing", 0.6f);
        const auto& all = Companion::allSpecies();
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i].id == e_.rewardCosmetic) pose_.species = static_cast<int>(i), egg_ = true;
        if (egg_) {
            const std::vector<CompanionColour> pal = Companion::paletteOf(e_.rewardCosmetic);
            if (!pal.empty()) pose_.core = pal.front().core, pose_.glow = pal.front().glow, pose_.shifting = pal.front().shifting;
            pose_.stage = 0;
        }
    }

    void update(float dt) override {
        const float was = t_;
        t_ += dt;
        if (was < 0.9f && t_ >= 0.9f) g_.uiSound("power_unlock", 0.8f);
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        Renderer& r = ui.r();  // set by begin()
        ui.pushId("event_intro");
        const float W = ui.screenW(), H = ui.screenH(), u = std::min(W, H);
        art.flat({0, 0, W, H}, 0.0f, Color{4, 6, 14, static_cast<uint8_t>(245.0f * std::min(1.0f, t_ / 0.4f))});
        const float size = u * 0.12f;
        const Vec2 c{W * 0.5f, std::max(size * 1.3f, H * 0.27f)};
        drawEmblem(r, c, size);

        // The words, one under the other, each measured to fit (the site's own, already in the game's language).
        const float a = std::clamp((t_ - 0.6f) / 0.5f, 0.0f, 1.0f), room = std::min(W - ui.s(60), ui.s(760));
        float y = c.y + size * 1.45f;
        const std::string kicker = "NOUVEL ÉVÉNEMENT";
        const float kf = ui.fitFont(kicker, FontFace::Bold, 18, room, 0.6f);
        ui.label(kicker, {W * 0.5f, y}, kf, kGold.withAlphaF(a), Align::Center, FontFace::Bold, VAlign::Top);
        y += ui.s(kf) * 1.25f + ui.s(6);
        const bool english = i18n::language() == Language::English;
        const float bh = ui.s(56), buttonY = H - bh - ui.s(28);
        {
            i18n::Verbatim given;
            const std::string& title = e_.shownTitle(english);
            const float tf = ui.fitFont(title, FontFace::Title, 40, room, 0.45f);
            ui.label(ui.elide(title, FontFace::Title, tf, room), {W * 0.5f, y}, tf, ui.theme().text.withAlphaF(a), Align::Center, FontFace::Title,
                     VAlign::Top);
            y += ui.s(tf) * 1.2f + ui.s(10);
        }
        const std::string when = timeLeft();
        const float wf = ui.fitFont(when, FontFace::Body, 17, room, 0.6f);
        float whenY = buttonY - ui.s(14) - ui.s(wf) * 1.2f;
        // 2.170.3: a wandering boss says on which level it is fought (and lets it be played when it is unlocked).
        const LevelEntry* level = e_.kind == "wandering_boss" ? g_.content.level(e_.levelId) : nullptr;
        const bool playable = level && g_.progression.levelUnlocked(*level, g_.content);
        if (level) {
            const std::string where = playable ? "À vaincre sur le niveau " + level->name : "À vaincre sur le niveau " + level->name + " (pas encore débloqué)";
            const float lf = ui.fitFont(where, FontFace::Bold, 17, room, 0.6f);
            whenY -= ui.s(lf) * 1.2f + ui.s(6);
            ui.label(ui.elide(where, FontFace::Bold, lf, room), {W * 0.5f, whenY + ui.s(wf) * 1.2f + ui.s(6)}, lf, kGold.withAlphaF(a), Align::Center,
                     FontFace::Bold, VAlign::Top);
        }
        {
            i18n::Verbatim given;
            const std::string& body = e_.shownBody(english);
            const float bodyRoom = whenY - ui.s(12) - y;
            float bf = 19.0f;  // smaller until the text holds between the title and the time left
            while (bf > 12.0f && ui.text().measureWrapped(body, FontFace::Body, ui.s(bf), room).y > bodyRoom) bf -= 1.0f;
            if (!body.empty() && ui.text().measureWrapped(body, FontFace::Body, ui.s(bf), room).y <= bodyRoom)
                ui.labelWrapped(body, {W * 0.5f - room * 0.5f, y}, room, bf, ui.theme().textDim.withAlphaF(a));
        }
        ui.label(ui.elide(when, FontFace::Body, wf, room), {W * 0.5f, whenY}, wf, ui.theme().warm.withAlphaF(a), Align::Center, FontFace::Body,
                 VAlign::Top);

        bool leave = false, play = false;
        if (t_ >= kSkip) {
            if (!focused_) ui.setFocus("event_intro/ok"), focused_ = true;
            UIContext::ButtonStyle st;
            st.primary = true;
            const float bw = std::max(ui.s(220), ui.text().measure("Continuer", FontFace::Bold, ui.s(20)).x + ui.s(60));
            if (playable) {  // « Jouer ce niveau » at the left of « Continuer », both within the screen
                const float pw = std::max(ui.s(220), ui.text().measure("Jouer ce niveau", FontFace::Bold, ui.s(20)).x + ui.s(60));
                const float gap = ui.s(16), x0 = W * 0.5f - (pw + gap + bw) * 0.5f;
                play = ui.button("play", {x0, buttonY, pw, bh}, "Jouer ce niveau", UIContext::ButtonStyle{});
                leave = ui.button("ok", {x0 + pw + gap, buttonY, bw, bh}, "Continuer", st) || ui.backPressed();
            } else {
                leave = ui.button("ok", {W * 0.5f - bw * 0.5f, buttonY, bw, bh}, "Continuer", st) || ui.backPressed();
            }
        }
        ui.popId();
        ui.end();
        if (play) g_.app.switchScene(makeGameScene(g_, level->id), 0.5f);
        else if (leave) g_.app.popScene();
    }

private:
    /// « encore 3 jours » / « encore 5 h 20 min » (the same words as the main menu's event line).
    std::string timeLeft() const {
        const int64_t left = std::max<int64_t>(60, e_.endsAt - g_.liveEvents.serverTime(static_cast<int64_t>(std::time(nullptr))));
        if (left >= 2 * 86400) return "encore " + std::to_string(left / 86400) + " jours";
        char b[48];
        if (left >= 3600) std::snprintf(b, sizeof b, "%lld h %02lld min", static_cast<long long>(left / 3600), static_cast<long long>((left / 60) % 60));
        else std::snprintf(b, sizeof b, "%lld min", static_cast<long long>(left / 60));
        return "encore " + std::string(b);
    }

    /// `path` (a texture of assets/) centred on `at`, `w` × `h`, turned by `deg`; nothing when it is missing.
    void img(Renderer& r, const char* path, Vec2 at, float w, float h, float alpha, float deg = 0.0f, Color tint = Color::white(),
             BlendMode blend = BlendMode::Alpha) {
        if (alpha <= 0.0f || w <= 0.0f || h <= 0.0f) return;
        if (auto tex = g_.app.resources().texture(path, false))
            r.drawTexture(*tex, nullptr, Rect::fromCenter(at, {w, h}), tint.withAlphaF(std::min(1.0f, alpha)), blend, false, false, deg);
    }

    /// The animation of the event's kind around `c`, made of textures (assets/ui/events, tools/assetgen/event_intro.py).
    void drawEmblem(Renderer& r, Vec2 c, float size) {
        const float in = std::clamp(t_ / 0.9f, 0.0f, 1.0f), t = t_, ease = 1.0f - (1.0f - in) * (1.0f - in);
        const std::string& k = e_.kind;
        if (k == "mystery_egg" && egg_) {  // its egg (the companion's own sprite) falls into its light
            const float y = c.y - size * 2.0f * (1.0f - ease);
            img(r, "ui/events/star.png", {c.x, y}, size * 4.0f, size * 4.0f, 0.5f * in, t * 8.0f, pose_.glow, BlendMode::Additive);
            CompanionPose p = pose_;
            p.hatch = 0.12f + 0.08f * std::sin(t * 3.0f);
            drawCompanion(r, {c.x + std::sin(t * 30.0f) * size * 0.03f * in, y}, size * 1.3f, p, t);
            return;
        }
        if (k == "eclipse") {  // the moon slides over the sun, its corona lights up
            const float cover = std::clamp((t - 0.3f) / 1.4f, 0.0f, 1.0f), sz = size * 2.2f;
            const float eased = 1.0f - (1.0f - cover) * (1.0f - cover);
            img(r, "ui/planets/sun.png", c, sz * 1.25f, sz * 1.25f, in);
            img(r, "ui/events/corona.png", c, sz * 2.0f, sz * 2.0f, eased, t * 4.0f, Color::white(), BlendMode::Additive);
            img(r, "ui/events/moon.png", {c.x + sz * 1.2f * (1.0f - eased), c.y - sz * 0.25f * (1.0f - eased)}, sz * 0.98f, sz * 0.98f, in);
            return;
        }
        if (k == "wandering_boss") {  // the shadow of the boss, its shock waves
            for (int i = 0; i < 3; ++i) {
                const float w = frac(t * 0.6f + static_cast<float>(i) / 3.0f);
                img(r, "ui/events/shockwave.png", c, size * (1.2f + 4.0f * w), size * (1.2f + 4.0f * w), 0.8f * (1.0f - w) * in, 0.0f,
                    Color{255, 70, 50, 255}, BlendMode::Additive);
            }
            const float sz = size * 2.6f * (0.7f + 0.3f * ease) * (1.0f + 0.03f * std::sin(t * 5.0f));
            img(r, "ui/events/boss.png", {c.x, c.y + size * 0.1f}, sz, sz, in);
            return;
        }
        if (k == "comet") {  // a comet crossing the sky, along its path
            // It comes in from the left and slows down near the centre, where it stays, drifting a little.
            const float k = std::min(1.0f, t / 2.2f), p = 1.0f - (1.0f - k) * (1.0f - k) * (1.0f - k);
            const Vec2 from{c.x - size * 4.0f, c.y - size * 1.0f}, to{c.x + size * 0.6f, c.y + size * 0.15f};
            const Vec2 at = from + (to - from) * p + Vec2{std::sin(t * 0.8f), std::cos(t * 0.6f)} * (size * 0.08f);
            const float deg = std::atan2(to.y - from.y, to.x - from.x) * 180.0f / kPi, fade = std::min(1.0f, t * 3.0f);
            img(r, "ui/events/star.png", c, size * 1.4f, size * 1.4f, 0.35f * in, t * 10.0f, Color::white(), BlendMode::Additive);
            img(r, "ui/events/comet.png", {at.x - size * 0.9f, at.y - size * 0.22f}, size * 4.5f, size * 1.5f, fade * in, deg, Color::white(),
                BlendMode::Additive);
            return;
        }
        if (k == "festival" || k == "bonus_weekend") {  // fireworks, one after the other (and the bonus's coin turning)
            const Color cols[] = {{255, 214, 90, 255}, {255, 110, 180, 255}, {120, 220, 255, 255}, {170, 255, 140, 255}};
            for (int b = 0; b < 4; ++b) {
                const float w = frac(t * 0.55f + static_cast<float>(b) * 0.25f);
                const Vec2 at{c.x + size * 1.7f * std::cos(static_cast<float>(b) * 2.1f), c.y + size * 0.8f * std::sin(static_cast<float>(b) * 1.7f)};
                const float sz = size * (0.6f + 2.4f * (1.0f - (1.0f - w) * (1.0f - w)));
                img(r, "ui/events/firework.png", at, sz, sz, (1.0f - w) * in, static_cast<float>(b) * 40.0f, cols[b], BlendMode::Additive);
            }
            if (k == "bonus_weekend") {
                const float sz = size * 1.8f * ease;
                img(r, "ui/events/coin.png", {c.x, c.y + std::sin(t * 2.0f) * size * 0.08f}, sz * std::max(0.08f, std::abs(std::cos(t * 1.6f))), sz,
                    in);
            }
            return;
        }
        // star_shower and every other kind: shooting stars over a turning star
        img(r, "ui/events/star.png", c, size * 2.8f * ease, size * 2.8f * ease, in, t * 6.0f, Color::white(), BlendMode::Additive);
        for (int i = 0; i < 6; ++i) {
            const float p = frac(t * 0.45f + static_cast<float>(i) / 6.0f);
            const Vec2 at{c.x - size * 3.6f + size * static_cast<float>(i) * 1.3f + size * 2.2f * p, c.y - size * 1.9f + size * 2.8f * p};
            img(r, "ui/events/shooting_star.png", at, size * 2.0f, size * 0.38f, std::min(1.0f, (1.0f - p) * 2.0f) * in, 52.0f, Color::white(),
                BlendMode::Additive);
        }
    }

    GameServices& g_;
    LiveEvent e_;
    CompanionPose pose_;
    bool egg_ = false, focused_ = false;
    float t_ = 0.0f;
};

}  // namespace

std::unique_ptr<Scene> makeEventIntro(GameServices& g, const LiveEvent& e) { return std::make_unique<EventIntroScene>(g, e); }

bool openEventIntroIfDue(GameServices& g) {
    Scene* top = g.app.topScene();
    if (!top || g.app.transitioning() || g.app.stackChangePending() || g.ui.editingText()) return false;
    // A menu (with no level, coop game or raid under it), or the end of a run (its results, over the level just finished).
    const int moment = top->announcementMoment();
    if (moment == 0 || (moment == 1 && (g.app.anySceneHoldsNotifications() || g.keptGame))) return false;
    const LiveEvent* e = g.liveEvents.unseen(g.progression.eventIntros, static_cast<int64_t>(std::time(nullptr)));
    if (!e) return false;
    auto& seen = g.progression.eventIntros;
    seen.push_back(e->id);
    while (seen.size() > Progression::kIntroEventsKept) seen.erase(seen.begin());
    g.progression.save();
    g.app.pushScene(std::make_unique<EventIntroScene>(g, *e));
    return true;
}

}  // namespace cosmic
