// 2.170: the introduction of an event of Cosmic Online that has just begun (docs/online/EVENTS.md « Introduction »):
// an animation of its kind (shooting stars, fireworks, an eclipse, a comet, a boss's shock waves, the mystery egg…),
// « NOUVEL ÉVÉNEMENT », its title and text as the site gave them, the time left, then « Continuer ». Shown once per
// event (Progression::eventIntros), at a menu or at the end of a run (Scene::announcementMoment: never during a
// level, a coop game or a raid still being played). An event that ended before is never shown. Display only.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "game/companion/Companion.h"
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
        Renderer& r = ui.r();  // set by begin()
        ui.pushId("event_intro");
        const float W = ui.screenW(), H = ui.screenH(), u = std::min(W, H);
        r.fillRect({0, 0, W, H}, Color{4, 6, 14, static_cast<uint8_t>(225.0f * std::min(1.0f, t_ / 0.4f))});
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
        const float whenY = buttonY - ui.s(14) - ui.s(wf) * 1.2f;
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

        bool leave = false;
        if (t_ >= kSkip) {
            if (!focused_) ui.setFocus("event_intro/ok"), focused_ = true;
            UIContext::ButtonStyle st;
            st.primary = true;
            const float bw = std::max(ui.s(220), ui.text().measure("Continuer", FontFace::Bold, ui.s(20)).x + ui.s(60));
            leave = ui.button("ok", {W * 0.5f - bw * 0.5f, buttonY, bw, bh}, "Continuer", st) || ui.backPressed();
        }
        ui.popId();
        ui.end();
        if (leave) g_.app.popScene();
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

    /// The animation of the event's kind around `c`.
    void drawEmblem(Renderer& r, Vec2 c, float size) {
        const float in = std::clamp(t_ / 0.9f, 0.0f, 1.0f), t = t_;
        const std::string& k = e_.kind;
        if (k == "mystery_egg" && egg_) {
            const float y = c.y - size * 2.0f * (1.0f - in) * (1.0f - in);
            r.drawGlow({c.x, y}, size * 2.6f, pose_.glow.withAlphaF(0.25f * in));
            CompanionPose p = pose_;
            p.hatch = 0.12f + 0.08f * std::sin(t * 3.0f);
            drawCompanion(r, {c.x + std::sin(t * 30.0f) * size * 0.03f * in, y}, size * 1.3f, p, t);
            return;
        }
        if (k == "eclipse") {  // the moon slides over the sun, its corona lights up
            r.drawGlow(c, size * 3.0f, Color{255, 190, 90, 255}.withAlphaF(0.35f * in));
            r.fillCircle(c, size, Color{255, 214, 120, 255});
            const float cover = std::clamp((t - 0.3f) / 1.4f, 0.0f, 1.0f);
            r.drawRing(c, size * (1.08f + 0.05f * std::sin(t * 2.0f)), size * 0.1f, Color{255, 240, 200, 255}.withAlphaF(cover));
            r.fillCircle({c.x + size * 2.2f * (1.0f - cover), c.y - size * 0.4f * (1.0f - cover)}, size * 1.02f, Color{10, 10, 22, 255});
            return;
        }
        if (k == "wandering_boss") {  // a red heart and its shock waves
            for (int i = 0; i < 3; ++i) {
                const float w = frac(t * 0.6f + static_cast<float>(i) / 3.0f);
                r.drawRing(c, size * (0.6f + 2.2f * w), size * 0.08f, Color{255, 70, 60, 255}.withAlphaF(0.7f * (1.0f - w) * in));
            }
            r.drawGlow(c, size * 2.2f, Color{255, 50, 40, 255}.withAlphaF(0.4f * in));
            r.fillCircle(c, size * (0.55f + 0.06f * std::sin(t * 6.0f)) * in, Color{120, 10, 20, 255});
            r.fillCircle(c, size * 0.22f * in, Color{255, 120, 80, 255});
            return;
        }
        if (k == "comet") {  // a comet across, its tail behind it
            const float p = frac(t * 0.35f), x = c.x - size * 4.0f + size * 8.0f * p, y = c.y - size * 1.2f + size * 2.4f * p;
            for (int i = 12; i >= 0; --i) {
                const float d = static_cast<float>(i) * size * 0.22f;
                r.drawGlow({x - d * 0.95f, y - d * 0.3f}, size * (0.7f - 0.045f * static_cast<float>(i)), Color{140, 220, 255, 255}.withAlphaF(0.3f * in));
            }
            r.fillCircle({x, y}, size * 0.28f, Color{230, 250, 255, 255}.withAlphaF(in));
            return;
        }
        if (k == "festival" || k == "bonus_weekend") {  // fireworks, one after the other
            const Color cols[] = {{255, 214, 90, 255}, {255, 110, 180, 255}, {120, 220, 255, 255}, {170, 255, 140, 255}};
            for (int b = 0; b < 4; ++b) {
                const float w = frac(t * 0.55f + static_cast<float>(b) * 0.25f);
                const Vec2 at{c.x + size * 1.6f * std::cos(static_cast<float>(b) * 2.1f), c.y + size * 0.7f * std::sin(static_cast<float>(b) * 1.7f)};
                for (int i = 0; i < 14; ++i) {
                    const float ang = static_cast<float>(i) * 2.0f * kPi / 14.0f;
                    r.fillCircle(at + Vec2{std::cos(ang), std::sin(ang)} * (size * 1.3f * w), size * 0.07f, cols[b].withAlphaF((1.0f - w) * in));
                }
            }
            return;
        }
        // star_shower and every other kind: shooting stars over a glowing star
        r.drawGlow(c, size * 2.4f, Color{150, 200, 255, 255}.withAlphaF(0.35f * in));
        for (int i = 0; i < 6; ++i) {
            const float p = frac(t * 0.5f + static_cast<float>(i) / 6.0f);
            const Vec2 from{c.x - size * 3.5f + size * static_cast<float>(i) * 1.3f, c.y - size * 1.8f};
            const Vec2 head = from + Vec2{size * 2.0f, size * 2.6f} * p;
            r.drawLine(head - Vec2{size * 0.6f, size * 0.78f}, head, Color{220, 235, 255, 255}.withAlphaF((1.0f - p) * in), size * 0.04f);
        }
        for (int i = 0; i < 5; ++i) {
            const float a0 = -kPi / 2 + static_cast<float>(i) * 2.0f * kPi / 5.0f, a1 = a0 + kPi / 5.0f;
            r.fillTriangle(c, c + Vec2{std::cos(a0), std::sin(a0)} * size * in, c + Vec2{std::cos(a1), std::sin(a1)} * size * 0.45f * in, kGold);
            r.fillTriangle(c, c + Vec2{std::cos(a1), std::sin(a1)} * size * 0.45f * in,
                           c + Vec2{std::cos(a1 + kPi / 5.0f), std::sin(a1 + kPi / 5.0f)} * size * in, kGold);
        }
    }

    GameServices& g_;
    LiveEvent e_;
    CompanionPose pose_;
    bool egg_ = false, focused_ = false;
    float t_ = 0.0f;
};

}  // namespace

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
