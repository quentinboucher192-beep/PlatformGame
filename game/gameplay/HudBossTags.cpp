// 2.129: the floating bars of the bosses that fight without being the level's boss fight (the guardians of an ambush,
// in the campaign and in the raids; docs/RAIDS.md « Barre flottante des boss d'embuscade »). Display only.
//
// A compact bar over the boss, following it: its name in small, the icons of its state (shield, carapace, rage), its
// health in a wrought frame (assets/ui/boss_tag.png, tools/assetgen/boss_tag.py: textures only, no shape drawn by hand)
// with the loss fading and the marks of its phases; it swells a little when the boss is hit. Placed with the world
// labels' rules (Hud::placeWorldLabel): moved up past the names over the players and the other bars, never under a
// panel of the HUD (beside one, a little, else not shown); not drawn while the boss is out of view (its arrow shows it).

#include <algorithm>
#include <cmath>

#include "engine/resources/ResourceManager.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyMechanics.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/Hud.h"
#include "game/gameplay/HudFade.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

constexpr const char* kTagSheet = "ui/boss_tag.png";
// The cells of the sheet (tools/assetgen/boss_tag.py).
constexpr Rect kBack{0, 0, 480, 72}, kFront{0, 72, 480, 72}, kGlow{0, 216, 480, 72};
constexpr Rect kFrontRage{0, 288, 480, 72}, kFrontShield{0, 360, 480, 72}, kFrontCarapace{0, 432, 480, 72};
constexpr Rect kFill{0, 144, 392, 20}, kFillRage{0, 164, 392, 20}, kLoss{0, 184, 392, 20};
constexpr Rect kNotch{400, 144, 12, 32};
constexpr Rect kIconShield{416, 144, 32, 32}, kIconCarapace{448, 144, 32, 32}, kIconRage{480, 144, 32, 32};

/// Whether the level places `e` as its boss (its big bar is the HUD's).
bool levelBoss(const GameWorld& w, const Enemy& e) {
    if (e.objectId().empty()) return false;
    for (const auto& o : w.level().objects)
        if (o.id == e.objectId()) return o.type == "enemy" && o.prop<bool>("boss", false);
    return false;
}

/// The fight of `e` without the question of the level's boss: a boss, alive, awake, shown, engaged or hurt.
bool fighting(const GameWorld& w, const Enemy& e) {
    if (!e.def().isBoss || !e.alive() || e.dormant() || e.disguised() || &e == w.activeBoss()) return false;
    return e.engaged() || e.hpRatio() < 0.999f;
}

/// Its state, as the bar shows it.
struct TagLook {
    bool shield = false, carapace = false, rage = false;
};
TagLook lookOf(const Enemy& e) {
    TagLook l;
    l.shield = e.warded() || e.intangible() || e.inAshes() || e.def().frontShield.has_value();
    l.carapace = e.raidGuarded() || e.mech().plates > 0 || e.curled();
    l.rage = e.enraged() || e.mech().enraged;
    return l;
}

/// Where its sprite shows on screen (the visible pixels of the frame drawn now), else its box.
Rect spriteOf(ResourceManager& res, const Enemy& e, const WorldView& view) {
    const Animator& a = e.animator();
    const AnimationSetPtr& set = a.set();
    if (!set) return view.toScreen(e.box);
    const Rect src = a.sourceRect();
    const Rect seen = res.visibleBox(*set, src);
    const Vec2 frame{static_cast<float>(set->frameWidth), static_cast<float>(set->frameHeight)};
    const bool flip = e.facing < 0.0f;
    const Rect r = view.toScreen(HudFade::visiblePart(a.destRect(e.box.bottomCenter(), flip, e.def().scale), frame, seen, flip));
    return r.w > 0.0f && r.h > 0.0f ? r : view.toScreen(e.box);
}

TextStyle tagStyle(float px, Color c, float shadow) {
    TextStyle s;
    s.size = px;
    s.color = c;
    s.face = FontFace::Bold;
    s.align = Align::Left;
    s.valign = VAlign::Middle;
    s.shadow = true;
    s.shadowOffset = shadow;
    return s;
}

}  // namespace

bool Hud::floatingBar(const GameWorld& w, const Enemy& e) { return fighting(w, e) && !levelBoss(w, e); }

void Hud::updateBossTags(GameWorld& w, float dt) {
    for (auto& [uid, t] : tags_) t.alive = false;
    for (const auto& e : w.enemies()) {
        if (!e->def().isBoss || !e->alive()) continue;
        TagState& t = tags_[e->uid()];
        t.alive = true;
        const float hp = std::clamp(e->hpRatio(), 0.0f, 1.0f);
        if (t.last < 0.0f) {
            t.delayed = hp;  // first seen: no loss yet
        } else if (hp < t.last - 1e-4f) {
            t.pulse = 1.0f;  // a blow: it swells, the loss holds a moment before fading
            t.hold = 0.3f;
        }
        if (hp >= t.delayed) t.delayed = hp;  // healed: nothing lost to show
        else if (t.hold > 0.0f) t.hold -= dt;
        else t.delayed = approach(t.delayed, hp, dt * 0.45f);
        t.last = hp;
        t.pulse = std::max(0.0f, t.pulse - dt / 0.3f);
        if (t.levelBoss < 0) t.levelBoss = levelBoss(w, *e) ? 1 : 0;
        const bool on = t.levelBoss == 0 && fighting(w, *e);
        t.shown = on ? std::min(1.0f, t.shown + dt / 0.25f) : 0.0f;
    }
    for (auto it = tags_.begin(); it != tags_.end();)
        it = it->second.alive ? std::next(it) : tags_.erase(it);
}

void Hud::drawBossTags(UIContext& ui, GameWorld& w, const WorldView& view) {
    bossTags_.clear();
    struct Candidate {
        const Enemy* e;
        TagState* t;
        Rect sprite;  // on screen
        float headY;  // the top of its head on screen (eased)
    };
    const float W = ui.screenW(), H = ui.screenH();
    const Rect screen{0.0f, 0.0f, W, H};
    std::vector<Candidate> list;
    for (const auto& e : w.enemies()) {
        auto it = tags_.find(e->uid());
        if (it == tags_.end()) continue;
        TagState& t = it->second;
        if (t.levelBoss != 0 || !fighting(w, *e)) continue;
        // Its top: the visible top of its frame (eased: its frames' tops vary) or of its box.
        const Rect box = view.toScreen(e->box);
        const Rect sprite = spriteOf(w.resources(), *e, view);
        if (!sprite.intersects(screen) && !box.intersects(screen)) continue;  // out of view: its arrow shows it
        const float above = std::max(0.0f, (box.y - sprite.y) / std::max(0.01f, view.scale));  // world pixels over the box
        t.head = t.headSet ? t.head + (above - t.head) * 0.2f : above;
        t.headSet = true;
        list.push_back({e.get(), &t, sprite.united(box), box.y - t.head * view.scale});
    }
    if (list.empty()) return;
    // The lowest first: a bar above is moved up past the bars under it (ties by uid).
    std::sort(list.begin(), list.end(), [](const Candidate& a, const Candidate& b) {
        if (a.headY != b.headY) return a.headY > b.headY;
        return a.e->uid() < b.e->uid();
    });
    TexturePtr tex = w.resources().texture(kTagSheet, false);
    if (!tex) return;

    // What it keeps out of: the names over the players and the prompt (moved up past them), the HUD's blocks and panels,
    // the titles and hints of the last frame, a scene's panels (beside one, a little, else not shown).
    std::vector<Rect> taken = teamLabels_;
    if (!promptRect_.empty()) taken.push_back(promptRect_);
    std::vector<Rect> panels;
    auto panel = [&](const Rect& r) {
        if (r.w > 0.0f && r.h > 0.0f) panels.push_back(r);
    };
    for (int k = 0; k < kFadeBlocks; ++k) panel(drawn_[static_cast<size_t>(k)].empty() ? lastDrawn_[static_cast<size_t>(k)] : drawn_[static_cast<size_t>(k)]);
    panel(teamPanel_);
    for (const Rect& r : hintAvoid_) panel(r);
    for (const Rect& r : titleRects_) panel(r);
    for (const Rect& r : hintRects_) panel(r);
    for (const Rect& r : labelAvoid_) panel(r);

    Renderer& r = ui.r();
    const float baseW = std::clamp(ui.s(260), 190.0f, 460.0f);
    const float baseFont = std::clamp(ui.s(16), 12.0f, 26.0f);
    for (Candidate& c : list) {
        const Enemy& e = *c.e;
        TagState& t = *c.t;
        // A blow: the bar swells a little (eased out).
        const float swell = 1.0f + 0.12f * t.pulse * t.pulse;
        const float barW = baseW * swell, u = barW / kTagFrameW, barH = kTagFrameH * u;
        const float fs = baseFont * swell;
        const TagLook look = lookOf(e);
        // The line over the bar: its state's icons, then its name (shortened to the room left), centred.
        const int icons = (look.shield ? 1 : 0) + (look.carapace ? 1 : 0) + (look.rage ? 1 : 0);
        const float iconPx = std::round(fs * 1.3f), iconGap = std::max(2.0f, fs * 0.25f);
        const float iconsW = icons > 0 ? icons * iconPx + (icons - 1) * iconGap + iconGap * 2.0f : 0.0f;
        const float room = std::max(barW * 1.2f - iconsW, barW * 0.5f);
        const std::string& fullName = e.def().name.empty() ? e.def().bossTitle : e.def().name;
        const std::string name = ui.elide(fullName, FontFace::Bold, fs / ui.s(1.0f), room);
        const Vec2 nameSz = ui.text().measure(name, FontFace::Bold, fs);
        const float lineH = std::max(nameSz.y, iconPx);
        const float lineW = iconsW + nameSz.x;
        const float gap = std::max(1.0f, ui.s(2));
        const float boxW = std::max(barW, lineW), boxH = lineH + gap + barH;
        const float cx = c.sprite.center().x;
        const float lift = std::max(3.0f, ui.s(6));
        Rect box{cx - boxW * 0.5f, c.headY - lift - boxH, boxW, boxH};
        box.x = std::clamp(box.x, ui.s(4), std::max(ui.s(4), W - box.w - ui.s(4)));
        std::optional<Rect> placed = placeWorldLabel(box, taken, panels, W, H, ui.s(2), ui.s(2));
        if (!placed) {
            // A panel over its head (the progress bar, the top of the HUD): just under that panel, over the top of its body,
            // as long as it stays on its upper half.
            float floor = std::max(0.0f, ui.s(2));
            for (const Rect& p : panels)
                if (p.x < box.right() && p.right() > box.x && p.y < c.headY) floor = std::max(floor, p.bottom() + ui.s(4));
            Rect lower = box;
            lower.y = std::max(box.y, floor);
            if (lower.y > box.y && lower.bottom() <= c.sprite.y + c.sprite.h * 0.45f)
                placed = placeWorldLabel(lower, taken, panels, W, H, ui.s(2), ui.s(2));
        }
        if (!placed) {
            // No room over it (the top of the screen, a panel): under its feet, as long as that is on screen.
            Rect under = box;
            under.y = c.sprite.bottom() + lift;
            if (under.bottom() <= H) placed = placeWorldLabel(under, taken, panels, W, H, ui.s(2), ui.s(2));
        }
        if (!placed) continue;
        box = *placed;
        taken.push_back(box);
        bossTags_.push_back({e.uid(), box, {box.center().x - barW * 0.5f, box.bottom() - barH, barW, barH}});
        const Rect frame = bossTags_.back().bar;
        const float a = std::clamp(t.shown, 0.0f, 1.0f);
        const Color white = Color::white().withAlphaF(a);
        // The line: icons, then the name.
        float x = box.center().x - lineW * 0.5f;
        const float ly = box.y + lineH * 0.5f;
        auto icon = [&](bool on, const Rect& src) {
            if (!on) return;
            r.drawTexture(*tex, &src, {x, ly - iconPx * 0.5f, iconPx, iconPx}, white);
            x += iconPx + iconGap;
        };
        if (icons > 0) {
            icon(look.shield, kIconShield);
            icon(look.carapace, kIconCarapace);
            icon(look.rage, kIconRage);
            x += iconGap;
        }
        ui.text().draw(name, {x, ly}, tagStyle(fs, Color{255, 226, 232, 255}.withAlphaF(a), std::max(1.0f, ui.s(1.5f))));
        // The bar: the plate, the loss fading, the health, the phases' marks, the rim (its state's), a glow when hit.
        r.drawTexture(*tex, &kBack, frame, white);
        const Rect gauge{frame.x + kTagGaugeX * u, frame.y + kTagGaugeY * u, kTagGaugeW * u, kTagGaugeH * u};
        const float hp = std::clamp(e.hpRatio(), 0.0f, 1.0f), lost = std::clamp(t.delayed, hp, 1.0f);
        if (lost > hp + 0.001f) {
            const float fade = std::clamp(0.45f + (lost - hp) * 6.0f + (t.hold > 0.0f ? 1.0f : 0.0f), 0.0f, 1.0f);
            const Rect src{kLoss.x, kLoss.y, kLoss.w * lost, kLoss.h};
            r.drawTexture(*tex, &src, {gauge.x, gauge.y, gauge.w * lost, gauge.h}, Color::white().withAlphaF(a * fade));
        }
        if (hp > 0.0f) {
            const Rect& fill = look.rage ? kFillRage : kFill;
            const Rect src{fill.x, fill.y, fill.w * hp, fill.h};
            r.drawTexture(*tex, &src, {gauge.x, gauge.y, gauge.w * hp, gauge.h}, white);
        }
        for (const auto& ph : e.def().phases) {
            if (ph.hpThreshold >= 0.999f || ph.hpThreshold <= 0.001f) continue;
            const float nx = gauge.x + gauge.w * ph.hpThreshold;
            r.drawTexture(*tex, &kNotch, {nx - kNotch.w * 0.5f * u, frame.y + 20.0f * u, kNotch.w * u, kNotch.h * u}, white);
        }
        const Rect& rim = look.carapace ? kFrontCarapace : look.shield ? kFrontShield : look.rage ? kFrontRage : kFront;
        r.drawTexture(*tex, &rim, frame, white);
        if (t.pulse > 0.0f) r.drawTexture(*tex, &kGlow, frame, Color{255, 200, 210, 255}.withAlphaF(a * 0.55f * t.pulse), BlendMode::Additive);
    }
    // What else is written over the world keeps out of them too (the thoughts of a raid's simulated players, the arrows).
    for (const BossTag& b : bossTags_) teamLabels_.push_back(b.box);
}

}  // namespace cosmic
