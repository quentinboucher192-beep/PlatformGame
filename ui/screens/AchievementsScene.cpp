// Main menu → Succès: every achievement of the game in a star system (2.153). The sun holds
// the stars obtained; each category is a planet on its orbit, its ring filling up with its
// stars; each achievement is a moon around it, on the ring of its difficulty (1 star next to
// the planet, 5 outside); threads link an achievement to the ones it opens. Seen from the side,
// above; a planet chosen is looked at closer; « Visiter » gives Nova to pilot between them, the
// mission in reach shown. A list view shows them all as text.
// Everything shown comes from the player's own saves (game/achievements/Achievements.h).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "game/GameServices.h"
#include "game/achievements/AchievementSuggestions.h"
#include "game/content/CreaturePlaces.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/screens/MenuBackground.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/StatisticsArt.h"
#include "ui/widgets/Glyphs.h"

namespace cosmic {

namespace {

constexpr float kPi = 3.14159265f;

/// Never below 11.5 pixels (small windows): below, the font loses its spaces.
float fz(const UIContext& ui, float size) { return std::max(size, 11.5f / ui.s(1.0f)); }

std::string dateFr(const std::string& d) {
    // FileUtil::nowString(): "YYYY-MM-DD HH:MM".
    if (d.size() < 16) return d;
    return d.substr(8, 2) + "/" + d.substr(5, 2) + "/" + d.substr(0, 4) + " à " + d.substr(11, 5);
}

std::string thousands(int64_t v) {
    std::string s = std::to_string(v), out;
    int n = 0;
    for (auto it = s.rbegin(); it != s.rend(); ++it) {
        if (n && n % 3 == 0) out.insert(out.begin(), ' ');
        out.insert(out.begin(), *it);
        ++n;
    }
    return out;
}

/// A five-pointed star (filled, or its outline).
void drawStar(Renderer& r, Vec2 c, float radius, Color col, bool filled) {
    Vec2 pts[10];
    for (int i = 0; i < 10; ++i) {
        float a = -kPi / 2.0f + static_cast<float>(i) * kPi / 5.0f;
        float rr = i % 2 == 0 ? radius : radius * 0.45f;
        pts[i] = {c.x + std::cos(a) * rr, c.y + std::sin(a) * rr};
    }
    for (int i = 0; i < 10; ++i) {
        if (filled) r.fillTriangle(c, pts[i], pts[(i + 1) % 10], col);
        else r.drawLine(pts[i], pts[(i + 1) % 10], col, std::max(1.0f, radius * 0.14f));
    }
}

/// `stars` filled stars out of 5, from `left` (returns the width used).
float drawStarRow(Renderer& r, Vec2 left, float size, int stars, Color on, Color off) {
    float step = size * 1.15f;
    for (int i = 0; i < 5; ++i) drawStar(r, {left.x + size * 0.5f + i * step, left.y}, size * 0.5f, i < stars ? on : off, i < stars);
    return step * 4.0f + size;
}

/// A point of the star system (world units).
struct V3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    V3 operator+(V3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    V3 operator-(V3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    V3 operator*(float k) const { return {x * k, y * k, z * k}; }
};
float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float len3(V3 a) { return std::sqrt(dot3(a, a)); }
V3 norm3(V3 a) {
    const float l = len3(a);
    return l > 1e-6f ? a * (1.0f / l) : V3{0.0f, 0.0f, 1.0f};
}
V3 cross3(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

/// The camera of the star system: it turns around `target` (yaw), looks down on it (pitch),
/// from `dist`; a perspective of focal length `focal` (pixels).
struct SystemCamera {
    V3 target;
    float yaw = 0.5f, pitch = 0.68f, dist = 300.0f;
    V3 eye, fwd, right, up;
    Vec2 center;
    float focal = 600.0f;
    void prepare(Vec2 c, float f) {
        center = c;
        focal = f;
        eye = target + V3{std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw)} * dist;
        fwd = norm3(target - eye);
        right = norm3(cross3(fwd, V3{0.0f, 1.0f, 0.0f}));
        up = cross3(right, fwd);
    }
    /// Where `p` is on screen, its scale (pixels per world unit there) and depth; false behind the eye.
    bool project(V3 p, Vec2& out, float& scale, float& depth) const {
        const V3 v = p - eye;
        depth = dot3(v, fwd);
        if (depth < 0.5f) return false;
        scale = focal / depth;
        out = {center.x + dot3(v, right) * scale, center.y - dot3(v, up) * scale};
        return true;
    }
    /// Where the ray under the screen point `s` meets the plane y = `h`; false when it does not.
    bool onPlane(Vec2 s, float h, V3& out) const {
        const V3 d = fwd + right * ((s.x - center.x) / focal) - up * ((s.y - center.y) / focal);
        if (d.y > -1e-4f) return false;
        out = eye + d * ((h - eye.y) / d.y);
        return true;
    }
};

class AchievementsScene : public Scene {
public:
    // 2.149: a « moment sûr » for the modal « Nouvelles textures » (assetovr::safeScreens).
    const char* safeMomentName() const override { return "achievements"; }
    explicit AchievementsScene(GameServices& g, bool fromPause = false) : g_(g), fromPause_(fromPause) {}

    void onEnter() override {
        bg_.init(g_);
        g_.checkAchievements();
        inputs_ = g_.achievementInputs();
        // Suggestions (2.52): where each boss is fought is read from the levels on a worker
        // thread (ready at once after a first visit).
        atlas_ = officialCreatureAtlas(g_.content);
        computeSuggestions();
        const auto& all = g_.achievementCatalog.achievements();
        // 2.84: the unlocks new since the last visit (banner, pills, glows), oldest first.
        for (const std::string& id : g_.achievements.unseen())
            for (size_t i = 0; i < all.size(); ++i)
                if (all[i].id == id) fresh_.push_back(static_cast<int>(i));
        // First focus: the first achievement still to get (or the first one).
        for (size_t i = 0; i < all.size(); ++i)
            if (!g_.achievements.unlocked(all[i].id) && g_.achievements.available(all[i])) {
                selected_ = static_cast<int>(i);
                break;
            }
        if (fromPause_ || g_.onlineOpen == "ach-suggestions") {
            // Over a paused run, or automated screenshots (--achievements suggestions).
            if (!fromPause_) g_.onlineOpen.clear();
            view_ = 2;
            g_.ui.setFocus(suggestions_.empty() ? "ach/back" : "ach/sg0");
            return;
        }
        // Automated screenshots: "ach:<id>" selects it, "ach-list" opens the list.
        if (g_.onlineOpen.rfind("ach:", 0) == 0) {
            std::string id = g_.onlineOpen.substr(4);
            for (size_t i = 0; i < all.size(); ++i)
                if (all[i].id == id) selected_ = static_cast<int>(i);
            g_.onlineOpen.clear();
        } else if (g_.onlineOpen.rfind("ach-zoom:", 0) == 0) {
            std::string id = g_.onlineOpen.substr(9);
            for (size_t i = 0; i < all.size(); ++i)
                if (all[i].id == id) selected_ = static_cast<int>(i);
            centerOn_ = selected_;
            g_.onlineOpen.clear();
        } else if (g_.onlineOpen.rfind("ach-visit", 0) == 0) {  // --achievements visit[:<id>]: Nova next to the sun, or to that moon
            const std::string id = g_.onlineOpen.size() > 10 ? g_.onlineOpen.substr(10) : "";
            g_.onlineOpen.clear();
            buildSystem();
            mode_ = Mode::Visit;
            nova_ = {0.0f, 0.0f, kSunR + 3.0f};
            for (size_t i = 0; i < all.size(); ++i)
                if (all[i].id == id) {
                    selected_ = static_cast<int>(i);
                    placeBodies();
                    nova_ = moons_[i].p + V3{std::sin(kYaw), 0.0f, std::cos(kYaw)} * 0.7f;
                }
            g_.ui.setFocus("ach/fly");
            return;
        } else if (g_.onlineOpen == "ach-list") {
            view_ = 1;
            g_.onlineOpen.clear();
        } else if (g_.onlineOpen.rfind("ach-list:", 0) == 0) {
            // The list, scrolled to this achievement (--online-open ach-list:<id>).
            std::string id = g_.onlineOpen.substr(9);
            for (size_t i = 0; i < all.size(); ++i)
                if (all[i].id == id) selected_ = static_cast<int>(i);
            view_ = 1;
            g_.onlineOpen.clear();
            g_.ui.setFocus("ach/l" + std::to_string(selected_));
            return;
        }
        if (!fresh_.empty()) {  // 2.84: the first new one chosen, its planet looked at
            freshAt_ = 0;
            selected_ = fresh_.front();
            centerOn_ = selected_;
        }
        buildSystem();
        if (centerOn_ >= 0) g_.ui.setFocus("ach/n" + std::to_string(selected_));
        else g_.ui.setFocus("ach/p" + std::to_string(place_.empty() ? 0 : place_[static_cast<size_t>(selected_)].cat));
    }

    void onExit() override {
        // 2.84: what was new was shown on this visit (the banner, the pills, the glows): seen once it is left.
        if (g_.achievements.unseen().empty()) return;
        const std::vector<std::string> ids = g_.achievements.unseen();
        for (const std::string& id : ids) g_.achievements.markSeen(id);
        g_.achievements.save();
    }

    void update(float dt) override {
        t_ += dt;
        bg_.update(dt);
        if (flashT_ > 0.0f) flashT_ -= dt;
        refresh_ -= dt;
        if (refresh_ <= 0.0f) {  // the counters move only between runs; a slow refresh is enough
            inputs_ = g_.achievementInputs();
            refresh_ = 2.0f;
        }
        // The bosses' levels known: the suggestions are computed again, but never under the
        // player's eyes (when the tab is not shown; else the next time it is opened).
        if (!atlas_) {
            atlas_ = officialCreatureAtlas(g_.content);
            if (atlas_) suggestionsStale_ = true;
        }
        if (suggestionsStale_ && view_ != 2) computeSuggestions();
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        bg_.render(g_, 0.7f);
        ui.pushId("ach");
        const float W = ui.screenW(), H = ui.screenH(), m = ui.s(48);
        const AchievementCatalog& cat = g_.achievementCatalog;
        Rect back{W - m - ui.s(180), ui.s(30), ui.s(180), ui.s(46)};
        bool leave = cframe::back(ui, "back", back);
        Rect tabs{back.x - ui.s(20) - ui.s(450), ui.s(30), ui.s(450), ui.s(46)};
        cframe::title(ui, "SUCCÈS", {m, ui.s(52)}, 40, Align::Left, VAlign::Middle, tabs.x - m - ui.s(20));
        int view = view_;
        if (cframe::tabs(ui, "view", tabs, {"Système", "Liste", "Suggestions"}, view)) {
            view_ = view;
            if (view_ == 2 && suggestionsStale_) computeSuggestions();  // opened again: up to date
        }
        // « NOUVEAU » on the Suggestions tab (2.52): gone once the tab is opened.
        if (ui.isNew("achievements.suggestions")) {
            if (view_ == 2 && ui.featureSeen) ui.featureSeen("achievements.suggestions");
            if (ui.isNew("achievements.suggestions")) ui.drawNewPill(tabs.right() - ui.s(10), tabs.y, true);
        }
        drawSummary({m, ui.s(96), W - 2 * m, ui.s(50)});
        float top = ui.s(166);
        if (!fresh_.empty()) {  // 2.84: the unlocks new since the last visit, under the counters
            const Rect banner = freshBanner();
            drawFresh(banner);
            top = banner.bottom() + ui.s(12);
        }
        if (cat.achievements().empty()) {
            ui.label("Le catalogue des succès est introuvable (data/achievements).", {W * 0.5f, H * 0.5f}, 22, ui.theme().danger,
                     Align::Center, FontFace::Body, VAlign::Middle);
        } else {
            const float bottom = H - ui.s(62);
            if (view_ == 0) {
                const Rect sys{m, top, W - 2 * m - W * 0.4f - ui.s(24), bottom - top};
                drawSystem(sys);
                drawDetail({sys.right() + ui.s(24), top, W - m - sys.right() - ui.s(24), bottom - top});
            } else if (view_ == 1) {
                drawList({m, top, W - 2 * m, bottom - top});
            } else {
                drawSuggestions({m, top, W - 2 * m, bottom - top});
            }
            // Category jumps (LB / RB, Q / E).
            InputManager& in = g_.app.input();
            if (ui.acceptsInput() && view_ == 0 && (in.menuPressed(Action::MenuTabPrev) || in.menuPressed(Action::MenuTabNext)))
                jumpCategory(in.menuPressed(Action::MenuTabNext) ? 1 : -1);
        }
        // Footer hints.
        float fy = H - ui.s(30), fx = m;
        // On a planet, in a visit and in the list, Valider follows the achievement chosen (or stops).
        const bool whole = view_ == 0 && mode_ == Mode::Overview;
        fx += Glyphs::drawHint(ui, Action::MenuConfirm, view_ == 2 ? "Choisir" : whole ? "Voir la planète" : "Suivre / ne plus suivre", {fx, fy}, ui.s(30)) +
              ui.s(36);
        if (view_ == 0) fx += Glyphs::drawHint(ui, Action::MenuTabNext, "Catégorie suivante", {fx, fy}, ui.s(30)) + ui.s(36);
        const char* backText = view_ != 0 || whole ? "Retour" : mode_ == Mode::Visit ? "Terminer la visite" : "Vue d'ensemble";
        fx += Glyphs::drawHint(ui, Action::MenuBack, backText, {fx, fy}, ui.s(30)) + ui.s(36);
        if (view_ == 0 && !cat.achievements().empty()) drawZoomControls(fx, fy);
        // Back from a planet or a visit: to the whole system (the button « Retour » still leaves).
        if (!leave && view_ == 0 && !whole && ui.backPressed()) {
            stepBack();
        } else if (leave || ui.backPressed()) {
            if (fromPause_) g_.app.popScene();  // back to the paused run
            else g_.app.switchScene(makeMainMenu(g_), 0.3f);
        }
        ui.popId();
        ui.end();
    }

private:
    const AchievementDef& sel() const {
        const auto& all = g_.achievementCatalog.achievements();
        return all[static_cast<size_t>(std::clamp(selected_, 0, static_cast<int>(all.size()) - 1))];
    }
    Color colorOf(const std::string& category) const {
        const AchievementCategory* c = g_.achievementCatalog.category(category);
        return c ? c->color : g_.ui.theme().accent;
    }

public:
    /// 2.84: the banner of the unlocks new since the last visit (under the counters, above the views).
    Rect freshBanner() const {
        const UIContext& ui = g_.ui;
        const float m = ui.s(48);
        return {m, ui.s(156), ui.screenW() - 2 * m, ui.s(84)};
    }
    struct FreshLayout {
        Rect see;                 // « Voir les nouveaux »
        Rect head;                // « Nouveaux succès depuis votre dernière visite : N » (fitted: `headFont`)
        float headFont = 20.0f;
        std::string headText;
        std::vector<Rect> chips;  // the names shown, in order
        std::vector<std::string> chipText;
        float chipFont = 15.0f;
        Rect more;                // « +K »: the ones beyond the room (empty: none)
        std::string moreText;
    };
    /// Where each piece of the banner `r` goes: one after the other, each fitted or shortened.
    FreshLayout layoutFresh(const Rect& r) const {
        UIContext& ui = g_.ui;
        const auto& all = g_.achievementCatalog.achievements();
        FreshLayout L;
        const float pad = ui.s(18);
        const float vw = std::max(ui.s(150), ui.text().measure("Voir les nouveaux", FontFace::Bold, ui.s(20)).x + ui.s(48));
        L.see = {r.right() - pad - vw, r.center().y - ui.s(22), vw, ui.s(44)};
        const float x0 = r.x + pad, right = L.see.x - ui.s(20), room = right - x0;
        const std::string head = "Nouveaux succès depuis votre dernière visite : " + std::to_string(fresh_.size());
        L.headFont = ui.fitFont(head, FontFace::Bold, 20, room, 0.55f);
        L.headText = ui.elide(head, FontFace::Bold, L.headFont, room);
        const float hh = ui.text().measure(L.headText, FontFace::Bold, ui.s(L.headFont)).y;
        L.head = {x0, r.y + ui.s(24) - hh * 0.5f, ui.text().measure(L.headText, FontFace::Bold, ui.s(L.headFont)).x, hh};
        const float ch = ui.s(30), cy = r.bottom() - ui.s(10) - ch, gap = ui.s(8);
        L.chipFont = fz(ui, 15);
        const float cf = L.chipFont;
        float x = x0;
        for (size_t k = 0; k < fresh_.size(); ++k) {
            const AchievementDef& a = all[static_cast<size_t>(fresh_[k])];
            const size_t after = fresh_.size() - k - 1;  // room kept for « +K » of the ones after it
            const float moreW = after > 0 ? ui.text().measure("+" + std::to_string(after), FontFace::Bold, ui.s(cf)).x + gap : 0.0f;
            const float avail = right - x - moreW;
            float cw = std::min(ui.s(280), ui.text().measure(a.name, FontFace::Bold, ui.s(cf)).x + ui.s(32));
            if (cw > avail) {
                if (avail < ui.s(90)) {  // no room for this one: counted with the rest
                    L.moreText = "+" + std::to_string(fresh_.size() - k);
                    const Vec2 ms = ui.text().measure(L.moreText, FontFace::Bold, ui.s(cf));
                    L.more = {x, cy + (ch - ms.y) * 0.5f, ms.x, ms.y};
                    break;
                }
                cw = avail;
            }
            L.chips.push_back({x, cy, cw, ch});
            L.chipText.push_back(ui.elide(a.name, FontFace::Bold, cf, cw - ui.s(24)));
            x += cw + gap;
        }
        return L;
    }
    /// The unlocks new since the last visit (catalogue indices), oldest first.
    const std::vector<int>& fresh() const { return fresh_; }

private:
    /// 2.84: « Nouveaux succès depuis votre dernière visite : N », their names in a row (each one shows it; the
    /// ones beyond the room counted in « +K ») and « Voir les nouveaux » (the next one, in turn).
    void drawFresh(const Rect& r) {
        UIContext& ui = g_.ui;
        const Color gold{255, 205, 110, 255};
        cframe::panel(ui, r, true, 12);
        ui.r().drawRoundedRect(r, ui.s(12), gold.withAlphaF(0.5f + 0.25f * std::sin(t_ * 3.0f)), std::max(1.0f, ui.s(2.0f)));
        const FreshLayout L = layoutFresh(r);
        UIContext::ButtonStyle vs;
        vs.primary = true;
        vs.small = true;
        if (cframe::button(ui, "fresh/see", L.see, "Voir les nouveaux", vs)) showFresh(static_cast<size_t>(freshAt_ + 1));
        ui.label(L.headText, {L.head.x, L.head.center().y}, L.headFont, gold, Align::Left, FontFace::Bold, VAlign::Middle);
        UIContext::ButtonStyle cs;
        cs.small = true;
        cs.fontSize = L.chipFont;
        for (size_t k = 0; k < L.chips.size(); ++k)
            if (cframe::button(ui, "fresh/c" + std::to_string(k), L.chips[k], L.chipText[k], cs)) showFresh(k);
        if (!L.moreText.empty()) ui.label(L.moreText, {L.more.x, L.more.center().y}, L.chipFont, gold, Align::Left, FontFace::Bold, VAlign::Middle);
    }

    /// 2.84: the `k`-th new unlock chosen (in turn), its moon (system) or its row (list) focused; called in « ach ».
    void showFresh(size_t k) {
        if (fresh_.empty()) return;
        freshAt_ = static_cast<int>(k % fresh_.size());
        selected_ = fresh_[static_cast<size_t>(freshAt_)];
        if (view_ == 2) view_ = 0;
        centerOn_ = selected_;
        g_.ui.setFocus((view_ == 1 ? "l" : "n") + std::to_string(selected_));
    }

    void drawSummary(const Rect& r) {
        UIContext& ui = g_.ui;
        if (flashT_ > 0.0f) {
            // A message about « Suivre » (the limit of 5...) takes the place of the counters for
            // a few seconds: it covers nothing.
            ui.r().fillRoundedRect(r, ui.s(10), Color{40, 26, 8, 235});
            ui.r().drawRoundedRect(r, ui.s(10), ui.theme().warm.withAlphaF(0.8f), std::max(1.0f, ui.s(1.5f)));
            const float room = r.w - ui.s(36);
            const float f = std::max(ui.fitFont(flash_, FontFace::Bold, 19, room, 0.7f), 11.5f / ui.s(1.0f));
            ui.label(ui.elide(flash_, FontFace::Bold, f, room), r.center(), f, ui.theme().warm, Align::Center, FontFace::Bold, VAlign::Middle);
            return;
        }
        const AchievementCatalog& cat = g_.achievementCatalog;
        int stars = g_.achievements.stars(cat), total = cat.totalStars();
        int got = 0, full = 0;
        for (const auto& a : cat.achievements()) got += g_.achievements.unlocked(a.id) ? 1 : 0;
        for (const auto& c : cat.categories()) {
            bool all = true;
            for (const auto& a : cat.achievements())
                if (a.category == c.id && !g_.achievements.unlocked(a.id)) all = false;
            full += all ? 1 : 0;
        }
        struct Chip {
            std::string label, value;
            Color c;
        };
        Chip chips[3] = {{"Étoiles", std::to_string(stars) + " / " + std::to_string(total), Color{255, 214, 90, 255}},
                         {"Succès obtenus", std::to_string(got) + " / " + std::to_string(cat.achievements().size()), ui.theme().accent},
                         {"Catégories complètes", std::to_string(full) + " / " + std::to_string(cat.categories().size()), ui.theme().success}};
        float gap = ui.s(14), cw = (r.w - gap * 2) / 3.0f;
        for (int i = 0; i < 3; ++i) {
            Rect c{r.x + i * (cw + gap), r.y, cw, r.h};
            ui.r().fillRoundedRect(c, ui.s(10), Color{10, 16, 34, 220});
            ui.r().drawRoundedRect(c, ui.s(10), chips[i].c.withAlphaF(0.5f), std::max(1.0f, ui.s(1.2f)));
            float x = c.x + ui.s(14);
            if (i == 0) {
                drawStar(ui.r(), {x + ui.s(11), c.center().y}, ui.s(11), chips[i].c, true);
                x += ui.s(30);
            }
            float lw = ui.fitFont(chips[i].label, FontFace::Body, 16, cw * 0.5f);
            ui.label(chips[i].label, {x, c.center().y}, lw, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
            ui.label(chips[i].value, {c.right() - ui.s(14), c.center().y}, ui.fitFont(chips[i].value, FontFace::Bold, 24, cw * 0.38f),
                     chips[i].c, Align::Right, FontFace::Bold, VAlign::Middle);
        }
    }

    // ------------------------------------------------------------ the star system (2.153)

    /// Where everything is (world units; the orbits' plane is x / z, y goes up): the sun at the
    /// centre, a planet per category on its orbit, a moon per achievement around its planet, on
    /// the ring of its difficulty (1 star next to the planet, 5 stars outside).
    static constexpr float kSunR = 3.4f, kOrbit0 = 13.0f, kOrbitStep = 11.0f, kRing0 = 0.55f, kRingStep = 0.55f;
    static constexpr float kNovaY = 0.6f;    // Nova flies a little above the plane
    static constexpr float kNovaR = 0.12f;   // and is tiny: a planet is ten times her size
    static constexpr float kReach = 3.0f;    // a moon this close to Nova: its mission is shown
    static constexpr float kMinZoom = 0.4f, kMaxZoom = 4.0f;
    static constexpr float kYaw = 0.5f, kPitch = 0.68f;  // the view on entering: from the side, above

    enum class Mode { Overview, Planet, Visit };

    struct Body {
        V3 p;               // in the world
        Vec2 s;             // on screen
        float px = 0.0f;    // radius on screen
        float depth = 0.0f;
        bool seen = false;  // in front of the camera
    };
    struct MoonPlace {
        int cat = 0, ring = 1, k = 0, n = 1;  // its planet, ring (= stars), rank on the ring, moons on the ring
    };

    void buildSystem() {
        const AchievementCatalog& cat = g_.achievementCatalog;
        const auto& all = cat.achievements();
        const size_t nc = cat.categories().size();
        place_.assign(all.size(), MoonPlace{});
        planetR_.assign(nc, 1.0f);
        std::vector<int> stars(nc, 0);
        std::vector<std::array<int, 6>> count(nc, std::array<int, 6>{});
        for (size_t i = 0; i < all.size(); ++i) {
            const int ci = categoryIndex(all[i].category), st = std::clamp(all[i].stars, 1, 5);
            place_[i] = {ci, st, count[static_cast<size_t>(ci)][static_cast<size_t>(st)]++, 1};
            stars[static_cast<size_t>(ci)] += all[i].stars;
        }
        for (MoonPlace& m : place_) m.n = std::max(1, count[static_cast<size_t>(m.cat)][static_cast<size_t>(m.ring)]);
        for (size_t ci = 0; ci < nc; ++ci) planetR_[ci] = std::clamp(0.95f + 0.55f * std::sqrt(static_cast<float>(stars[ci]) / 140.0f), 0.95f, 1.6f);
        planets_.assign(nc, Body{});
        moons_.assign(all.size(), Body{});
        // Their faces (tools/assetgen/environment/achievements.py), lit here from the sun.
        ResourceManager& res = g_.app.resources();
        planetTex_.clear();
        for (const AchievementCategory& k : cat.categories()) planetTex_.push_back(res.texture("ui/achievements/" + k.id + ".png", false));
        sunTex_ = res.texture("ui/achievements/sun.png", false);
        moonTex_.clear();
        for (const AchievementCategory& k : cat.categories()) moonTex_.push_back(res.texture("ui/achievements/moon_" + k.id + ".png", false));
        ringTex_ = res.texture("ui/achievements/ring.png", false);
        hazeTex_ = res.texture("ui/achievements/haze.png", false);
    }

    float orbitR(size_t ci) const { return kOrbit0 + kOrbitStep * static_cast<float>(ci); }
    float outerR() const { return orbitR(planets_.empty() ? 0 : planets_.size() - 1) + 5.0f; }
    float ringR(size_t ci, int ring) const { return planetR_[ci] + kRing0 + kRingStep * static_cast<float>(ring); }
    static float moonR(int stars) { return 0.17f + 0.03f * static_cast<float>(std::clamp(stars, 1, 5)); }

    /// Planets and moons where they are at this moment (slow orbits, the inner ones faster).
    void placeBodies() {
        for (size_t ci = 0; ci < planets_.size(); ++ci) {
            const float R = orbitR(ci);
            const float a = static_cast<float>(ci) * 2.39996f + 0.03f * std::pow(kOrbit0 / R, 1.5f) * t_;
            planets_[ci].p = {std::cos(a) * R, 0.0f, std::sin(a) * R};
        }
        for (size_t i = 0; i < moons_.size(); ++i) {
            const MoonPlace& m = place_[i];
            const size_t ci = static_cast<size_t>(m.cat);
            const float rr = ringR(ci, m.ring);
            const float a = static_cast<float>(m.k) * 2.0f * kPi / static_cast<float>(m.n) + static_cast<float>(m.ring) * 0.9f +
                            static_cast<float>(ci) * 0.4f + t_ * 0.2f / static_cast<float>(m.ring);
            moons_[i].p = planets_[ci].p + V3{std::cos(a) * rr, 0.0f, std::sin(a) * rr};
        }
    }

    /// The distance at which a circle of radius `R` around `c` (in the plane) fills the area.
    float fitDist(V3 c, float R, const Rect& area, float focal) const {
        SystemCamera k = cam_;
        k.target = c;
        k.dist = R * focal / (0.42f * std::max(1.0f, std::min(area.w, area.h)));
        for (int it = 0; it < 4; ++it) {
            k.prepare(area.center(), focal);
            float worst = 0.0f;
            for (int i = 0; i < 16; ++i) {
                const float a = static_cast<float>(i) * kPi / 8.0f;
                Vec2 s;
                float sc = 0.0f, d = 0.0f;
                if (!k.project(c + V3{std::cos(a) * R, 0.0f, std::sin(a) * R}, s, sc, d)) {
                    worst = 2.0f;
                    break;
                }
                worst = std::max({worst, std::abs(s.x - area.center().x) / (area.w * 0.46f), std::abs(s.y - area.center().y) / (area.h * 0.44f)});
            }
            if (worst <= 0.0f) break;
            k.dist *= worst;
        }
        return k.dist;
    }

    /// The first achievement of a category still to get (else its first one).
    int firstToGet(int ci) const {
        const auto& all = g_.achievementCatalog.achievements();
        int any = -1, locked = -1;
        for (size_t i = 0; i < all.size(); ++i) {
            if (place_[i].cat != ci) continue;
            if (any < 0) any = static_cast<int>(i);
            if (g_.achievements.unlocked(all[i].id)) continue;
            if (g_.achievements.available(all[i])) return static_cast<int>(i);
            if (locked < 0) locked = static_cast<int>(i);
        }
        return locked >= 0 ? locked : std::max(any, 0);
    }

    void enterPlanet(int ci) {
        mode_ = Mode::Planet;
        planet_ = ci;
        if (place_[static_cast<size_t>(selected_)].cat != ci) selected_ = firstToGet(ci);
        g_.ui.setFocus("n" + std::to_string(selected_));
    }
    void toOverview() {
        mode_ = Mode::Overview;
        g_.ui.setFocus("p" + std::to_string(place_[static_cast<size_t>(selected_)].cat));
    }
    /// « Visiter »: Nova appears next to the planet looked at (or to the sun), on the camera's side.
    void startVisit() {
        V3 from{0.0f, 0.0f, 0.0f};
        float off = kSunR + 3.0f;
        if (mode_ == Mode::Planet) {
            from = planets_[static_cast<size_t>(planet_)].p;
            off = planetR_[static_cast<size_t>(planet_)] + 1.6f;
        }
        V3 toCam = cam_.eye - from;
        toCam.y = 0.0f;
        nova_ = from + norm3(toCam) * off;
        novaVel_ = {};
        flying_ = false;
        flyMoon_ = -1;
        near_ = -1;
        trail_.clear();
        mode_ = Mode::Visit;
        g_.ui.setFocus("fly");
        g_.uiSound("ui_confirm", 0.5f);
    }
    /// The visit ends at the planet Nova is next to (else the whole system).
    void endVisit() {
        int best = -1;
        float bestD = 1e9f;
        for (size_t ci = 0; ci < planets_.size(); ++ci) {
            V3 d = planets_[ci].p - nova_;
            d.y = 0.0f;
            const float dd = len3(d);
            if (dd < ringR(ci, 5) + 2.5f && dd < bestD) {
                bestD = dd;
                best = static_cast<int>(ci);
            }
        }
        if (best >= 0) enterPlanet(best);
        else toOverview();
    }
    void stepBack() {
        if (mode_ == Mode::Visit) endVisit();
        else if (mode_ == Mode::Planet) toOverview();
    }

    /// The buttons at the top left of the system: « Vue d'ensemble », « Visiter » / « Terminer la visite ».
    struct ModeButton {
        std::string id, text;
        Rect r;
        bool primary = false;
    };
    std::vector<ModeButton> modeButtons(const Rect& area) const {
        UIContext& ui = g_.ui;
        std::vector<ModeButton> out;
        if (mode_ == Mode::Planet) out.push_back({"overview", "Vue d'ensemble", {}, false});
        if (mode_ == Mode::Visit) out.push_back({"endvisit", "Terminer la visite", {}, false});
        else out.push_back({"visit", "Visiter", {}, true});
        float x = area.x + ui.s(12);
        for (ModeButton& b : out) {
            const float w = std::min(ui.text().measure(b.text, FontFace::Bold, ui.s(fz(ui, 17))).x + ui.s(40), (area.right() - ui.s(12) - x));
            b.r = {x, area.y + ui.s(14), std::max(w, ui.s(60)), ui.s(40)};
            x = b.r.right() + ui.s(10);
        }
        return out;
    }

    /// Rotation (drag, right stick), zoom (wheel, = and −, the triggers); returns a click on the
    /// system itself (pressed and released there without moving).
    bool cameraInput(const Rect& area, bool overUi, float dt) {
        UIContext& ui = g_.ui;
        InputManager& in = g_.app.input();
        if (!ui.acceptsInput()) {
            dragging_ = false;
            return false;
        }
        const Vec2 m = in.mousePos();
        const bool over = area.contains(m) && !overUi;
        if (over && in.wheel() != 0.0f) zoom_ *= in.wheel() > 0.0f ? 1.15f : 1.0f / 1.15f;
        if (in.commandPressed(Action::ViewZoomIn)) zoom_ *= 1.25f;
        if (in.commandPressed(Action::ViewZoomOut)) zoom_ /= 1.25f;
        zoom_ *= std::exp((in.rightTrigger() - in.leftTrigger()) * dt * 1.6f);
        const Vec2 rs = in.rightStick();
        cam_.yaw += rs.x * dt * 2.0f;
        cam_.pitch -= rs.y * dt * 1.4f;
        bool click = false;
        if (over && in.mousePressed(SDL_BUTTON_LEFT)) {
            dragging_ = true;
            dragMoved_ = 0.0f;
            dragLast_ = m;
        }
        if (dragging_) {
            if (!in.mouseDown(SDL_BUTTON_LEFT)) {
                dragging_ = false;
                click = dragMoved_ <= ui.s(6) && over;
            } else {
                const Vec2 d = m - dragLast_;
                dragMoved_ += std::abs(d.x) + std::abs(d.y);
                if (dragMoved_ > ui.s(6)) {
                    cam_.yaw -= d.x * 0.0055f;
                    cam_.pitch += d.y * 0.004f;
                }
                dragLast_ = m;
            }
        }
        zoom_ = std::clamp(zoom_, kMinZoom, kMaxZoom);
        cam_.pitch = std::clamp(cam_.pitch, 0.22f, 1.45f);
        return click;
    }

    /// The moon under a screen point (the nearest), -1: none.
    int moonUnder(Vec2 m) const {
        int best = -1;
        float bestD = 1e9f;
        for (size_t i = 0; i < moons_.size(); ++i) {
            const Body& b = moons_[i];
            if (!b.seen) continue;
            const float d = (b.s - m).length();
            if (d < std::max(b.px + g_.ui.s(4), g_.ui.s(12)) && d < bestD) {
                bestD = d;
                best = static_cast<int>(i);
            }
        }
        return best;
    }

    /// Nova piloted (move keys, left stick: relative to the view), or flying to a point or a moon
    /// clicked; the nearest moon in reach becomes the achievement shown.
    void flyNova(float dt, bool clicked) {
        InputManager& in = g_.app.input();
        Vec2 mv = in.leftStick();
        if (in.held(Action::MoveLeft)) mv.x -= 1.0f;
        if (in.held(Action::MoveRight)) mv.x += 1.0f;
        if (in.held(Action::MoveUp)) mv.y -= 1.0f;
        if (in.held(Action::MoveDown)) mv.y += 1.0f;
        const float ml = mv.length();
        if (ml > 1.0f) mv = mv / ml;
        if (ml > 0.15f) {
            flying_ = false;
            flyMoon_ = -1;
        }
        if (clicked) {
            V3 p;
            if (int hit = moonUnder(in.mousePos()); hit >= 0) {
                flyMoon_ = hit;
                flying_ = true;
            } else if (cam_.onPlane(in.mousePos(), kNovaY, p)) {
                flyTo_ = p;
                flyMoon_ = -1;
                flying_ = true;
            }
        }
        const V3 fwd{-std::sin(cam_.yaw), 0.0f, -std::cos(cam_.yaw)}, right{std::cos(cam_.yaw), 0.0f, -std::sin(cam_.yaw)};
        V3 acc = right * mv.x + fwd * (-mv.y);
        if (flying_) {
            V3 to = (flyMoon_ >= 0 ? moons_[static_cast<size_t>(flyMoon_)].p : flyTo_) - nova_;
            to.y = 0.0f;
            const float d = len3(to);
            if (d < (flyMoon_ >= 0 ? 0.7f : 0.3f)) flying_ = false;
            else acc = norm3(to) * std::min(1.0f, d / 4.0f);
        }
        novaVel_ = novaVel_ + acc * (38.0f * dt);
        novaVel_ = novaVel_ * std::exp(-dt * 2.2f);
        nova_ = nova_ + novaVel_ * dt;
        nova_.y = 0.0f;
        // Inside the system, never through the sun.
        const float rr = std::hypot(nova_.x, nova_.z), maxR = outerR() + 6.0f, minR = kSunR + 1.2f;
        if (rr > maxR) nova_ = nova_ * (maxR / rr);
        else if (rr < minR) nova_ = rr > 1e-3f ? nova_ * (minR / rr) : V3{0.0f, 0.0f, minR};
        trailT_ += dt;
        if (trailT_ > 0.035f) {
            trailT_ = 0.0f;
            trail_.push_back(nova_);
            if (trail_.size() > 16) trail_.erase(trail_.begin());
        }
        // The mission within reach.
        int best = -1;
        float bestD = kReach;
        for (size_t i = 0; i < moons_.size(); ++i) {
            V3 d = moons_[i].p - nova_;
            d.y = 0.0f;
            const float dd = len3(d);
            if (dd < bestD) {
                bestD = dd;
                best = static_cast<int>(i);
            }
        }
        if (best >= 0 && best != near_) {
            selected_ = best;
            g_.uiSound("ui_move", 0.3f);
        }
        near_ = best;
    }

    /// A globe of radius `rad` at `c` as the camera sees it: its map `tex` (longitude across, latitude
    /// down) wrapped on it and turned by `spin` about the vertical, lit from `light` (a world direction)
    /// vertex by vertex, tinted by `col`; plain `col` without a map. The far side folds onto the rim.
    void sphere(Vec2 c, float rad, Color col, V3 light, float ambient, const TexturePtr& tex = nullptr, float spin = 0.0f) {
        Renderer& r = g_.ui.r();
        if (rad < 2.5f) {
            r.fillCircle(c, std::max(rad, 1.0f), col);
            return;
        }
        const V3 L{dot3(light, cam_.right), dot3(light, cam_.up), -dot3(light, cam_.fwd)};
        const int nl = rad > 40.0f ? 48 : rad > 12.0f ? 28 : 16, nb = nl / 2;  // meridians, parallels
        verts_.clear();
        idx_.clear();
        front_.clear();
        for (int j = 0; j <= nb; ++j) {
            const float lat = kPi * 0.5f - kPi * static_cast<float>(j) / static_cast<float>(nb);
            for (int i = 0; i <= nl; ++i) {
                const float lon = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(nl) - kPi + spin;
                const V3 n{std::cos(lat) * std::sin(lon), std::sin(lat), std::cos(lat) * std::cos(lon)};
                float x = dot3(n, cam_.right), y = dot3(n, cam_.up), z = -dot3(n, cam_.fwd);
                front_.push_back(z > 0.0f);
                if (z < 0.0f) {  // behind: on the rim
                    const float l = std::max(1e-4f, std::hypot(x, y));
                    x /= l;
                    y /= l;
                    z = 0.0f;
                }
                const float k = ambient + (1.0f - ambient) * std::max(0.0f, x * L.x + y * L.y + z * L.z);
                verts_.push_back({{c.x + x * rad, c.y - y * rad},
                                  {col.r / 255.0f * k, col.g / 255.0f * k, col.b / 255.0f * k, col.a / 255.0f},
                                  {static_cast<float>(i) / static_cast<float>(nl), static_cast<float>(j) / static_cast<float>(nb)}});
            }
        }
        for (int j = 0; j < nb; ++j)
            for (int i = 0; i < nl; ++i) {
                const int a = j * (nl + 1) + i, b = a + 1, d = a + nl + 1, e = d + 1;
                if (front_[static_cast<size_t>(a)] || front_[static_cast<size_t>(b)] || front_[static_cast<size_t>(d)] || front_[static_cast<size_t>(e)])
                    idx_.insert(idx_.end(), {a, b, e, a, e, d});
            }
        r.drawGeometry(tex.get(), verts_, idx_, BlendMode::Alpha);
    }

    /// A circle of the plane (an orbit) as the camera sees it.
    void planeCircle(V3 c, float R, Color col, float thick, int segs) {
        Vec2 prev;
        float pd = 0.0f, sc = 0.0f;
        bool prevSeen = cam_.project(c + V3{R, 0.0f, 0.0f}, prev, sc, pd);
        for (int i = 1; i <= segs; ++i) {
            const float a = static_cast<float>(i) * 2.0f * kPi / static_cast<float>(segs);
            Vec2 s;
            float d = 0.0f;
            const bool seen = cam_.project(c + V3{std::cos(a) * R, 0.0f, std::sin(a) * R}, s, sc, d);
            if (seen && prevSeen) g_.ui.r().drawLine(prev, s, col, thick);
            prev = s;
            prevSeen = seen;
        }
    }

    /// A planet's ring between `r0` and `r1` (its texture across it, once around along it): `front` 0
    /// the half behind `depth`, 1 the half in front; `lit` of it from its start tinted `on`, the rest `off`.
    void ringBand(V3 c, float r0, float r1, int front, float depth, float lit, Color off, Color on) {
        constexpr int segs = 72;
        verts_.clear();
        idx_.clear();
        for (int i = 0; i < segs; ++i) {
            const float v0 = static_cast<float>(i) / segs, v1 = static_cast<float>(i + 1) / segs;
            const float a0 = v0 * 2.0f * kPi, a1 = v1 * 2.0f * kPi;
            const V3 p[4] = {c + V3{std::cos(a0) * r0, 0.0f, std::sin(a0) * r0}, c + V3{std::cos(a0) * r1, 0.0f, std::sin(a0) * r1},
                             c + V3{std::cos(a1) * r1, 0.0f, std::sin(a1) * r1}, c + V3{std::cos(a1) * r0, 0.0f, std::sin(a1) * r0}};
            const SDL_FPoint uv[4] = {{0.0f, v0}, {1.0f, v0}, {1.0f, v1}, {0.0f, v1}};
            Vec2 s[4];
            float dm = 0.0f, sc = 0.0f, d = 0.0f;
            bool seen = true;
            for (int k = 0; k < 4; ++k) {
                seen = cam_.project(p[k], s[k], sc, d) && seen;
                dm += d * 0.25f;
            }
            if (!seen || (dm > depth) != (front == 0)) continue;
            const Color col = (v0 + v1) * 0.5f <= lit ? on : off;
            const SDL_FColor fc{col.r / 255.0f, col.g / 255.0f, col.b / 255.0f, col.a / 255.0f};
            const int base = static_cast<int>(verts_.size());
            for (int k = 0; k < 4; ++k) verts_.push_back({{s[k].x, s[k].y}, fc, uv[k]});
            idx_.insert(idx_.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
        }
        if (!idx_.empty()) g_.ui.r().drawGeometry(ringTex_.get(), verts_, idx_, BlendMode::Alpha);
    }

    /// Around a moon: a cluster of smoke puffs and sparks of `col`, turning slowly (a glow when the moon
    /// is a dot); `seed` keeps each moon's own.
    void haze(Vec2 c, float rad, Color col, size_t seed, float alpha) {
        Renderer& r = g_.ui.r();
        if (!hazeTex_ || rad < 5.0f) {
            r.drawGlow(c, std::max(rad, g_.ui.s(2)) * 2.8f, col.withAlpha(static_cast<uint8_t>(alpha)), BlendMode::Additive);
            return;
        }
        auto fract = [](float x) { return x - std::floor(x); };
        const float fw = static_cast<float>(hazeTex_->width()) / 4.0f, fh = static_cast<float>(hazeTex_->height());
        const float sd = static_cast<float>(seed % 997);
        const int n = rad > 14.0f ? 8 : 5;
        for (int k = 0; k < n; ++k) {
            const float h1 = fract(sd * 0.618034f + k * 0.381966f), h2 = fract(sd * 0.7548777f + k * 0.5698403f), h3 = fract(sd * 0.4142136f + k * 0.7320508f);
            const float dir = k % 2 ? 1.0f : -1.0f;
            const float a = k * 2.0f * kPi / n + h1 * 1.2f + dir * t_ * 0.12f, d = rad * (0.9f + 0.6f * h2), size = rad * (1.7f + 1.0f * h3);
            const Rect src{fw * static_cast<float>((k + seed) % 4), 0.0f, fw, fh};
            const uint8_t al = static_cast<uint8_t>(alpha * (0.6f + 0.4f * std::sin(t_ * 1.1f + h3 * 6.0f)));
            r.drawTexture(*hazeTex_, &src, Rect::fromCenter(c + Vec2{std::cos(a), std::sin(a) * 0.8f} * d, {size, size}), col.withAlpha(al),
                          BlendMode::Additive, false, false, h2 * 360.0f + dir * t_ * 10.0f);
        }
        const Color spark{static_cast<uint8_t>(std::min(255, col.r + 90)), static_cast<uint8_t>(std::min(255, col.g + 90)), static_cast<uint8_t>(std::min(255, col.b + 90)), 220};
        for (int k = 0; k < n / 2 + 1; ++k) {
            const float h = fract(sd * 0.3819660f + k * 0.6180340f);
            const float a = h * 2.0f * kPi + t_ * (0.35f + 0.25f * h), d = rad * (1.3f + 0.9f * fract(h * 7.0f));
            r.drawGlow(c + Vec2{std::cos(a), std::sin(a) * 0.8f} * d, std::max(g_.ui.s(1.8f), rad * 0.11f), spark, BlendMode::Additive);
        }
    }

    /// The mark of a new achievement: a gold dot (the colour of the « NOUVEAU » pills, explained
    /// in a corner of the system) at the moon's upper right.
    void newDot(Vec2 c, float rad) {
        UIContext& ui = g_.ui;
        const float dr = std::max(ui.s(3.5f), 3.0f) * (0.9f + 0.1f * std::sin(t_ * 4.0f));
        const Vec2 p = c + Vec2{rad * 0.72f + dr * 0.5f, -rad * 0.72f - dr * 0.5f};
        ui.r().fillCircle(p, dr, Color{255, 196, 70, 255});
        ui.r().drawCircle(p, dr, Color{120, 60, 0, 220}, std::max(1.0f, ui.s(1.0f)));
    }

    /// A label placed next to `around` (below, above, right, left: the first free place inside
    /// `area`, away from everything in `placed`); false when there is none.
    bool placeLabel(const Rect& around, Vec2 sz, const Rect& area, std::vector<Rect>& placed, Rect& out) const {
        const float g = g_.ui.s(4);
        const Vec2 c = around.center();
        const Rect cand[4] = {{c.x - sz.x * 0.5f, around.bottom() + g, sz.x, sz.y},
                              {c.x - sz.x * 0.5f, around.y - g - sz.y, sz.x, sz.y},
                              {around.right() + g, c.y - sz.y * 0.5f, sz.x, sz.y},
                              {around.x - g - sz.x, c.y - sz.y * 0.5f, sz.x, sz.y}};
        for (const Rect& b : cand) {
            if (!area.containsRect(b)) continue;
            bool hit = false;
            for (const Rect& o : placed)
                if (o.intersects(b)) {
                    hit = true;
                    break;
                }
            if (hit) continue;
            placed.push_back(b.expanded(g_.ui.s(2)));
            out = b;
            return true;
        }
        return false;
    }

    void drawSystem(const Rect& area) {
        UIContext& ui = g_.ui;
        Renderer& r = ui.r();
        InputManager& in = g_.app.input();
        const AchievementCatalog& cat = g_.achievementCatalog;
        const auto& all = cat.achievements();
        const auto& cats = cat.categories();
        if (place_.size() != all.size() || planetR_.size() != cats.size()) buildSystem();
        if (cats.empty()) return;
        const float dt = std::min(ui.dt(), 0.05f);
        const std::vector<ModeButton> buttons = modeButtons(area);
        bool overUi = false;
        for (const ModeButton& b : buttons) overUi = overUi || b.r.contains(in.mousePos());
        // A selection from elsewhere (keyboard, list, « Voir les nouveaux », LB / RB): its planet
        // is looked at, or Nova flies to it.
        if (centerOn_ >= 0 && centerOn_ < static_cast<int>(all.size())) {
            const int i = centerOn_;
            centerOn_ = -1;
            if (mode_ == Mode::Visit) {
                flyMoon_ = i;
                flying_ = true;
                ui.setFocus("fly");  // Valider still follows the mission in reach
            } else if (mode_ != Mode::Planet || planet_ != place_[static_cast<size_t>(i)].cat) {
                mode_ = Mode::Planet;
                planet_ = place_[static_cast<size_t>(i)].cat;
                ui.setFocus("n" + std::to_string(i));
            }
        }
        placeBodies();
        const bool clicked = cameraInput(area, overUi, dt);
        if (mode_ == Mode::Visit) flyNova(dt, clicked);
        // The camera eases to what is looked at.
        const float focal = area.h * 2.0f;
        V3 goal{0.0f, 0.0f, 0.0f};
        float R = outerR();
        if (mode_ == Mode::Planet) {
            goal = planets_[static_cast<size_t>(planet_)].p;
            R = ringR(static_cast<size_t>(planet_), 5) + 0.6f;
        } else if (mode_ == Mode::Visit) {
            goal = nova_;
            R = 4.5f + 0.35f * len3(novaVel_);  // close to Nova, further back while she speeds
        }
        const float goalDist = fitDist(goal, R, area, focal) / zoom_;
        const float k = camReady_ ? 1.0f - std::exp(-dt * 4.5f) : 1.0f;
        camReady_ = true;
        cam_.target = cam_.target + (goal - cam_.target) * k;
        cam_.dist += (goalDist - cam_.dist) * k;
        cam_.prepare(area.center(), focal);
        // Everything on screen.
        auto project = [&](Body& b, float radius) {
            float sc = 0.0f;
            b.seen = cam_.project(b.p, b.s, sc, b.depth);
            b.px = radius * sc;
        };
        Body sun;
        project(sun, kSunR);
        sun.px = std::max(sun.px, ui.s(16));
        for (size_t ci = 0; ci < planets_.size(); ++ci) {
            project(planets_[ci], planetR_[ci]);
            planets_[ci].px = std::max(planets_[ci].px, ui.s(8) * planetR_[ci]);  // seen from afar: still a planet, not a dot
        }
        for (size_t i = 0; i < moons_.size(); ++i) project(moons_[i], moonR(all[i].stars));
        Body nova;
        nova.p = nova_ + V3{0.0f, kNovaY, 0.0f};
        project(nova, kNovaR);
        const int selCat = place_[static_cast<size_t>(selected_)].cat;
        const bool dragBlock = dragMoved_ > ui.s(6) && (dragging_ || in.mouseReleased(SDL_BUTTON_LEFT));

        r.pushClip(area);
        r.fillRoundedRect(area, ui.s(14), Color{4, 7, 20, 170});
        // Orbits, then the moons' rings where they are big enough to be seen.
        for (size_t ci = 0; ci < planets_.size(); ++ci) {
            const bool on = static_cast<int>(ci) == selCat;
            planeCircle({0.0f, 0.0f, 0.0f}, orbitR(ci), cats[ci].color.withAlpha(on ? 110 : 38), ui.s(on ? 1.6f : 1.0f), 120);
        }
        for (size_t ci = 0; ci < planets_.size(); ++ci) {
            const Body& b = planets_[ci];
            if (!b.seen || b.px / planetR_[ci] * ringR(ci, 1) < ui.s(16)) continue;
            for (int ring = 1; ring <= 5; ++ring) planeCircle(b.p, ringR(ci, ring), Color{170, 190, 230, 30}, ui.s(1), 64);
        }
        // Threads between an achievement and the ones it opens (those of the planet looked at, or of the mission in reach).
        for (size_t i = 0; i < all.size(); ++i)
            for (const std::string& req : all[i].after) {
                const AchievementDef* d = cat.find(req);
                if (!d) continue;
                const size_t j = static_cast<size_t>(d - all.data());
                const bool shown = mode_ == Mode::Planet ? (place_[i].cat == planet_ || place_[j].cat == planet_)
                                 : mode_ == Mode::Visit  ? (static_cast<int>(i) == near_ || static_cast<int>(j) == near_)
                                                         : false;
                if (!shown || !moons_[i].seen || !moons_[j].seen || !area.contains(moons_[i].s) || !area.contains(moons_[j].s)) continue;
                const bool lit = g_.achievements.unlocked(all[i].id) && g_.achievements.unlocked(req);
                const Color col = colorOf(all[i].category);
                r.drawLine(moons_[j].s, moons_[i].s, lit ? col.withAlpha(190) : col.withAlpha(60), lit ? ui.s(2.0f) : ui.s(1.1f));
            }
        // The bodies, the farthest first.
        struct Item {
            float depth;
            int kind;  // 0 sun, 1 planet, 2 moon, 3 Nova
            size_t i;
        };
        std::vector<Item> items;
        items.reserve(moons_.size() + planets_.size() + 2);
        if (sun.seen) items.push_back({sun.depth, 0, 0});
        for (size_t ci = 0; ci < planets_.size(); ++ci)
            if (planets_[ci].seen) items.push_back({planets_[ci].depth, 1, ci});
        for (size_t i = 0; i < moons_.size(); ++i)
            if (moons_[i].seen) items.push_back({moons_[i].depth, 2, i});
        if (mode_ == Mode::Visit && nova.seen) items.push_back({nova.depth, 3, 0});
        std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.depth > b.depth; });
        const V3 sunLight{0.0f, 0.35f, 0.0f};
        Rect novaBox;
        for (const Item& it : items) {
            if (it.kind == 0) {
                r.drawGlow(sun.s, sun.px * 5.0f, Color{255, 160, 50, 70}, BlendMode::Additive);
                r.drawGlow(sun.s, sun.px * 2.3f, Color{255, 210, 120, 150}, BlendMode::Additive);
                if (sunTex_) {
                    sphere(sun.s, sun.px, Color::white(), cam_.fwd * -1.0f, 0.62f, sunTex_, t_ * 0.03f);  // darker at its rim
                } else {
                    r.fillCircle(sun.s, std::max(sun.px, 2.0f), Color{255, 206, 110, 255});
                    r.fillCircle(sun.s, sun.px * 0.8f, Color{255, 232, 170, 255});
                }
            } else if (it.kind == 1) {
                const size_t ci = it.i;
                const Body& b = planets_[ci];
                const Color col = cats[ci].color;
                int have = g_.achievements.stars(cat, cats[ci].id), tot = 0;
                for (const auto& a : all) tot += a.category == cats[ci].id ? a.stars : 0;
                const float f = tot > 0 ? static_cast<float>(have) / static_cast<float>(tot) : 0.0f;
                // Its ring fills up with its stars: the half behind it first, the sphere, the half in front
                // (as large as the sphere drawn: a planet seen from afar keeps a size).
                Vec2 rs;
                float rsc = 0.0f, rd = 0.0f;
                cam_.project(b.p, rs, rsc, rd);
                const float e = b.px / std::max(1e-4f, planetR_[ci] * rsc), r0 = (planetR_[ci] + 0.12f) * e, r1 = (planetR_[ci] + 0.62f) * e;
                const Color ringOff{150, 160, 190, 150}, ringOn = col.withAlpha(240);
                r.drawGlow(b.s, b.px * 2.4f, col.withAlpha(60), BlendMode::Additive);
                ringBand(b.p, r0, r1, 0, b.depth, f, ringOff, ringOn);
                const TexturePtr& face = planetTex_[ci];
                sphere(b.s, b.px, face ? Color::white() : col, norm3(sunLight - b.p), 0.2f, face, static_cast<float>(ci) * 1.7f + t_ * 0.08f);
                ringBand(b.p, r0, r1, 1, b.depth, f, ringOff, ringOn);
                if (mode_ == Mode::Overview && ui.focused("p" + std::to_string(ci))) {
                    const float pulse = 1.0f + 0.1f * std::sin(t_ * 6.0f);
                    r.drawCircle(b.s, (b.px * 1.5f + ui.s(6)) * pulse, Color::white(), ui.s(2));
                }
            } else if (it.kind == 2) {
                const size_t i = it.i;
                const AchievementDef& a = all[i];
                const Body& b = moons_[i];
                const Color col = colorOf(a.category);
                const float rad = std::max(b.px, ui.s(1.6f));
                const bool done = g_.achievements.unlocked(a.id), open = g_.achievements.available(a);
                const V3 light = norm3(sunLight - b.p);
                if (g_.achievements.isUnseen(a.id))  // 2.84: new since the last visit: a golden haze
                    haze(b.s, rad * 1.25f, Color{255, 196, 70, 255}, i + 500, 140.0f + 50.0f * std::sin(t_ * 4.0f));
                // Its face: its planet's moon, turned its own way; full colour once obtained, dimmed before.
                const TexturePtr& face = moonTex_[static_cast<size_t>(place_[i].cat)];
                const float spin = static_cast<float>(i) * 2.39996f + t_ * 0.2f;
                if (done) {
                    haze(b.s, rad, col, i, 125.0f);
                    sphere(b.s, rad, face && rad >= 2.5f ? Color::white() : col, light, 0.6f, face, spin);  // a dot: its colour
                } else if (open) {
                    sphere(b.s, rad, Color{150, 158, 185, 255}, light, 0.5f, face, spin);
                    if (rad > 3.0f) {
                        r.drawCircle(b.s, rad, col.withAlpha(220), std::max(1.0f, ui.s(2.0f)));
                        const AchievementProgress p = AchievementBook::progress(a, inputs_);
                        const float pf = std::clamp(static_cast<float>(p.value) / static_cast<float>(std::max<int64_t>(1, p.target)), 0.0f, 1.0f);
                        if (pf > 0.0f) r.drawArc(b.s, rad + ui.s(3), ui.s(2.0f), -kPi / 2.0f, -kPi / 2.0f + 2.0f * kPi * pf, col);
                    }
                } else {
                    sphere(b.s, rad, Color{70, 72, 92, 255}, light, 0.45f, face, spin);
                    if (rad > 3.0f) r.drawCircle(b.s, rad, Color{120, 130, 160, 80}, std::max(1.0f, ui.s(1.0f)));
                }
                if (static_cast<int>(i) == selected_ && mode_ != Mode::Overview) {
                    const float pulse = 1.0f + 0.12f * std::sin(t_ * 6.0f);
                    r.drawCircle(b.s, (rad + ui.s(5)) * pulse, Color::white(), ui.s(2));
                } else if (g_.achievements.isTracked(a.id) && rad > 3.0f) {
                    r.drawCircle(b.s, rad + ui.s(3), ui.theme().accent, ui.s(1.6f));  // followed (2.52)
                }
                if (rad > 3.0f && (g_.achievements.isUnseen(a.id) || ui.isNew("ach." + a.id))) newDot(b.s, rad);
            } else {
                // Nova and her trail.
                for (size_t t = 0; t < trail_.size(); ++t) {
                    Vec2 s;
                    float sc = 0.0f, d = 0.0f;
                    if (!cam_.project(trail_[t] + V3{0.0f, kNovaY, 0.0f}, s, sc, d)) continue;
                    const float f = static_cast<float>(t + 1) / static_cast<float>(trail_.size());
                    r.drawGlow(s, std::max(ui.s(2), 0.8f * kNovaR * sc) * (0.5f + f), ui.theme().accent.withAlpha(static_cast<uint8_t>(90 * f)), BlendMode::Additive);
                }
                const float h = std::clamp(2.0f * nova.px, ui.s(30), ui.s(96));
                const bool moving = len3(novaVel_) > 1.0f;
                const float sx = dot3(novaVel_, cam_.right);
                if (std::abs(sx) > 0.5f) novaLeft_ = sx < 0.0f;
                novaBox = Rect::fromCenter(nova.s, {h, h});
                r.drawGlow(nova.s, h * 0.7f, ui.theme().accent.withAlpha(50), BlendMode::Additive);
                statsart::drawSpriteAt(g_, "animations/nova.json", moving ? "glide" : "idle", t_, novaBox, Color::white(), novaLeft_);
            }
        }

        // Keyboard, gamepad and mouse stops: the planets (whole system), the moons (a planet), the
        // system itself (a visit: Valider follows the mission in reach).
        const float minHit = ui.s(10);
        auto hitSize = [&](const Body& b, const std::vector<Body>& others, size_t self, float want) {
            float room = want;
            for (size_t o = 0; o < others.size(); ++o)
                if (o != self && others[o].seen) room = std::min(room, (others[o].s - b.s).length() * 0.95f);
            return std::max(room, minHit);
        };
        auto underUi = [&](const Rect& hit) {
            for (const ModeButton& bt : buttons)
                if (bt.r.intersects(hit)) return true;
            return false;
        };
        if (mode_ == Mode::Overview || mode_ == Mode::Planet) {
            for (size_t ci = 0; ci < planets_.size(); ++ci) {
                const Body& b = planets_[ci];
                if (!b.seen || !area.contains(b.s)) continue;
                const float hs = hitSize(b, planets_, ci, std::max(b.px * 2.6f, ui.s(34)));
                const Rect hit = Rect::fromCenter(b.s, {hs, hs});
                if (underUi(hit) || dragBlock) continue;
                const std::string id = "p" + std::to_string(ci);
                if (mode_ == Mode::Overview) {
                    if (ui.hotspot(id, hit)) enterPlanet(static_cast<int>(ci));
                    if (ui.focused(id) && selCat != static_cast<int>(ci)) selected_ = firstToGet(static_cast<int>(ci));
                } else if (static_cast<int>(ci) != planet_ && ui.mouseClick(id, hit)) {
                    enterPlanet(static_cast<int>(ci));
                }
            }
        }
        if (mode_ == Mode::Planet) {
            for (size_t i = 0; i < all.size(); ++i) {
                if (place_[i].cat != planet_) continue;
                const Body& b = moons_[i];
                if (!b.seen || !area.contains(b.s)) continue;
                const float hs = hitSize(b, moons_, i, std::max(2.0f * b.px + ui.s(8), ui.s(22)));
                const Rect hit = Rect::fromCenter(b.s, {hs, hs});
                if (underUi(hit) || dragBlock) continue;
                const std::string id = "n" + std::to_string(i);
                // Valider (keyboard, gamepad) follows it; a click only chooses it (the detail panel
                // has its own « Suivre » button).
                if (ui.hotspot(id, hit) && !in.mouseReleased(SDL_BUTTON_LEFT)) toggleTrack(all[i]);
                ui.newBadge(id, hit, "ach." + all[i].id, false);
                if (ui.focused(id) && selected_ != static_cast<int>(i)) selected_ = static_cast<int>(i);
            }
        }
        if (mode_ == Mode::Visit) {
            const float top = buttons.empty() ? area.y : buttons.back().r.bottom() + ui.s(6);
            if (ui.hotspot("fly", {area.x, top, area.w, area.bottom() - top}) && !in.mouseReleased(SDL_BUTTON_LEFT) && near_ >= 0)
                toggleTrack(all[static_cast<size_t>(near_)]);
            ui.consumeNavigation(true, true);  // the arrows pilot Nova
        }

        // Texts: nothing ever covers another one (each one where there is room, else not at all).
        std::vector<Rect> placed;
        for (const ModeButton& b : buttons) placed.push_back({b.r.x, b.r.y - ui.newPillHeight(true), b.r.w + ui.s(8), b.r.h + ui.newPillHeight(true)});
        if (mode_ == Mode::Visit && novaBox.w > 0.0f) placed.push_back(novaBox);
        // What the gold dot means, in a corner (while something is new).
        if (ui.isNew("menu.achievements") || !fresh_.empty()) {
            const float ph = ui.newPillHeight(true), dotR = std::max(ui.s(4.5f), 3.5f);
            const Rect legend{area.x + ui.s(10), area.bottom() - ui.s(10) - ph, dotR * 2.0f + ui.s(8) + ui.newPillWidth(true), ph};
            r.fillCircle({legend.x + dotR, legend.center().y}, dotR, Color{255, 196, 70, 255});
            r.drawCircle({legend.x + dotR, legend.center().y}, dotR, Color{120, 60, 0, 220}, std::max(1.0f, ui.s(1.0f)));
            ui.drawNewPill(legend.right(), legend.center().y, true);
            placed.push_back(legend.expanded(ui.s(4)));
        }
        // How Nova is piloted (a visit), at the bottom right.
        if (mode_ == Mode::Visit) {
            const std::string help = "Piloter Nova : touches de déplacement ou stick gauche · clic : y voler · glisser : tourner la vue";
            float x0 = area.x + ui.s(10);
            for (const Rect& p : placed)
                if (p.bottom() > area.bottom() - ui.s(40) && p.right() > x0 && p.x < area.center().x) x0 = p.right() + ui.s(8);
            const float room = area.right() - ui.s(10) - x0 - ui.s(16);
            const float fs = fz(ui, ui.fitFont(help, FontFace::Body, 14, room, 0.75f));
            const std::string shown = ui.elide(help, FontFace::Body, fs, room);
            const Vec2 hs = ui.text().measure(shown, FontFace::Body, ui.s(fs));
            const Rect hb{area.right() - ui.s(10) - hs.x - ui.s(16), area.bottom() - ui.s(10) - hs.y - ui.s(8), hs.x + ui.s(16), hs.y + ui.s(8)};
            r.fillRoundedRect(hb, ui.s(6), Color{6, 10, 24, 200});
            ui.label(shown, hb.center(), fs, ui.theme().textDim, Align::Center, FontFace::Body, VAlign::Middle);
            placed.push_back(hb.expanded(ui.s(4)));
        }
        // The spheres keep their place: no name over a planet, nor over a moon of the planet looked at.
        for (size_t ci = 0; ci < planets_.size(); ++ci)
            if (planets_[ci].seen) placed.push_back(Rect::fromCenter(planets_[ci].s, Vec2{2.0f, 2.0f} * planets_[ci].px));
        std::vector<size_t> moonNames;
        if (mode_ != Mode::Overview) {
            for (size_t i = 0; i < moons_.size(); ++i) {
                const bool want = mode_ == Mode::Planet ? place_[i].cat == planet_ : [&] {
                    V3 d = moons_[i].p - nova_;
                    d.y = 0.0f;
                    return len3(d) < 7.0f;
                }();
                if (!want || !moons_[i].seen || !area.contains(moons_[i].s)) continue;
                moonNames.push_back(i);
                placed.push_back(Rect::fromCenter(moons_[i].s, Vec2{2.0f, 2.0f} * std::max(moons_[i].px, ui.s(2))));
            }
        }
        // The stars obtained, under the sun.
        if (sun.seen && area.contains(sun.s)) {
            const int stars = g_.achievements.stars(cat);
            const std::string sv = std::to_string(stars), of = "sur " + std::to_string(cat.totalStars());
            const float nf = fz(ui, 24), of2 = fz(ui, 13);
            const Vec2 a = ui.text().measure(sv, FontFace::Bold, ui.s(nf)), b = ui.text().measure(of, FontFace::Body, ui.s(of2));
            const Vec2 sz{std::max(a.x + ui.s(22), b.x) + ui.s(16), a.y + b.y + ui.s(8)};
            const Rect around = Rect::fromCenter(sun.s, {sun.px * 2.0f, sun.px * 2.0f});
            Rect box;
            if (placeLabel(around, sz, area, placed, box)) {
                r.fillRoundedRect(box, ui.s(8), Color{10, 14, 34, 215});
                r.drawRoundedRect(box, ui.s(8), Color{255, 214, 90, 150}, std::max(1.0f, ui.s(1.2f)));
                const float x = box.center().x - (a.x + ui.s(22)) * 0.5f;
                drawStar(r, {x + ui.s(8), box.y + ui.s(4) + a.y * 0.5f}, ui.s(8), Color{255, 214, 90, 255}, true);
                ui.label(sv, {x + ui.s(22), box.y + ui.s(4) + a.y * 0.5f}, nf, Color{255, 214, 90, 255}, Align::Left, FontFace::Bold, VAlign::Middle);
                ui.label(of, {box.center().x, box.y + ui.s(4) + a.y}, of2, ui.theme().textDim, Align::Center, FontFace::Body);
            }
        }
        // The planets' names (the one of the achievement shown first, then the nearest).
        std::vector<size_t> order;
        for (size_t ci = 0; ci < planets_.size(); ++ci)
            if (planets_[ci].seen && area.contains(planets_[ci].s)) order.push_back(ci);
        std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
            if ((static_cast<int>(a) == selCat) != (static_cast<int>(b) == selCat)) return static_cast<int>(a) == selCat;
            return planets_[a].depth < planets_[b].depth;
        });
        for (size_t ci : order) {
            const AchievementCategory& kc = cats[ci];
            const Body& b = planets_[ci];
            int have = g_.achievements.stars(cat, kc.id), tot = 0;
            for (const auto& x : all) tot += x.category == kc.id ? x.stars : 0;
            const std::string sub = std::to_string(have) + " / " + std::to_string(tot);
            const float nf = fz(ui, 16), sf = fz(ui, 13);
            const Vec2 sz = ui.text().measure(kc.name, FontFace::Bold, ui.s(nf));
            const Vec2 sz2 = ui.text().measure(sub, FontFace::Body, ui.s(sf));
            // « NOUVEAU » on a third line while one of its achievements is new (where there is room for it).
            const bool catNew = ui.isNew("achievements.cat." + kc.id);
            const Rect around = Rect::fromCenter(b.s, Vec2{2.0f, 2.0f} * (b.px * 1.3f));
            auto measureBox = [&](bool pill) {
                return Vec2{std::max({sz.x, sz2.x + ui.s(16), pill ? ui.newPillWidth(true) : 0.0f}) + ui.s(10),
                            sz.y + sz2.y + ui.s(6) + (pill ? ui.s(3) + ui.newPillHeight(true) : 0.0f)};
            };
            Rect box;
            bool pill = catNew && placeLabel(around, measureBox(true), area, placed, box);
            if (!pill && !placeLabel(around, measureBox(false), area, placed, box)) continue;
            const bool on = static_cast<int>(ci) == selCat;
            r.fillRoundedRect(box, ui.s(6), Color{6, 10, 24, static_cast<uint8_t>(on ? 215 : 170)});
            ui.label(kc.name, {box.center().x, box.y + ui.s(3)}, nf, on ? kc.color : kc.color.withAlpha(210), Align::Center, FontFace::Bold);
            const float sx = box.center().x - (sz2.x + ui.s(16)) * 0.5f;
            drawStar(r, {sx + ui.s(6), box.y + ui.s(3) + sz.y + sz2.y * 0.5f}, ui.s(6), Color{255, 214, 90, 200}, true);
            ui.label(sub, {sx + ui.s(16), box.y + ui.s(3) + sz.y}, sf, ui.theme().textDim, Align::Left);
            if (pill) ui.drawNewPill(box.center().x + ui.newPillWidth(true) * 0.5f, box.bottom() - ui.s(3) - ui.newPillHeight(true) * 0.5f, true);
        }
        // The names of the moons (the planet looked at, or around Nova: the nearest first).
        if (mode_ == Mode::Visit)
            std::sort(moonNames.begin(), moonNames.end(), [&](size_t a, size_t b) {
                V3 da = moons_[a].p - nova_, db = moons_[b].p - nova_;
                da.y = db.y = 0.0f;
                return len3(da) < len3(db);
            });
        else
            std::sort(moonNames.begin(), moonNames.end(), [&](size_t a, size_t b) {
                return (static_cast<int>(a) == selected_) != (static_cast<int>(b) == selected_) ? static_cast<int>(a) == selected_ : a < b;
            });
        for (size_t i : moonNames) {
            const AchievementDef& a = all[i];
            const Body& b = moons_[i];
            const float fs = fz(ui, 13);
            Vec2 sz = ui.text().measure(a.name, FontFace::Body, ui.s(fs));
            const bool fresh = ui.isNew("ach." + a.id) || g_.achievements.isUnseen(a.id);
            const float nameW = sz.x;
            if (fresh) {
                sz.x += ui.s(6) + ui.newPillWidth(true);
                sz.y = std::max(sz.y, ui.newPillHeight(true));
            }
            sz = sz + Vec2{ui.s(6), ui.s(4)};
            const float rad = std::max(b.px, ui.s(2));
            Rect box, around = Rect::fromCenter(b.s, {rad * 2.0f + ui.s(6), rad * 2.0f + ui.s(6)});
            const bool on = static_cast<int>(i) == selected_;
            if (on && mode_ == Mode::Visit && novaBox.w > 0.0f) {  // Nova hides its side: the name goes around both
                const float x0 = std::min(around.x, novaBox.x), y0 = std::min(around.y, novaBox.y);
                around = {x0, y0, std::max(around.right(), novaBox.right()) - x0, std::max(around.bottom(), novaBox.bottom()) - y0};
            }
            if (!placeLabel(around, sz, area, placed, box)) continue;
            const bool done = g_.achievements.unlocked(a.id);
            r.fillRoundedRect(box, ui.s(4), Color{6, 10, 24, static_cast<uint8_t>(on ? 225 : 190)});
            if (on) r.drawRoundedRect(box, ui.s(4), Color{255, 255, 255, 120}, std::max(1.0f, ui.s(1.0f)));
            ui.label(a.name, {box.x + ui.s(3), box.center().y}, fs, done ? colorOf(a.category) : on ? ui.theme().text : ui.theme().textDim, Align::Left,
                     FontFace::Body, VAlign::Middle);
            if (fresh) ui.drawNewPill(box.x + ui.s(3) + nameW + ui.s(6) + ui.newPillWidth(true), box.center().y, true);
        }
        r.popClip();
        // The buttons over the system.
        for (const ModeButton& b : buttons) {
            UIContext::ButtonStyle st;
            st.small = true;
            st.primary = b.primary;
            st.fontSize = fz(ui, 17);
            if (cframe::button(ui, b.id, b.r, b.text, st)) {
                if (b.id == "visit") startVisit();
                else if (b.id == "endvisit") endVisit();
                else toOverview();
            }
            if (b.id == "visit") ui.newBadge(b.id, b.r, "achievements.visit", true, true);
        }
    }

    /// Zoom controls under the system (mouse, keyboard and gamepad), from `x` on the footer line.
    void drawZoomControls(float x, float y) {
        UIContext& ui = g_.ui;
        UIContext::ButtonStyle st;
        st.small = true;
        st.fontSize = 22;
        float h = ui.s(40), bw = ui.s(44);
        if (cframe::button(ui, "zoomout", {x, y - h * 0.5f, bw, h}, "−", st)) zoom_ = std::max(kMinZoom, zoom_ / 1.25f);
        x += bw + ui.s(8);
        char pct[16];
        std::snprintf(pct, sizeof pct, "%d %%", static_cast<int>(std::lround(zoom_ * 100.0f)));
        ui.label(pct, {x + ui.s(36), y}, fz(ui, 17), ui.theme().text, Align::Center, FontFace::Bold, VAlign::Middle);
        x += ui.s(72) + ui.s(8);
        if (cframe::button(ui, "zoomin", {x, y - h * 0.5f, bw, h}, "+", st)) zoom_ = std::min(kMaxZoom, zoom_ * 1.25f);
        x += bw + ui.s(10);
        UIContext::ButtonStyle rs;
        rs.small = true;
        rs.fontSize = 17;
        rs.enabled = zoom_ != 1.0f || cam_.yaw != kYaw || cam_.pitch != kPitch;
        if (cframe::button(ui, "zoomreset", {x, y - h * 0.5f, ui.s(130), h}, "Recentrer", rs)) {
            zoom_ = 1.0f;
            cam_.yaw = kYaw;
            cam_.pitch = kPitch;
        }
    }

    int categoryIndex(const std::string& id) const {
        const auto& cs = g_.achievementCatalog.categories();
        for (size_t i = 0; i < cs.size(); ++i)
            if (cs[i].id == id) return static_cast<int>(i);
        return 0;
    }

    void jumpCategory(int dir) {
        const auto& cs = g_.achievementCatalog.categories();
        const auto& all = g_.achievementCatalog.achievements();
        int ci = (categoryIndex(sel().category) + dir + static_cast<int>(cs.size())) % static_cast<int>(cs.size());
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i].category == cs[static_cast<size_t>(ci)].id) {
                selected_ = static_cast<int>(i);
                centerOn_ = selected_;
                g_.ui.setFocus("n" + std::to_string(i));
                break;
            }
    }

    std::string statusText(const AchievementDef& a, Color& col) const {
        const UITheme& th = g_.ui.theme();
        if (g_.achievements.unlocked(a.id)) {
            col = th.success;
            std::string d = g_.achievements.unlockDate(a.id);
            return d.empty() ? "Obtenu" : "Obtenu le " + dateFr(d);
        }
        if (!g_.achievements.available(a)) {
            col = th.textDim;
            std::string need;
            for (const auto& r : a.after)
                if (!g_.achievements.unlocked(r))
                    if (const AchievementDef* d = g_.achievementCatalog.find(r)) need += (need.empty() ? "« " : ", « ") + d->name + " »";
            return "Obtenir d'abord " + need;
        }
        col = th.text;
        AchievementProgress p = AchievementBook::progress(a, inputs_);
        if (a.condition.type == "playtime")
            return playTimeText(static_cast<double>(p.value)) + " / " + playTimeText(static_cast<double>(p.target));
        return thousands(std::min(p.value, p.target)) + " / " + thousands(p.target);
    }

    void drawDetail(const Rect& p) {
        UIContext& ui = g_.ui;
        const UITheme& th = ui.theme();
        const AchievementCatalog& cat = g_.achievementCatalog;
        const AchievementDef& a = sel();
        const AchievementCategory* k = cat.category(a.category);
        Color col = k ? k->color : th.accent;
        cframe::panel(ui, p, true, 16);
        float x = p.x + ui.s(22), w = p.w - ui.s(44), y = p.y + ui.s(18);
        // The category.
        int have = g_.achievements.stars(cat, a.category), tot = 0, got = 0, n = 0;
        for (const auto& x2 : cat.achievements())
            if (x2.category == a.category) {
                tot += x2.stars;
                ++n;
                got += g_.achievements.unlocked(x2.id) ? 1 : 0;
            }
        std::string right = std::to_string(have) + " / " + std::to_string(tot) + " étoiles  ·  " + std::to_string(got) + " / " + std::to_string(n);
        float rw = ui.text().measure(right, FontFace::Body, ui.s(16)).x;
        r().fillCircle({x + ui.s(7), y + ui.s(13)}, ui.s(7), col);
        std::string cname = k ? k->name : a.category;
        // « NOUVEAU » after the category's name while one of its achievements is new.
        const bool catNew = ui.isNew("achievements.cat." + a.category);
        const float catPill = catNew ? ui.s(10) + ui.newPillWidth(true) : 0.0f;
        std::string shownCat = ui.elide(cname, FontFace::Bold, 22, w - rw - ui.s(40) - catPill);
        Vec2 csz = ui.label(shownCat, {x + ui.s(22), y}, 22, col, Align::Left, FontFace::Bold);
        if (catNew) ui.drawNewPill(x + ui.s(22) + csz.x + catPill, y + csz.y * 0.5f, true);
        ui.label(right, {x + w, y + ui.s(3)}, fz(ui, 16), th.textDim, Align::Right);
        y += ui.s(34);
        if (k) y += ui.labelWrapped(k->description, {x, y}, w, std::max(15.0f, 11.5f / ui.s(1.0f)), th.textDim).y + ui.s(10);
        ui.separator({x, y}, w);
        y += ui.s(14);
        // The achievement.
        const bool selNew = ui.isNew("ach." + a.id) || g_.achievements.isUnseen(a.id);
        const float selPill = selNew ? ui.s(12) + ui.newPillWidth() : 0.0f;
        float nf = ui.fitFont(a.name, FontFace::Title, 30, w - selPill, 0.6f);
        Vec2 nsz = ui.label(a.name, {x, y}, nf, th.text, Align::Left, FontFace::Title);
        if (selNew) ui.drawNewPill(x + nsz.x + selPill, y + nsz.y * 0.5f);
        y += ui.s(44);
        drawStarRow(ui.r(), {x, y + ui.s(10)}, ui.s(20), a.stars, Color{255, 214, 90, 255}, Color{120, 130, 160, 160});
        std::string diff = a.stars == 1 ? "Facile" : a.stars == 2 ? "Moyen" : a.stars == 3 ? "Difficile" : a.stars == 4 ? "Très difficile" : "Extrême";
        ui.label(diff, {x + ui.s(132), y + ui.s(10)}, fz(ui, 16), th.textDim, Align::Left, FontFace::Body, VAlign::Middle);
        y += ui.s(32);
        y += ui.labelWrapped(a.description, {x, y}, w, 19, th.text).y + ui.s(12);
        Color sc;
        std::string status = statusText(a, sc);
        bool showBar = !g_.achievements.unlocked(a.id) && g_.achievements.available(a);
        if (showBar) {
            AchievementProgress pr = AchievementBook::progress(a, inputs_);
            float f = std::clamp(static_cast<float>(pr.value) / static_cast<float>(std::max<int64_t>(1, pr.target)), 0.0f, 1.0f);
            Rect bar{x, y, w * 0.55f, ui.s(12)};
            ui.r().fillRoundedRect(bar, ui.s(6), Color{20, 28, 52, 255});
            if (f > 0.0f) ui.r().fillRoundedRect({bar.x, bar.y, std::max(bar.h, bar.w * f), bar.h}, ui.s(6), col);
            ui.label(ui.elide(status, FontFace::Bold, fz(ui, 17), w * 0.42f), {bar.right() + ui.s(14), bar.center().y}, fz(ui, 17), sc, Align::Left, FontFace::Bold,
                     VAlign::Middle);
            y += ui.s(30);
        } else {
            y += ui.labelWrapped(status, {x, y}, w, 17, sc).y + ui.s(10);
        }
        // « Suivre » (2.52): its progress is shown in the pause menu (5 at most).
        if (!g_.achievements.unlocked(a.id)) {
            const bool on = g_.achievements.isTracked(a.id);
            const std::string tl = on ? "Ne plus suivre" : "Suivre ce succès";
            UIContext::ButtonStyle ts;
            ts.small = true;
            ts.selected = on;
            ts.fontSize = fz(ui, 17);
            const float tw = std::min(w, ui.text().measure(tl, FontFace::Bold, ui.s(ts.fontSize)).x + ui.s(44));
            const Rect tb{x, y, tw, ui.s(40)};
            if (cframe::button(ui, "track", tb, tl, ts)) toggleTrack(a);
            ui.newBadge("track", tb, "achievements.track", true, true);
            const std::string cnt = std::to_string(g_.achievements.tracked().size()) + " / " + std::to_string(AchievementBook::kMaxTracked) + " suivis";
            const float room = w - tw - ui.s(16);
            if (ui.text().measure(cnt, FontFace::Body, ui.s(fz(ui, 15))).x <= room)
                ui.label(cnt, {tb.right() + ui.s(16), tb.center().y}, fz(ui, 15), th.textDim, Align::Left, FontFace::Body, VAlign::Middle);
            y += ui.s(52);
        }
        // What it opens.
        std::string opens;
        for (const auto& o : cat.achievements())
            for (const auto& r2 : o.after)
                if (r2 == a.id) opens += (opens.empty() ? "« " : ", « ") + o.name + " »";
        if (!opens.empty()) y += ui.labelWrapped("Ouvre la voie à " + opens, {x, y}, w, fz(ui, 15), th.textDim).y + ui.s(8);
        ui.separator({x, y + ui.s(4)}, w);
        y += ui.s(16);
        // The category's achievements.
        Rect list{x - ui.s(6), y, w + ui.s(12), p.bottom() - y - ui.s(12)};
        if (list.h < ui.s(60)) return;
        std::vector<size_t> rows;
        const auto& all = cat.achievements();
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i].category == a.category) rows.push_back(i);
        float rh = ui.s(34);
        ui.beginScroll("catlist", list, static_cast<float>(rows.size()) * rh);
        float ry = list.y - ui.scrollOffset();
        for (size_t i : rows) {
            Rect row{list.x, ry, list.w - ui.s(14), rh - ui.s(4)};
            ry += rh;
            if (row.bottom() < list.y || row.y > list.bottom()) continue;
            bool hovered = false;
            if (ui.mouseOver(row) && ui.acceptsInput() && g_.app.input().mousePressed(SDL_BUTTON_LEFT)) {
                selected_ = static_cast<int>(i);
                centerOn_ = selected_;
                ui.setFocus("n" + std::to_string(i));
            }
            hovered = static_cast<int>(i) == selected_;
            if (hovered) ui.r().fillRoundedRect(row, ui.s(6), col.withAlpha(36));
            bool done = g_.achievements.unlocked(all[i].id);
            Vec2 dot{row.x + ui.s(14), row.center().y};
            if (done) ui.r().fillCircle(dot, ui.s(6), col);
            else ui.r().drawCircle(dot, ui.s(6), g_.achievements.available(all[i]) ? col : Color{120, 130, 160, 120}, ui.s(1.5f));
            float starsW = ui.s(14) * 1.15f * 4.0f + ui.s(14);
            const bool fresh = ui.isNew("ach." + all[i].id) || g_.achievements.isUnseen(all[i].id);
            const float pill = fresh ? ui.s(8) + ui.newPillWidth(true) : 0.0f;
            float nameRoom = row.w - ui.s(34) - starsW - ui.s(16) - pill;
            Vec2 nsz = ui.label(ui.elide(all[i].name, FontFace::Body, fz(ui, 16), nameRoom), {row.x + ui.s(30), row.center().y}, fz(ui, 16),
                                done ? th.text : th.textDim, Align::Left, FontFace::Body, VAlign::Middle);
            if (fresh) ui.drawNewPill(row.x + ui.s(30) + nsz.x + pill, row.center().y, true);
            drawStarRow(ui.r(), {row.right() - starsW - ui.s(6), row.center().y}, ui.s(14), all[i].stars, Color{255, 214, 90, static_cast<uint8_t>(done ? 255 : 150)},
                        Color{90, 100, 130, 110});
        }
        ui.endScroll();
    }

    Renderer& r() { return g_.ui.r(); }

    // ------------------------------------------------------------ suggestions and « Suivre » (2.52)

    void flash(const std::string& message) {
        flash_ = message;
        flashT_ = 3.5f;
    }

    /// Ticks or unticks an achievement (saved at once); a sixth one is refused, and says why.
    void toggleTrack(const AchievementDef& a) {
        AchievementBook& book = g_.achievements;
        if (book.unlocked(a.id)) {
            flash("« " + a.name + " » est déjà obtenu : rien à suivre.");
            g_.uiSound("ui_error", 0.5f);
            return;
        }
        if (book.isTracked(a.id)) {
            book.untrack(a.id);
        } else if (!book.track(a.id)) {
            flash("Déjà 5 succès suivis : décochez-en un pour suivre « " + a.name + " ».");
            g_.uiSound("ui_error", 0.5f);
            return;
        }
        book.save();
        g_.uiSound("ui_move", 0.5f);
    }

    /// The box of « Suivre » (ticked: followed).
    void drawCheckBox(const Rect& b, bool on, bool hot) {
        UIContext& ui = g_.ui;
        const Color acc = ui.theme().accent;
        ui.r().fillRoundedRect(b, ui.s(5), on ? acc.withAlpha(220) : Color{10, 16, 34, 230});
        ui.r().drawRoundedRect(b, ui.s(5), on ? acc : hot ? Color{226, 236, 245, 230} : Color{140, 160, 185, 170}, std::max(1.0f, ui.s(1.6f)));
        if (on) {
            const Color ink{8, 20, 30, 255};
            const float t = std::max(1.5f, ui.s(2.6f));
            ui.r().drawLine({b.x + b.w * 0.22f, b.y + b.h * 0.52f}, {b.x + b.w * 0.42f, b.y + b.h * 0.72f}, ink, t);
            ui.r().drawLine({b.x + b.w * 0.42f, b.y + b.h * 0.72f}, {b.x + b.w * 0.78f, b.y + b.h * 0.30f}, ink, t);
        }
    }

    void computeSuggestions() {
        SuggestionContext ctx;
        ctx.recentLevel = g_.progression.lastLevel;
        ctx.recentPlanet = g_.progression.lastPlanet;
        ctx.online = g_.online.loggedIn();
        if (atlas_) {
            ctx.bossLevelsKnown = true;
            for (const auto& a : g_.achievementCatalog.achievements())
                if (!a.condition.boss.empty() && !ctx.bossLevels.count(a.condition.boss)) {
                    auto& levels = ctx.bossLevels[a.condition.boss];
                    for (const CreaturePlace& p : atlas_->fightsOf(g_.content, a.condition.boss)) levels.push_back(p.levelId);
                }
        }
        suggestions_ = suggestAchievements(g_.achievementCatalog, g_.achievements, inputs_, ctx);
        suggestionsStale_ = false;
    }

    /// A progress bar and its numbers on one line from `x`, `w` wide, centred on `cy`.
    void progressLine(float x, float cy, float w, const AchievementDef& a, Color col) {
        UIContext& ui = g_.ui;
        const AchievementProgress p = AchievementBook::progress(a, inputs_);
        const float f = std::clamp(static_cast<float>(p.value) / static_cast<float>(std::max<int64_t>(1, p.target)), 0.0f, 1.0f);
        const Rect bar{x, cy - ui.s(5), w * 0.55f, ui.s(10)};
        ui.r().fillRoundedRect(bar, ui.s(5), Color{20, 28, 52, 255});
        if (f > 0.0f) ui.r().fillRoundedRect({bar.x, bar.y, std::max(bar.h, bar.w * f), bar.h}, ui.s(5), col);
        const float room = x + w - bar.right() - ui.s(12);
        ui.label(ui.elide(achievementProgressText(a, p), FontFace::Bold, fz(ui, 15), room), {bar.right() + ui.s(12), cy}, fz(ui, 15), ui.theme().text,
                 Align::Left, FontFace::Bold, VAlign::Middle);
    }

    void drawSuggestions(const Rect& area) {
        const float gap = g_.ui.s(28);
        const Rect left{area.x, area.y, std::floor(area.w * 0.58f), area.h};
        const Rect right{left.right() + gap, area.y, area.right() - left.right() - gap, area.h};
        drawSuggestionList(left);
        drawTrackedList(right);
    }

    void drawSuggestionList(const Rect& p) {
        UIContext& ui = g_.ui;
        const UITheme& th = ui.theme();
        cframe::panel(ui, p, false, 14);
        const float x = p.x + ui.s(22), w = p.w - ui.s(44);
        float y = p.y + ui.s(16);
        ui.label("Suggestions", {x, y}, 24, th.text, Align::Left, FontFace::Bold);
        y += ui.s(36);
        y += ui.labelWrapped("Calculées d'après votre progression : les plus proches du but, faisables maintenant, de catégories variées.", {x, y}, w,
                             fz(ui, 15), th.textDim)
                 .y +
             ui.s(14);
        if (suggestions_.empty()) {
            ui.labelWrapped("Aucune suggestion : tous les succès accessibles sont obtenus.", {x, y}, w, 18, th.text);
            return;
        }
        const float cardGap = ui.s(10);
        const float n = static_cast<float>(suggestions_.size());
        const float cardH = std::min(ui.s(150), (p.bottom() - ui.s(16) - y - cardGap * (n - 1.0f)) / n);
        for (size_t i = 0; i < suggestions_.size(); ++i) {
            drawSuggestionCard({x, y, w, cardH}, i);
            y += cardH + cardGap;
        }
    }

    void drawSuggestionCard(const Rect& c, size_t i) {
        UIContext& ui = g_.ui;
        const UITheme& th = ui.theme();
        const AchievementSuggestion& s = suggestions_[i];
        const AchievementDef& a = *s.def;
        const AchievementCategory* k = g_.achievementCatalog.category(a.category);
        const Color col = k ? k->color : th.accent;
        ui.r().fillRoundedRect(c, ui.s(10), Color{10, 16, 34, 220});
        ui.r().drawRoundedRect(c, ui.s(10), col.withAlphaF(0.45f), std::max(1.0f, ui.s(1.2f)));
        ui.r().fillRoundedRect({c.x, c.y, ui.s(6), c.h}, ui.s(3), col);
        // « Suivre » on the right, vertically centred.
        const bool on = g_.achievements.isTracked(a.id);
        UIContext::ButtonStyle bs;
        bs.small = true;
        bs.selected = on;
        bs.fontSize = fz(ui, 18);
        const float bw = ui.s(150), bh = std::min(ui.s(46), c.h - ui.s(20));
        const Rect b{c.right() - ui.s(14) - bw, c.center().y - bh * 0.5f, bw, bh};
        const std::string bid = "sg" + std::to_string(i);
        if (cframe::button(ui, bid, b, on ? "Suivi" : "Suivre", bs)) toggleTrack(a);
        ui.newBadge(bid, b, "achievements.track", true, true);
        // Name and stars, the category and description, the bar, why.
        const float x0 = c.x + ui.s(22), cw = b.x - ui.s(18) - x0;
        const bool roomy = c.h >= ui.s(118);
        const float l1 = ui.s(26), l2 = roomy ? ui.s(22) : 0.0f, l3 = ui.s(22), l4 = ui.s(22);
        float y = c.y + (c.h - (l1 + l2 + l3 + l4)) * 0.5f;
        const float starsW = ui.s(12) * 1.15f * 4.0f + ui.s(12);
        ui.label(ui.elide(a.name, FontFace::Bold, fz(ui, 19), cw - starsW - ui.s(12)), {x0, y + l1 * 0.5f}, fz(ui, 19), th.text, Align::Left,
                 FontFace::Bold, VAlign::Middle);
        drawStarRow(ui.r(), {x0 + cw - starsW, y + l1 * 0.5f}, ui.s(12), a.stars, Color{255, 214, 90, 255}, Color{90, 100, 130, 110});
        y += l1;
        if (roomy) {
            const std::string line = (k ? k->name + " · " : std::string{}) + a.description;
            ui.label(ui.elide(line, FontFace::Body, fz(ui, 15), cw), {x0, y + l2 * 0.5f}, fz(ui, 15), th.textDim, Align::Left, FontFace::Body,
                     VAlign::Middle);
            y += l2;
        }
        progressLine(x0, y + l3 * 0.5f, cw, a, col);
        y += l3;
        ui.label(ui.elide(s.reason, FontFace::Bold, fz(ui, 15), cw), {x0, y + l4 * 0.5f}, fz(ui, 15), th.warm, Align::Left, FontFace::Bold, VAlign::Middle);
    }

    void drawTrackedList(const Rect& p) {
        UIContext& ui = g_.ui;
        const UITheme& th = ui.theme();
        cframe::panel(ui, p, false, 14);
        const float x = p.x + ui.s(22), w = p.w - ui.s(44);
        float y = p.y + ui.s(16);
        const auto& ids = g_.achievements.tracked();
        const std::string count = std::to_string(ids.size()) + " / " + std::to_string(AchievementBook::kMaxTracked);
        const float cw = ui.text().measure(count, FontFace::Bold, ui.s(20)).x;
        ui.label(ui.elide("Succès suivis", FontFace::Bold, 24, w - cw - ui.s(16)), {x, y}, 24, th.text, Align::Left, FontFace::Bold);
        ui.label(count, {x + w, y + ui.s(4)}, 20, ids.size() >= AchievementBook::kMaxTracked ? th.warm : th.accent, Align::Right, FontFace::Bold);
        y += ui.s(36);
        y += ui.labelWrapped("Leur avancée s'affiche dans le menu pause, avec ce que la partie en cours y ajoute.", {x, y}, w, fz(ui, 15), th.textDim).y +
             ui.s(14);
        if (ids.empty()) {
            ui.labelWrapped("Aucun succès suivi. Choisissez « Suivre » sur une suggestion, cochez la case d'un succès dans la Liste ou "
                            "validez-le sur la Toile : jusqu'à 5 à la fois.",
                            {x, y}, w, fz(ui, 17), th.text);
            return;
        }
        const float rowGap = ui.s(10);
        const float rowH = std::min(ui.s(84), (p.bottom() - ui.s(16) - y - rowGap * 4.0f) / 5.0f);
        int removed = -1;
        for (size_t i = 0; i < ids.size(); ++i) {
            const AchievementDef* a = g_.achievementCatalog.find(ids[i]);
            const Rect row{x, y, w, rowH};
            y += rowH + rowGap;
            if (!a) continue;
            const AchievementCategory* k = g_.achievementCatalog.category(a->category);
            const Color col = k ? k->color : th.accent;
            ui.r().fillRoundedRect(row, ui.s(10), Color{10, 16, 34, 220});
            ui.r().fillRoundedRect({row.x, row.y, ui.s(6), row.h}, ui.s(3), col);
            UIContext::ButtonStyle bs;
            bs.small = true;
            bs.fontSize = fz(ui, 16);
            const std::string ul = "Ne plus suivre";
            const float bw = ui.text().measure(ul, FontFace::Bold, ui.s(bs.fontSize)).x + ui.s(36), bh = std::min(ui.s(42), row.h - ui.s(16));
            const Rect b{row.right() - ui.s(12) - bw, row.center().y - bh * 0.5f, bw, bh};
            if (cframe::button(ui, "tr" + std::to_string(i), b, ul, bs)) removed = static_cast<int>(i);
            const float x0 = row.x + ui.s(20), cw2 = b.x - ui.s(14) - x0;
            ui.label(ui.elide(a->name, FontFace::Bold, fz(ui, 17), cw2), {x0, row.y + row.h * 0.32f}, fz(ui, 17), th.text, Align::Left, FontFace::Bold,
                     VAlign::Middle);
            progressLine(x0, row.y + row.h * 0.70f, cw2, *a, col);
        }
        if (removed >= 0) {
            g_.achievements.untrack(ids[static_cast<size_t>(removed)]);
            g_.achievements.save();
            g_.uiSound("ui_move", 0.5f);
            const int left = static_cast<int>(g_.achievements.tracked().size());
            ui.setFocus(left == 0 ? (suggestions_.empty() ? "ach/back" : "ach/sg0") : "ach/tr" + std::to_string(std::min(removed, left - 1)));
        }
    }

    // ------------------------------------------------------------ list view

    void drawList(const Rect& area) {
        UIContext& ui = g_.ui;
        const UITheme& th = ui.theme();
        const AchievementCatalog& cat = g_.achievementCatalog;
        const auto& all = cat.achievements();
        float rh = ui.s(40), hh = ui.s(52);
        float content = 0.0f;
        for (const auto& k : cat.categories()) {
            content += hh;
            for (const auto& a : all) content += a.category == k.id ? rh : 0.0f;
        }
        ui.beginScroll("all", area, content);
        float y = area.y - ui.scrollOffset();
        float w = area.w - ui.s(16);
        float starsW = ui.s(14) * 1.15f * 4.0f + ui.s(14);
        float cName = area.x + ui.s(34), cDesc = area.x + w * 0.27f, cProg = area.x + w * 0.70f, cStars = area.x + w - starsW;
        // 2.52: the « Suivre » box of each achievement still to get, before its stars.
        const float box = ui.s(22), cTrack = cStars - ui.s(22) - box;
        for (const auto& k : cat.categories()) {
            if (y + hh >= area.y && y <= area.bottom()) {
                ui.r().fillRect({area.x, y + hh - ui.s(8), w, std::max(1.0f, ui.s(1.5f))}, k.color.withAlpha(120));
                int have = g_.achievements.stars(cat, k.id), tot = 0;
                for (const auto& a : all) tot += a.category == k.id ? a.stars : 0;
                ui.label(k.name, {area.x, y + ui.s(26)}, 22, k.color, Align::Left, FontFace::Bold, VAlign::Middle);
                std::string s = std::to_string(have) + " / " + std::to_string(tot) + " étoiles";
                ui.label(s, {area.x + w, y + ui.s(26)}, fz(ui, 16), th.textDim, Align::Right, FontFace::Body, VAlign::Middle);
                float nw = ui.text().measure(k.name, FontFace::Bold, ui.s(22)).x;
                // « NOUVEAU » after the name while one of its achievements is new (the description moves after it).
                if (ui.isNew("achievements.cat." + k.id)) {
                    nw += ui.s(12) + ui.newPillWidth();
                    ui.drawNewPill(area.x + nw, y + ui.s(26));
                }
                float sw = ui.text().measure(s, FontFace::Body, ui.s(16)).x;
                float dr = w - nw - sw - ui.s(60);
                if (dr > ui.s(120))
                    ui.label(ui.elide(k.description, FontFace::Body, fz(ui, 15), dr), {area.x + nw + ui.s(24), y + ui.s(26)}, fz(ui, 15), th.textDim, Align::Left,
                             FontFace::Body, VAlign::Middle);
            }
            y += hh;
            for (size_t i = 0; i < all.size(); ++i) {
                const AchievementDef& a = all[i];
                if (a.category != k.id) continue;
                Rect row{area.x, y, w, rh - ui.s(4)};
                y += rh;
                std::string id = "l" + std::to_string(i);
                const Rect check{cTrack, row.center().y - box * 0.5f, box, box};
                // Valider follows it (or stops); with the mouse, a click on its box.
                if (ui.hotspot(id, row) && (!g_.app.input().mouseReleased(SDL_BUTTON_LEFT) || check.expanded(ui.s(6)).contains(g_.app.input().mousePos())))
                    toggleTrack(a);
                // « NOUVEAU » (an achievement added by an update): seen on focus (pointed at) or a click.
                const bool unseen = g_.achievements.isUnseen(a.id);  // 2.84: new since the last visit
                const bool fresh = ui.newBadge(id, row, "ach." + a.id, false, true) || unseen;
                bool focus = ui.focused(id);
                if (focus) selected_ = static_cast<int>(i);
                if (row.bottom() < area.y || row.y > area.bottom()) continue;
                if (unseen) {  // a golden glow inside the row
                    const float pulse = 0.5f + 0.5f * std::sin(t_ * 4.0f);
                    ui.r().fillRoundedRect(row, ui.s(6), Color{255, 196, 70, static_cast<uint8_t>(22 + 18 * pulse)});
                    ui.r().drawRoundedRect(row, ui.s(6), Color{255, 196, 70, static_cast<uint8_t>(110 + 80 * pulse)}, std::max(1.0f, ui.s(1.5f)));
                }
                if (focus) ui.r().fillRoundedRect(row, ui.s(6), k.color.withAlpha(36));
                bool done = g_.achievements.unlocked(a.id);
                Vec2 dot{row.x + ui.s(14), row.center().y};
                if (done) ui.r().fillCircle(dot, ui.s(6), k.color);
                else ui.r().drawCircle(dot, ui.s(6), g_.achievements.available(a) ? k.color : Color{120, 130, 160, 120}, ui.s(1.5f));
                const float pill = fresh ? ui.s(8) + ui.newPillWidth(true) : 0.0f;
                Vec2 nsz = ui.label(ui.elide(a.name, FontFace::Bold, fz(ui, 16), cDesc - cName - ui.s(14) - pill), {cName, row.center().y}, fz(ui, 16),
                                    done ? th.text : th.textDim, Align::Left, FontFace::Bold, VAlign::Middle);
                if (fresh) ui.drawNewPill(cName + nsz.x + pill, row.center().y, true);
                ui.label(ui.elide(a.description, FontFace::Body, fz(ui, 15), cProg - cDesc - ui.s(16)), {cDesc, row.center().y}, fz(ui, 15), th.textDim, Align::Left,
                         FontFace::Body, VAlign::Middle);
                Color sc;
                std::string st = statusText(a, sc);
                if (done) {
                    std::string d = g_.achievements.unlockDate(a.id);
                    st = d.size() >= 10 ? "Obtenu le " + d.substr(8, 2) + "/" + d.substr(5, 2) + "/" + d.substr(0, 4) : "Obtenu";
                } else if (!g_.achievements.available(a)) {
                    st = "Verrouillé";
                }
                ui.label(ui.elide(st, FontFace::Body, fz(ui, 15), cTrack - cProg - ui.s(16)), {cProg, row.center().y}, fz(ui, 15), sc, Align::Left, FontFace::Body,
                         VAlign::Middle);
                if (!done) drawCheckBox(check, g_.achievements.isTracked(a.id), focus || ui.mouseOver(check));
                drawStarRow(ui.r(), {cStars, row.center().y}, ui.s(14), a.stars, Color{255, 214, 90, static_cast<uint8_t>(done ? 255 : 150)}, Color{90, 100, 130, 110});
            }
        }
        ui.endScroll();
    }

    GameServices& g_;
    bool fromPause_ = false;  // over a paused run: « Retour » goes back to it
    cframe::Backdrop bg_;
    AchievementInputs inputs_;
    // 2.52: the suggestions (computed on entry), the bosses' levels, a message about « Suivre ».
    std::vector<AchievementSuggestion> suggestions_;
    std::shared_ptr<const CreatureAtlas> atlas_;
    bool suggestionsStale_ = false;
    std::string flash_;
    float flashT_ = 0.0f;
    // 2.153: the star system (display only).
    std::vector<MoonPlace> place_;
    std::vector<float> planetR_;
    std::vector<Body> planets_, moons_;
    SystemCamera cam_;
    bool camReady_ = false;
    Mode mode_ = Mode::Overview;
    int planet_ = 0;
    V3 nova_, novaVel_, flyTo_;
    bool flying_ = false, novaLeft_ = false;
    int flyMoon_ = -1, near_ = -1;
    std::vector<V3> trail_;
    float trailT_ = 0.0f;
    std::vector<TexturePtr> planetTex_;
    std::vector<TexturePtr> moonTex_;
    TexturePtr sunTex_, ringTex_, hazeTex_;
    std::vector<SDL_Vertex> verts_;
    std::vector<int> idx_;
    std::vector<char> front_;  // a globe's points facing the camera
    int selected_ = 0;
    int view_ = 0;
    std::vector<int> fresh_;  // 2.84: the unlocks new since the last visit (catalogue indices), oldest first
    int freshAt_ = -1;        // the one « Voir les nouveaux » showed last
    // Zoom and rotation of the system (display only).
    float zoom_ = 1.0f;
    bool dragging_ = false;
    float dragMoved_ = 0.0f;
    Vec2 dragLast_;
    int centerOn_ = -1;
    float t_ = 0.0f;
    float refresh_ = 2.0f;
};

}  // namespace

std::unique_ptr<Scene> makeAchievements(GameServices& g) { return std::make_unique<AchievementsScene>(g); }
std::unique_ptr<Scene> makeAchievementsFromPause(GameServices& g) { return std::make_unique<AchievementsScene>(g, true); }

std::vector<Rect> achievementsFreshPieces(const Scene* s) {
    const auto* a = dynamic_cast<const AchievementsScene*>(s);
    if (!a || a->fresh().empty()) return {};
    const Rect banner = a->freshBanner();
    const auto L = a->layoutFresh(banner);
    std::vector<Rect> out{banner, L.see, L.head};
    out.insert(out.end(), L.chips.begin(), L.chips.end());
    if (L.more.w > 0.0f) out.push_back(L.more);
    return out;
}

}  // namespace cosmic
