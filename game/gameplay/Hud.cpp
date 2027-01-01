#include "game/gameplay/Hud.h"

#include "ui/screens/OutremondeHud.h"

#include <algorithm>
#include <format>
#include <cmath>

#include "engine/core/Application.h"
#include "engine/core/Perf.h"
#include "engine/rendering/HudArt.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/BossBadge.h"
#include "game/gameplay/EnemyArrows.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/HudFade.h"
#include "game/gameplay/entities/Entities.h"
#include "game/powers/Powers.h"
#include "game/records/Records.h"
#include "engine/resources/ResourceManager.h"
#include "saves/Settings.h"
#include "ui/widgets/Glyphs.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {
constexpr const char* kHudIcons = "ui/icons_hud.png";
enum HudIcon { HeartFull = 0, HeartEmpty, Energy, Shard, Relic, Skull, Clock, EnemyIcon, Star, Lock, Check };

TextStyle style(UIContext& ui, float size, Color c, FontFace f = FontFace::Bold, Align a = Align::Left,
                VAlign v = VAlign::Top) {
    TextStyle s;
    s.size = ui.s(size);
    s.color = c;
    s.face = f;
    s.align = a;
    s.valign = v;
    s.shadow = true;
    s.shadowOffset = ui.s(2);
    return s;
}
}  // namespace

void Hud::update(GameWorld& w, float dt) {
    time_ += dt;
    // A team online: this computer's player is the one of the solo HUD (its hearts and energy eased as alone).
    const Player& p = soloSeatIn(w) ? w.playerAt(team_.soloSeat) : w.player();
    if (w.coop()) {
        // Each player of the team, eased the same way (the rows of the team panel: the solo HUD's pieces).
        const size_t n = static_cast<size_t>(w.teamSize());
        if (teamHealth_.size() != n) {
            teamHealth_.assign(n, 0.0f);
            teamEnergy_.assign(n, 0.0f);
            for (size_t i = 0; i < n; ++i) {
                teamHealth_[i] = static_cast<float>(w.playerAt(static_cast<int>(i)).health);
                teamEnergy_[i] = w.playerAt(static_cast<int>(i)).energy;
            }
        }
        for (size_t i = 0; i < n; ++i) {
            const Player& q = w.playerAt(static_cast<int>(i));
            teamHealth_[i] = approach(teamHealth_[i], static_cast<float>(q.health), dt * 6.0f);
            teamEnergy_[i] = lerpf(teamEnergy_[i], q.energy, damp(10.0f, dt));
        }
    }
    displayedHealth_ = approach(displayedHealth_, static_cast<float>(p.health), dt * 6.0f);
    displayedEnergy_ = lerpf(displayedEnergy_, p.energy, damp(10.0f, dt));
    if (w.stats().shards != lastShards_) {
        lastShards_ = w.stats().shards;
        shardPulse_ = 1.0f;
    }
    shardPulse_ = std::max(0.0f, shardPulse_ - dt * 3.0f);
    if (track_.valid() && w.coop()) {
        // 2.62: the team's progress is its most advanced player's (a soul counts where it waits).
        teamHints_.resize(static_cast<size_t>(w.teamSize()), 0);
        teamAt_.assign(static_cast<size_t>(w.teamSize()), 0.0f);
        progress_ = 0.0f;
        for (int i = 0; i < w.teamSize(); ++i) {
            const GameWorld::TeamMember& m = w.member(i);
            if (m.presence == GameWorld::Presence::Gone) continue;
            const Vec2 at = m.presence == GameWorld::Presence::Down ? m.soul : w.playerAt(i).box.bottomCenter();
            teamAt_[static_cast<size_t>(i)] = track_.project(at, teamHints_[static_cast<size_t>(i)]);
            progress_ = std::max(progress_, teamAt_[static_cast<size_t>(i)]);
        }
        if (w.state() == WorldState::Completed || w.state() == WorldState::Outro) progress_ = 1.0f;
        bestProgress_ = std::max(bestProgress_, progress_);
        shownProgress_ = lerpf(shownProgress_, bestProgress_, damp(6.0f, dt));
    } else if (track_.valid()) {
        progress_ = track_.project(p.box.bottomCenter(), trackHint_);
        if (w.state() == WorldState::Completed || w.state() == WorldState::Outro) progress_ = 1.0f;
        bestProgress_ = std::max(bestProgress_, progress_);
        shownProgress_ = lerpf(shownProgress_, bestProgress_, damp(6.0f, dt));
    }
    if (Enemy* b = w.activeBoss()) bossBarDelayed_ = approach(bossBarDelayed_, b->hpRatio(), dt * 0.35f);
    else bossBarDelayed_ = 1.0f;
    updateBossTags(w, dt);  // 2.129: the floating bars (their loss, their swell)
    // 2.60: each block toward its opacity (faded while something important is under it).
    for (size_t i = 0; i < fade_.size(); ++i) fade_[i] = HudFade::step(fade_[i], covered_[i], dt);

    // Countdown warnings during the last 10 seconds.
    const LevelTimer& t = w.timer();
    if (t.hasLimit() && t.running()) {
        int sec = static_cast<int>(std::ceil(t.remaining()));
        if (sec != lastSecond_) {
            lastSecond_ = sec;
            if (sec <= 10 && sec > 0) w.playSound("sounds/timer_warning.wav", 0.5f, sec <= 3 ? 1.2f : 1.0f);
            else if (sec <= 30 && sec > 10) w.playSound("sounds/timer_tick.wav", 0.25f);
        }
    }
}

namespace {
/// Where an animated sprite shows on screen: the visible pixels of the frame drawn now.
Rect spriteOnScreen(ResourceManager& res, const Animator& a, Vec2 feet, bool flip, float scale, const WorldView& view) {
    const AnimationSetPtr& set = a.set();
    if (!set) return {};
    const Rect src = a.sourceRect();
    const Rect seen = res.visibleBox(*set, src);
    const Vec2 frame{static_cast<float>(set->frameWidth), static_cast<float>(set->frameHeight)};
    return view.toScreen(HudFade::visiblePart(a.destRect(feet, flip, scale), frame, seen, flip));
}
}  // namespace

void Hud::occupied(std::vector<Rect>& out) const {
    auto add = [&out](const Rect& r) {
        if (!r.empty()) out.push_back(r);
    };
    for (const Rect& r : drawn_) add(r);
    add(teamPanel_);
    for (const Rect& r : titleRects_) add(r);
    for (const Rect& r : hintRects_) add(r);
    for (const Rect& r : hintAvoid_) add(r);
    for (const Rect& r : labelAvoid_) add(r);
    for (const BossTag& t : bossTags_) add(t.box);
}

Rect Hud::novaOnScreen(GameWorld& w, const WorldView& view) {
    const Player& p = w.player();
    if (p.state() == PlayerState::Hidden) return {};
    return spriteOnScreen(w.resources(), p.anim, p.box.bottomCenter(), p.facing < 0.0f, 1.0f, view);
}

Rect Hud::bossOnScreen(GameWorld& w, const WorldView& view) {
    const Enemy* b = w.activeBoss();
    if (!b || !b->alive() || b->dormant()) return {};
    return spriteOnScreen(w.resources(), b->animator(), b->box.bottomCenter(), b->facing < 0.0f, b->def().scale, view);
}

void Hud::warmUp(GameWorld& w) {
    // The sheets are read once (a few milliseconds each): while the level loads, not in the fight.
    ResourceManager& res = w.resources();
    auto read = [&](const AnimationSetPtr& set) {
        if (set && !set->clips.empty()) res.visibleBox(*set, set->frameRect(set->clips.begin()->second, 0));
    };
    read(w.player().anim.set());
    for (const auto& o : w.level().objects) {
        if (o.type != "enemy") continue;
        const EnemyDefinition* def = w.enemyDefinition(o.propStr("enemy"));
        // The level's boss, and (2.129) every boss of a fight that is not the level's (an ambush's guardians: their
        // floating bars sit on their heads).
        if (!def || (!o.prop<bool>("boss", false) && !def->isBoss)) continue;
        if (!def->assetRoot.empty()) res.pushMount(def->assetRoot);
        read(res.animation(def->animation));
        if (!def->assetRoot.empty()) res.popMount();
    }
}

CoverageProbe* Hud::threatProbe(const GameWorld& w, const GameplaySettings& s) {
    probeArmed_ = false;
    const Enemy* b = w.activeBoss();
    if (!s.fadeHud || !fadeAllowed_ || !b || !b->alive()) return nullptr;
    probe_.watch(drawn_.data(), drawn_.size());
    probe_.ignore(static_cast<size_t>(HudElement::Boss));  // the boss's bar gives way to Nova only
    probeArmed_ = true;
    return &probe_;
}

template <class F>
void Hud::drawBlock(UIContext& ui, int block, F&& draw) {
    DrawGroup group(ui.r(), fade_[static_cast<size_t>(block)]);
    draw();
    drawn_[static_cast<size_t>(block)] = group.area();
}

void Hud::render(UIContext& ui, GameWorld& w, const WorldView& view, const LevelRecord* record,
                 const GameplaySettings& settings) {
    PERF_SCOPE("Rendu : interface du niveau");  // 2.143.1: « Rendu » told by its parts
    bool cinematic = w.cinematic().active() || w.state() == WorldState::Intro || w.state() == WorldState::Outro;
    {
        // 2.60: what is under each block, where it was drawn the last frame: Nova, the boss, an
        // attack of the boss (the probe armed before the world was drawn). update() fades them.
        const bool fading = settings.fadeHud && fadeAllowed_ && !cinematic;
        // 2.62: in a team, every player in play counts as Nova does alone.
        Rect novas[GameWorld::kMaxTeam];
        int seen = 1;
        if (fading && w.coop()) {
            seen = 0;
            for (int k = 0; k < w.teamSize(); ++k) {
                if (w.member(k).presence != GameWorld::Presence::Playing) continue;
                GameWorld::PlayerScope who(w, k);
                novas[seen++] = novaOnScreen(w, view);
            }
        } else if (fading) {
            novas[0] = novaOnScreen(w, view);
        }
        const Rect boss = fading ? bossOnScreen(w, view) : Rect{};
        for (int i = 0; i < kFadeBlocks; ++i) {
            const bool attack = probeArmed_ && probe_.touched(static_cast<size_t>(i));
            const bool bar = i == static_cast<int>(HudElement::Boss);
            bool hidden = HudFade::covered(drawn_[static_cast<size_t>(i)], seen > 0 ? novas[0] : Rect{}, boss, attack, bar);
            for (int k = 1; k < seen && !hidden; ++k) hidden = HudFade::covered(drawn_[static_cast<size_t>(i)], novas[k], boss, attack, bar);
            covered_[static_cast<size_t>(i)] = fading && hidden;
        }
        probeArmed_ = false;
        lastDrawn_ = drawn_;  // 2.129: a block drawn by the scene after render (the ghosts' box) keeps its last place
        drawn_.fill(Rect{});
    }
    promptRect_ = {};
    bossTags_.clear();
    if (float slow = w.timeSlowRemaining(); slow > 0.0f && !cinematic) {
        // Time slow: violet veil on the edges, and the seconds left under the energy bar.
        float k = std::min(1.0f, slow / 0.4f);
        Color v{150, 90, 255, 255};
        HudArt art(ui.r(), ui.app().resources());
        art.fade({0, 0, ui.screenW(), ui.s(120)}, v.withAlpha(static_cast<uint8_t>(60 * k)), HudArt::Side::Top);
        art.fade({0, ui.screenH() - ui.s(120), ui.screenW(), ui.s(120)}, v.withAlpha(static_cast<uint8_t>(60 * k)), HudArt::Side::Bottom);
        art.fade({0, 0, ui.s(140), ui.screenH()}, v.withAlpha(static_cast<uint8_t>(50 * k)), HudArt::Side::Left);
        art.fade({ui.screenW() - ui.s(140), 0, ui.s(140), ui.screenH()}, v.withAlpha(static_cast<uint8_t>(50 * k)), HudArt::Side::Right);
    }
    if (!cinematic) {
        auto at = [&](HudElement e) { return place(ui, w, settings, e); };
        // L'Outremonde: none of these places depends on the block of its bar (never a loop); the boss's one is kept free
        // out of a fight too, so that nothing jumps when it comes.
        vifEvite_.clear();
        if (w.outremonde)
            for (const HudElement e : {HudElement::Vitals, HudElement::Powers, HudElement::Timer, HudElement::Boss})
                if (hudVisible(settings, e)) vifEvite_.push_back(area(ui, w, e, at(e)));
        auto id = [](HudElement e) { return static_cast<int>(e); };
        teamPanel_ = {};
        const bool solo = !w.coop() || raidView_ || soloSeatIn(w);
        if (w.coop() && !raidView_ && !soloSeatIn(w)) {
            // 2.62, one PC: the team panel (every player's hearts, energy, powers and state, with the solo HUD's own pieces)
            // in place of the vitals and the powers of one player (it fades as the vitals would).
            drawBlock(ui, id(HudElement::Vitals), [&] { drawTeamPanel(ui, w, settings); });
        } else if (hudVisible(settings, HudElement::Vitals)) {
            // Alone, a raid (scoped by its scene), a team online (this computer's player): the solo vitals.
            Place p = at(HudElement::Vitals);
            GameWorld::PlayerScope who(w, soloSeatIn(w) ? team_.soloSeat : w.currentPlayer());
            drawBlock(ui, id(HudElement::Vitals), [&] { drawVitals(ui, w, p.o, p.k); });
        }
        if (solo && hudVisible(settings, HudElement::Powers)) {
            Place p = at(HudElement::Powers);
            GameWorld::PlayerScope who(w, soloSeatIn(w) ? team_.soloSeat : w.currentPlayer());
            drawBlock(ui, id(HudElement::Powers), [&] { drawPowers(ui, w, p.o, p.k); });
        }
        // 2.65 (raids): the raid's own HUD takes the top (minimap, objectives): no timer, shards,
        // progress, kills nor ambush banner there.
        if (!raidView_ && hudVisible(settings, HudElement::Timer)) {
            Place p = at(HudElement::Timer);
            drawBlock(ui, id(HudElement::Timer), [&] { drawTimer(ui, w, record, p.o, p.k); });
        }
        if (w.coop() && !raidView_ && soloSeatIn(w)) drawBlock(ui, kStatusBlock, [&] { drawTeamPanel(ui, w, settings); });  // the others
        if (!raidView_ && hudVisible(settings, HudElement::Collectibles)) {
            Place p = at(HudElement::Collectibles);
            drawBlock(ui, id(HudElement::Collectibles), [&] { drawCollectibles(ui, w, p.o, p.k); });
        }
        if (hudVisible(settings, HudElement::Boss)) {
            Place p = at(HudElement::Boss);
            drawBlock(ui, id(HudElement::Boss), [&] { drawBoss(ui, w, p.o, p.k); });
        }
        if (!raidView_ && exploration_.total == 0 && hudVisible(settings, HudElement::Progress)) {  // L'Outremonde has no finish line
            Place p = at(HudElement::Progress);
            drawBlock(ui, id(HudElement::Progress), [&] { drawProgress(ui, w, p.o, p.k, p.width); });
        }
        // 2.191: not in L'Outremonde (its creatures come back at every visit: nothing to count).
        if (!raidView_ && exploration_.total == 0 && hudVisible(settings, HudElement::Enemies)) drawBlock(ui, id(HudElement::Enemies), [&] { drawEnemies(ui, w, at(HudElement::Enemies)); });
        if (!raidView_ && hudVisible(settings, HudElement::Ambush) && (w.activeAmbush() || (editorPreview_ && !w.ambushes().empty())))
            drawBlock(ui, id(HudElement::Ambush), [&] { drawAmbush(ui, w, at(HudElement::Ambush)); });
        teamLabels_.clear();
        if (w.coop()) {
            drawTeamLabels(ui, w, view, settings.teamArrows, settings.teamArrowReach);  // names over the players, souls and their revival
            if (settings.showInputHints && team_.promptPlayer >= 0 && team_.promptPlayer < w.teamSize() &&
                w.member(team_.promptPlayer).presence == GameWorld::Presence::Playing) {
                GameWorld::PlayerScope local(w, team_.promptPlayer);
                drawInteractPrompt(ui, w, view);
            }
        } else {
            drawBlock(ui, kStatusBlock, [&] { drawStatus(ui, w, settings); });
            if (settings.showInputHints && !w.player().formes().wheel) drawInteractPrompt(ui, w, view);
            drawLavaGauge(ui, w, view);
        }
        // 2.129: over each boss fighting without being the level's boss (an ambush's guardians), its floating bar: after
        // the blocks, the names and the prompt (it keeps off them), before the level's messages (off last frame's).
        if (settings.bossTags) drawBossTags(ui, w, view);
    }
    // L'Outremonde: nothing under the open wheel of the forms (its scroll is drawn over the HUD, in the middle).
    if (messagesVisible(settings) && !w.player().formes().wheel) {
        drawMessages(ui, w);
    } else {
        hintRects_.clear();
        titleRects_.clear();
    }
    drawCinematic(ui, w);
}

void Hud::drawLavaGauge(UIContext& ui, GameWorld& w, const WorldView& view) {
    HudArt art(ui.r(), ui.app().resources());
    const DamageZoneEntity* lava = nullptr;
    for (const auto& e : w.entities())
        if (auto* d = dynamic_cast<const DamageZoneEntity*>(e.get()); d && d->rising() && d->magmaLevel() > 0.0f) lava = d;
    if (!lava || !w.player().alive()) return;
    const Rect seen = view.visibleWorld();
    const float front = lava->front();
    const int dir = lava->riseDir();  // 2.176: a wall running sideways is behind the player, not under them
    if (dir == 0 ? front <= seen.bottom() : (dir == 1 ? front >= seen.x : front <= seen.right())) return;  // in sight: it says it itself
    const long tiles = std::max(1L, std::lround(lava->gapTo(w.player().box)));
    const std::string text = "Lave : " + std::to_string(tiles) +
                             (dir == 0 ? (tiles > 1 ? " cases sous vous" : " case sous vous") : (tiles > 1 ? " cases derrière vous" : " case derrière vous"));
    // A pill at the bottom of the screen, its glow stronger as the lava comes.
    const float near = std::clamp(1.0f - static_cast<float>(tiles - 4) / 16.0f, 0.0f, 1.0f);
    const float f = ui.fitFont(text, FontFace::Bold, 17, ui.screenW() - ui.s(40), 0.6f);
    const Vec2 size = ui.text().measure(text, FontFace::Bold, ui.s(f));
    const Rect box{ui.screenW() * 0.5f - size.x * 0.5f - ui.s(16), ui.screenH() - size.y - ui.s(34), size.x + ui.s(32), size.y + ui.s(14)};
    const float pulse = 0.5f + 0.5f * std::sin(w.time() * (4.0f + 6.0f * near));
    art.flat(box, 0.0f, Color{40, 10, 4, static_cast<uint8_t>(190 + 40 * near)});
    art.flat({box.x, box.bottom() - ui.s(3), box.w, ui.s(3)}, 0.0f, Color{255, 110, 40, static_cast<uint8_t>(120 + 135 * near * pulse)});
    ui.label(text, box.center(), f, Color{255, 200, 120, 255}, Align::Center, FontFace::Bold, VAlign::Middle);
}

// ------------------------------------------------------------------ layout

namespace {
int heartsOf(const GameWorld& w) { return w.player().maxHealth(); }
/// 2.155: riding, the creature's health and endurance under the energy bar: their height (0 on foot).
/// Simulation 50: the lava suit's reserve shows while it is not full (spent in the lava, filling again out of it).
bool suitRow(const Player& p) { return p.lavaSuit && p.lavaReserve() < kLavaReserve - 1e-3f; }
/// Simulation 57: what a blow left on her (poison, burn, slow, paralysis): a row of icons with their time left.
bool afflictionRow(const Player& p) { return p.alive() && (p.poisoned() || p.burning() || p.slowed() || p.stunned()); }
/// The rows under the energy bar: a mount's two (health, endurance), the Hélico's rotor, the lava suit's reserve, then the
/// row of what is on her (a taller one: its icons).
float mountRows(const Player& p, float s12, float s8) {
    const int rows = (p.mounted() ? 2 : (p.forme() == outremonde::Forme::Helico ? 1 : 0)) + (suitRow(p) ? 1 : 0);
    return static_cast<float>(rows) * (s12 + s8) + (afflictionRow(p) ? s12 * 2.0f + s8 : 0.0f);
}
float heartSize(int hearts) { return hearts > 12 ? 30.0f : (hearts > 8 ? 36.0f : 44.0f); }
/// 2.203: up to 15 hearts on one row as before; more (L'Outremonde goes to 50) wrap ten by ten.
int heartsPerRow(int hearts) { return hearts > 15 ? 10 : std::max(hearts, 1); }
/// The hearts' block: its width and its height, `hs` a heart, `gap` between two.
Vec2 heartsBlock(int hearts, float hs, float gap) {
    const int perRow = heartsPerRow(hearts), rows = (std::max(hearts, 1) + perRow - 1) / perRow;
    return {static_cast<float>(std::min(hearts, perRow)) * (hs + gap) - gap, static_cast<float>(rows) * (hs + gap) - gap};
}
/// 2.157: riding, the power bar shows the creature's attacks, then its way of moving (flight, climb, swim; a runner
/// only runs and jumps: no box for it).
int mountBoxes(const Player& p) {
    const Mount* m = p.mount();
    if (!m) return 0;
    const EnemyMount& mm = *m->def->mount;
    return static_cast<int>(std::min(mm.attacks.size(), EnemyMount::kMaxAttacks)) + (mm.kind == MountKind::Runner ? 0 : 1);
}
int powerBoxes(const Player& p) {
    if (p.mounted()) return mountBoxes(p);
    return std::max(static_cast<int>(p.powers().size()), std::max(0, p.powerSlots()));
}
int powerBoxes(const GameWorld& w) { return powerBoxes(w.player()); }
/// The slot counter after the powers (« 2 / 3 »), none while riding.
bool slotCounter(const Player& p) { return !p.mounted() && p.powerSlots() > 0; }
}  // namespace

Hud::Place Hud::place(UIContext& ui, const GameWorld& w, const GameplaySettings& s, HudElement e) const {
    const HudPlace& hp = s.hud[e];
    Place p;
    p.k = std::clamp(hp.scale, HudLayout::kMinScale, HudLayout::kMaxScale);
    float W = ui.screenW(), H = ui.screenH();
    bool custom = hp.custom && (e != HudElement::Progress || s.progressBar == 3);
    if (e == HudElement::Progress) p.width = std::min(W * 0.44f, ui.s(820)) * p.k;
    if (custom) {
        p.o = {hp.x * W, hp.y * H};
        return p;
    }
    switch (e) {
        case HudElement::Vitals: p.o = {ui.s(40), ui.s(34)}; break;
        case HudElement::Powers: {
            p.o = {ui.s(40), ui.s(140)};
            // 2.157: never under the vitals (taller while riding: the creature's health and endurance).
            if (hudVisible(s, HudElement::Vitals)) {
                const Rect v = area(ui, w, HudElement::Vitals, place(ui, w, s, HudElement::Vitals));
                const Rect a = area(ui, w, e, p);
                if (a.w > 0.0f && a.intersects(v)) p.o.y += v.bottom() - a.y + ui.s(4);
            }
            break;
        }
        case HudElement::Collectibles: p.o = {W * 0.5f, ui.s(34)}; break;
        case HudElement::Timer: p.o = {W - ui.s(40), ui.s(30)}; break;
        case HudElement::Boss: p.o = {W * 0.5f, H - ui.s(86) * p.k}; break;
        case HudElement::Splits: {
            // Right-aligned under the timer (wherever the timer is).
            Rect t = area(ui, w, HudElement::Timer, place(ui, w, s, HudElement::Timer));
            p.o = {t.right(), t.bottom() + ui.s(8)};
            if (p.o.y + ui.s(300) * p.k > H) p.o = {W - ui.s(36), ui.s(220)};
            break;
        }
        case HudElement::Progress: {
            // Centred, never under the power icons (left) nor the timer (right).
            Place pw = place(ui, w, s, HudElement::Powers);
            Rect powers = hudVisible(s, HudElement::Powers) ? area(ui, w, HudElement::Powers, pw) : Rect{};
            float powersRight = powers.w > 0.0f ? powers.right() + ui.s(70) : 0.0f;
            float left = (W - p.width) * 0.5f;
            if (s.progressBar == 1 && left < powersRight) {
                float right = left + p.width;
                left = powersRight;
                p.width = std::max(ui.s(300), right - left);
            }
            float y = s.progressBar == 2 ? H - ui.s(w.activeBoss() ? 178.0f : 82.0f) : ui.s(150);
            p.o = {left + p.width * 0.5f, y};
            break;
        }
        case HudElement::Enemies: {
            // On the left, under the power icons: the first of these places where it covers no
            // other element shown (in either mode) and stays on screen.
            GameplaySettings shown = s;
            shown.focusMode = false;
            auto freeAt = [&](Vec2 o) {
                Place q = p;
                q.o = o;
                Rect a = area(ui, w, e, q);
                if (a.right() > W || a.bottom() > H) return false;
                for (int i = 0; i < kHudElements; ++i) {
                    auto other = static_cast<HudElement>(i);
                    // The ambush's counter takes its place after this one (never a loop).
                    if (other == e || other == HudElement::Ambush || !hudVisible(shown, other)) continue;
                    Rect b = area(ui, w, other, place(ui, w, s, other));
                    if (b.w > 0.0f && a.intersects(b)) return false;
                }
                return true;
            };
            const Vec2 spots[] = {{ui.s(40), ui.s(262)}, {ui.s(40), ui.s(352)}, {ui.s(40), H * 0.42f}, {ui.s(40), H * 0.56f}};
            p.o = spots[0];
            for (const Vec2& o : spots)
                if (freeAt(o)) {
                    p.o = o;
                    break;
                }
            break;
        }
        case HudElement::Ambush: {
            // 2.62.2: on the left too, under « Ennemis vaincus »: the first of these places where
            // it covers no other element shown (in either mode) and stays on screen.
            GameplaySettings shown = s;
            shown.focusMode = false;
            auto freeAt = [&](Vec2 o) {
                Place q = p;
                q.o = o;
                Rect a = area(ui, w, e, q);
                if (a.right() > W || a.bottom() > H) return false;
                for (int i = 0; i < kHudElements; ++i) {
                    auto other = static_cast<HudElement>(i);
                    if (other == e || !hudVisible(shown, other)) continue;
                    Rect b = area(ui, w, other, place(ui, w, s, other));
                    if (b.w > 0.0f && a.intersects(b.expanded(ui.s(4)))) return false;
                }
                return true;
            };
            const Vec2 spots[] = {{ui.s(40), ui.s(262)}, {ui.s(40), ui.s(316)}, {ui.s(40), ui.s(370)}, {ui.s(40), H * 0.42f},
                                  {ui.s(40), H * 0.50f}, {ui.s(40), H * 0.58f}, {W * 0.5f - ui.s(260), ui.s(222)}};
            p.o = spots[0];
            for (const Vec2& o : spots)
                if (freeAt(o)) {
                    p.o = o;
                    break;
                }
            break;
        }
        default: break;
    }
    return p;
}

Rect Hud::area(UIContext& ui, const GameWorld& w, HudElement e, const Place& p) const {
    float k = p.k;
    auto S = [&](float v) { return ui.s(v) * k; };
    Vec2 o = p.o;
    switch (e) {
        case HudElement::Vitals: {
            int hearts = heartsOf(w);
            float hs = S(heartSize(hearts));
            const Vec2 block = heartsBlock(hearts, hs, S(4));
            float barW = S(4) + S(32) + S(260.0f * std::clamp(w.player().config().maxEnergy / 100.0f, 1.0f, 1.8f)) + S(2);
            return {o.x - S(4), o.y - S(4), std::max(block.x, barW) + S(8), block.y + S(12) + S(16) + S(10) + mountRows(w.player(), S(12), S(8))};
        }
        case HudElement::Powers: {
            int n = powerBoxes(w);
            const int relics = w.stats().totalRelics;
            const float relicW = relics > 0 && relics <= 3 ? static_cast<float>(relics) * S(46) : 0.0f;  // 2.174: their row under the powers
            const Vec2 barre = w.outremonde ? outremonde::barreTaille(ui, k) : Vec2{};  // the bar of objects, under them
            const float under = (relicW > 0.0f ? S(46) : 0.0f) + (barre.y > 0.0f ? barre.y + S(6) : 0.0f);
            if (n <= 0) return relicW > 0.0f || barre.y > 0.0f ? Rect{o.x - S(6), o.y - S(6), std::max(relicW, barre.x) + S(6), under} : Rect{};
            float textW = slotCounter(w.player()) ? S(10) + ui.text().measure("8 / 8", FontFace::Bold, S(18)).x : 0.0f;
            return {o.x - S(6), o.y - S(6), std::max({static_cast<float>(n) * S(72) - S(18) + textW + S(12), relicW + S(6), barre.x + S(6)}),
                    S(54) + S(36) + S(10) + under};
        }
        case HudElement::Collectibles:
            if (w.outremonde) return outremonde::hudZone(ui, w, o, k, vifEvite_);  // 2.192: lives, shards toward a life, purse
            return {o.x - S(153), o.y - S(8), S(306), S(50)};
        case HudElement::Timer: return {o.x - S(274), o.y - S(4), S(278), S(182)};
        case HudElement::Progress: return {o.x - p.width * 0.5f - S(36), o.y - S(50), p.width + S(36) + S(104), S(108)};
        case HudElement::Boss: return {o.x - S(456), o.y - S(44), S(912), S(78)};
        case HudElement::Splits: return {o.x - S(460), o.y, S(460), S(300)};
        case HudElement::Enemies: {
            const int total = w.stats().totalEnemies;
            if (total <= 0) return {};  // a level without enemies: nothing to count
            // As wide as the longest numbers of this level (the kills get one digit more:
            // split slimes count too), so that it never grows while the run goes on.
            int digits = 1;
            for (int t = total; t >= 10; t /= 10) ++digits;
            auto eights = [](int n) {
                int v = 0;
                for (int i = 0; i < n; ++i) v = v * 10 + 8;
                return v;
            };
            const float tw = ui.text().measure(enemiesText(eights(digits + 1), eights(digits)), FontFace::Bold, S(20)).x;
            return {o.x, o.y, S(14) + S(28) + S(10) + tw + S(10) + S(24) + S(14), S(42)};
        }
        case HudElement::Ambush: {
            // As wide as the longest text of this level's ambushes (most enemies, most waves),
            // so that it never grows during a fight; nothing for a level without an ambush.
            size_t most = 0, waves = 0;
            for (const CombatZoneEntity* z : w.ambushes()) {
                most = std::max(most, z->enemyCount());
                waves = std::max(waves, z->waveCount());
            }
            if (most == 0) return {};
            auto eights = [](size_t n) {
                int digits = 1;
                for (; n >= 10; n /= 10) ++digits;
                int v = 0;
                for (int i = 0; i < digits; ++i) v = v * 10 + 8;
                return v;
            };
            const int many = std::max(2, eights(most)), n = static_cast<int>(waves);
            const float tw = ui.text().measure(ambushText(many, n > 1 ? eights(waves) : 1, n > 1 ? eights(waves) : 1), FontFace::Bold, S(20)).x;
            return {o.x, o.y, S(14) + S(28) + S(10) + tw + S(18), S(42)};
        }
        default: return {};
    }
}

Vec2 Hud::anchorForArea(UIContext& ui, const GameWorld& w, HudElement e, const Place& p, Vec2 topLeft) const {
    Rect a = area(ui, w, e, p);
    return p.o + (topLeft - a.pos());
}

// ------------------------------------------------------------------ elements

void Hud::drawVitals(UIContext& ui, GameWorld& w, Vec2 o, float k) { drawVitalsOf(ui, w.player(), displayedHealth_, displayedEnergy_, o, k); }

Vec2 Hud::vitalsSize(UIContext& ui, const Player& p, float k) {
    auto S = [&](float v) { return ui.s(v) * k; };
    const int hearts = p.maxHealth();
    const float hs = S(heartSize(hearts));
    const Vec2 block = heartsBlock(hearts, hs, S(4));
    const float barW = S(4) + S(32) + S(260.0f * std::clamp(p.config().maxEnergy / 100.0f, 1.0f, 1.8f)) + S(2);
    return {std::max(block.x, barW), block.y + S(12) + S(16) + S(2) + mountRows(p, S(12), S(8))};
}

Vec2 Hud::powersSize(UIContext& ui, const Player& p, float k, bool keys) {
    auto S = [&](float v) { return ui.s(v) * k; };
    const int n = powerBoxes(p);
    if (n <= 0) return {};
    const float textW = slotCounter(p) ? S(10) + ui.text().measure("8 / 8", FontFace::Bold, S(18)).x : 0.0f;
    return {static_cast<float>(n) * S(72) - S(18) + textW + S(4), S(54) + S(4) + (keys ? S(36) : S(4))};
}

void Hud::drawVitalsOf(UIContext& ui, const Player& p, float shownHealth, float shownEnergy, Vec2 o, float k) {
    HudArt art(ui.r(), ui.app().resources());
    auto S = [&](float v) { return ui.s(v) * k; };
    float x = o.x, y = o.y;
    // Smaller hearts when the player has many of them (10 by default + heart containers).
    int hearts = p.maxHealth();
    float hs = S(heartSize(hearts));
    const int perRow = heartsPerRow(hearts);
    for (int i = 0; i < hearts; ++i) {
        bool full = i < p.health;
        Rect r{x + static_cast<float>(i % perRow) * (hs + S(4)), y + static_cast<float>(i / perRow) * (hs + S(4)), hs, hs};
        if (full && p.health == 1) {
            float pulse = 1.0f + 0.12f * std::sin(time_ * 10.0f);
            r = Rect::fromCenter(r.center(), r.size() * pulse);
        }
        if (!full && i < static_cast<int>(std::ceil(shownHealth))) {
            // Losing a heart: brief white flash.
            ui.icon(kHudIcons, HeartFull, 16, r, Color{255, 255, 255, 160});
        } else {
            ui.icon(kHudIcons, full ? HeartFull : HeartEmpty, 16, r);
        }
    }
    // Energy bar
    // The bar grows with the energy reserve (150 since 2.5).
    float bw = S(260.0f * std::clamp(p.config().maxEnergy / 100.0f, 1.0f, 1.8f)), bh = S(16);
    Rect frame{x + S(4), y + heartsBlock(hearts, hs, S(4)).y + S(12), bw, bh};
    ui.icon(kHudIcons, Energy, 16, {frame.x - S(2), frame.center().y - S(14), S(28), S(28)});
    frame.x += S(32);
    art.panel(frame.expanded(S(2)), S(6), {6, 10, 22, 200});
    float fillK = std::clamp(shownEnergy / p.config().maxEnergy, 0.0f, 1.0f);
    float kReal = std::clamp(p.energy / p.config().maxEnergy, 0.0f, 1.0f);
    Rect fill{frame.x, frame.y, frame.w * fillK, frame.h};
    art.gauge(fill, S(5), {143, 255, 240, 255}, {31, 184, 176, 255});
    if (kReal < 0.25f) art.flat(fill, S(5), Color{255, 77, 109, static_cast<uint8_t>(100 + 80 * std::sin(time_ * 8))});
    art.rim(frame.expanded(S(2)), S(6), {57, 240, 216, 120}, S(1.5f));
    // Power cost markers
    for (const auto& pw : p.powers()) {
        float c = pw->def().energyCost / p.config().maxEnergy;
        if (c > 0.02f && c < 1.0f) art.flat({frame.x + frame.w * c, frame.y, S(1.5f), frame.h}, 0.0f, {255, 255, 255, 60});
    }
    // 2.155: riding: the creature's health, then its endurance, each a bar after its name (measured: never under it).
    if (const Mount* m = p.mount()) {
        const EnemyMount& mm = *m->def->mount;
        const float lh = S(12), fs = S(14);  // fs: pixels (measure); the label takes its logical size, 14 × k
        const float labelW = std::max(ui.text().measure("Monture", FontFace::Bold, fs).x, ui.text().measure("Endurance", FontFace::Bold, fs).x);
        const float bx = frame.x + labelW + S(10);
        const float barW = std::max(S(40), frame.right() - bx);
        float yy = frame.bottom() + S(2) + S(8);
        auto bar = [&](const char* name, float ratio, Color a, Color b, bool low) {
            ui.label(name, {frame.x, yy + lh * 0.5f}, 14.0f * k, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
            const Rect fr{bx, yy, barW, lh};
            art.panel(fr.expanded(S(2)), S(5), {6, 10, 22, 200});
            const Rect fl{fr.x, fr.y, fr.w * std::clamp(ratio, 0.0f, 1.0f), fr.h};
            art.gauge(fl, S(4), a, b);
            if (low) art.flat(fl, S(4), Color{255, 77, 109, static_cast<uint8_t>(90 + 70 * std::sin(time_ * 8))});
            art.rim(fr.expanded(S(2)), S(5), {255, 255, 255, 70}, S(1.2f));
            yy += lh + S(8);
        };
        bar("Monture", m->hp / std::max(1.0f, mm.hp), {255, 150, 170, 255}, {214, 60, 96, 255}, m->hp <= mm.hp * 0.25f);
        bar("Endurance", m->stamina / std::max(1.0f, mm.stamina), {255, 226, 120, 255}, {222, 150, 40, 255}, m->stamina < mm.stamina * 0.2f);
    } else if (p.forme() == outremonde::Forme::Helico) {
        // L'Outremonde: the Hélico's rotor, what flight it has left, after its name (measured: never under it).
        const float lh = S(12), fs = S(14);
        const float bx = frame.x + ui.text().measure("Rotor", FontFace::Bold, fs).x + S(10);
        const float left = 1.0f - p.formes().rotor / std::max(0.01f, p.formes().rotorMax);
        const Rect fr{bx, frame.bottom() + S(10), std::max(S(40), frame.right() - bx), lh};
        ui.label("Rotor", {frame.x, fr.center().y}, 14.0f * k, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
        art.panel(fr.expanded(S(2)), S(5), {6, 10, 22, 200});
        const Rect fl{fr.x, fr.y, fr.w * std::clamp(left, 0.0f, 1.0f), fr.h};
        art.gauge(fl, S(4), {200, 236, 255, 255}, {96, 150, 214, 255});
        if (left < 0.2f) art.flat(fl, S(4), Color{255, 77, 109, static_cast<uint8_t>(90 + 70 * std::sin(time_ * 8))});
        art.rim(fr.expanded(S(2)), S(5), {255, 255, 255, 70}, S(1.2f));
    }
    if (suitRow(p)) {
        // Simulation 50: the lava suit's reserve, on the row after the others (measured: its bar after its name).
        const float lh = S(12), fs = S(14);
        const int before = p.mounted() ? 2 : (p.forme() == outremonde::Forme::Helico ? 1 : 0);
        const float bx = frame.x + ui.text().measure("Combinaison", FontFace::Bold, fs).x + S(10);
        const float left = std::clamp(p.lavaReserve() / kLavaReserve, 0.0f, 1.0f);
        const Rect fr{bx, frame.bottom() + S(10) + static_cast<float>(before) * (lh + S(8)), std::max(S(40), frame.right() - bx), lh};
        ui.label("Combinaison", {frame.x, fr.center().y}, 14.0f * k, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
        art.panel(fr.expanded(S(2)), S(5), {6, 10, 22, 200});
        const Rect fl{fr.x, fr.y, fr.w * left, fr.h};
        art.gauge(fl, S(4), {255, 200, 110, 255}, {230, 90, 30, 255});
        if (left < 0.25f && p.inLava) art.flat(fl, S(4), Color{255, 77, 109, static_cast<uint8_t>(90 + 70 * std::sin(time_ * 10))});
        art.rim(fr.expanded(S(2)), S(5), {255, 255, 255, 70}, S(1.2f));
    }
    if (afflictionRow(p)) {
        // Simulation 57: what is on her, each its animated icon (ui/afflictions.png) and its seconds left, on the last row
        // (vitalsSize counts it); measured, and all of it smaller when the row would be wider than the vitals.
        struct Item {
            int cell;
            float left;
            Color color;
        };
        std::vector<Item> items;
        if (p.poisoned()) items.push_back({0, p.poisonLeft(), {150, 250, 130, 255}});
        if (p.burning()) items.push_back({4, p.burnLeft(), {255, 190, 80, 255}});
        if (p.slowed()) items.push_back({8, p.slowLeft(), {170, 220, 255, 255}});
        if (p.stunned()) items.push_back({12, p.stunLeft(), {255, 235, 120, 255}});
        const int before = (p.mounted() ? 2 : (p.forme() == outremonde::Forme::Helico ? 1 : 0)) + (suitRow(p) ? 1 : 0);
        const float rowY = frame.bottom() + S(10) + static_cast<float>(before) * (S(12) + S(8));
        const float room = std::max(heartsBlock(hearts, hs, S(4)).x, frame.right() - x);
        std::vector<std::string> texts;
        float total = 0.0f;
        for (const Item& it : items) {
            texts.push_back(std::to_string(static_cast<int>(std::ceil(it.left))) + " s");
            total += S(24) + S(4) + ui.text().measure(texts.back(), FontFace::Bold, S(16)).x + S(12);
        }
        const float kk = total > room && total > 0.0f ? room / total : 1.0f;
        const int frameNo = static_cast<int>(time_ * 6.0f) % 4;
        float xx = x;
        for (size_t i = 0; i < items.size(); ++i) {
            const float is = S(24) * kk;
            ui.icon("ui/afflictions.png", items[i].cell + frameNo, 16, {xx, rowY + (S(24) - is) * 0.5f, is, is});
            xx += is + S(4) * kk;
            ui.label(texts[i], {xx, rowY + S(12)}, 16.0f * k * kk, items[i].color, Align::Left, FontFace::Bold, VAlign::Middle);
            xx += ui.text().measure(texts[i], FontFace::Bold, S(16) * kk).x + S(12) * kk;
        }
    }
}

void Hud::drawPowers(UIContext& ui, GameWorld& w, Vec2 o, float k) {
    HudArt art(ui.r(), ui.app().resources());
    drawPowersOf(ui, w.player(), o, k, true);
    // 2.174: the level's relics under the powers, a slot each (as star coins): taken in this run, found before
    // (see-through), not yet (dark). Under the keys' row (Hud::area keeps their room).
    const RunStats& s = w.stats();
    auto S = [&](float v) { return ui.s(v) * k; };
    const bool relics = s.totalRelics > 0 && s.totalRelics <= 3;
    const float y = o.y + (powerBoxes(w) > 0 ? S(100) : 0.0f);
    // L'Outremonde: the bar of objects, under the powers (Hud::area keeps its room).
    if (w.outremonde) outremonde::barreDessiner(ui, w, {o.x, y + (relics ? S(46) : 0.0f)}, k, ui.time());
    if (!relics) return;
    float x = o.x;
    for (const std::string& id : w.relicOrder()) {
        const bool taken = s.relicIds.count(id) > 0;
        const Color tint = taken ? Color::white() : w.relicKnown(id) ? Color{170, 200, 255, 140} : Color{60, 66, 90, 200};
        art.panel({x - S(3), y - S(3), S(40), S(40)}, S(9), {8, 12, 26, taken ? uint8_t(210) : uint8_t(140)});
        if (taken) ui.r().drawGlow({x + S(17), y + S(17)}, S(30), Color{255, 217, 138, 70});
        ui.icon(kHudIcons, Relic, 16, {x, y, S(34), S(34)}, tint);
        x += S(46);
    }
}

namespace {

constexpr const char* kMountIcons = "ui/icons_mount.png";  // tools/assetgen/environment/ui_icons_mount.py
int mountAttackIcon(const std::string& kind) { return kind == "charge" ? 1 : kind == "stomp" ? 2 : kind == "breath" ? 3 : 0; }

/// 2.157: riding, in the place of the powers: its attacks (their icon by kind, cooldown, endurance cost, key), then its
/// way of moving lit while it pays for it. Same boxes and pitch as the powers (Hud::powersSize measures both).
void drawMountBar(UIContext& ui, const Player& p, Vec2 o, float k, bool keys) {
    HudArt art(ui.r(), ui.app().resources());
    auto S = [&](float v) { return ui.s(v) * k; };
    const Mount& mt = *p.mount();
    const EnemyMount& mm = *mt.def->mount;
    const float size = S(54), pitch = size + S(18), room = pitch - S(6);
    Renderer& r = ui.r();
    float x = o.x;
    const float y = o.y;
    auto keysUnder = [&](const std::vector<Action>& ks, const Rect& box) {
        if (!keys) return;
        float gh = S(28);
        float kw = Glyphs::drawKeys(ui, ks, {0.0f, 0.0f}, gh, false);
        if (kw > room) {
            gh *= room / kw;
            kw = Glyphs::drawKeys(ui, ks, {0.0f, 0.0f}, gh, false);
        }
        Glyphs::drawKeys(ui, ks, {box.center().x - kw * 0.5f, box.bottom() + S(22)}, gh);
    };
    const size_t n = std::min(mm.attacks.size(), EnemyMount::kMaxAttacks);
    for (size_t i = 0; i < n; ++i) {
        const MountAttack& a = mm.attacks[i];
        const Rect box{x, y, size, size};
        const float cd = a.cooldown > 0.0f ? std::clamp(mt.cooldown[i] / a.cooldown, 0.0f, 1.0f) : 0.0f;
        const bool enough = mt.stamina + 1e-4f >= a.stamina;
        art.panel(box.expanded(S(4)), S(10), {8, 12, 26, 210});
        ui.icon(kMountIcons, mountAttackIcon(a.kind), 32, box, enough && cd <= 0.0f ? Color::white() : Color{110, 120, 140, 255});
        if (cd > 0.0f) art.flat({box.x, box.y + box.h * (1.0f - cd), box.w, box.h * cd}, 0.0f, {0, 0, 0, 140});
        if (!enough)
            art.rim(box.expanded(S(4)), S(10), {255, 77, 109, 160}, S(2));
        else if (cd <= 0.0f)
            art.rim(box.expanded(S(4)), S(10), {255, 210, 90, 110}, S(1.5f));
        // Its endurance cost in the lower right corner, on its own dark pill (fitted to half the box).
        if (a.stamina > 0.0f) {
            const std::string c = std::to_string(static_cast<int>(std::lround(a.stamina)));
            const float fs = ui.fitFont(c, FontFace::Bold, 14.0f * k, box.w * 0.5f - S(6));
            const Vec2 m = ui.text().measure(c, FontFace::Bold, ui.s(fs));
            const Rect pill{box.right() - m.x - S(8), box.bottom() - m.y - S(2), m.x + S(8), m.y + S(2)};
            art.panel(pill, S(5), {6, 10, 22, 220});
            ui.text().draw(c, pill.center(), style(ui, fs, {255, 226, 120, 255}, FontFace::Bold, Align::Center, VAlign::Middle));
        }
        keysUnder({kMountAttackKeys[i]}, box);
        x += pitch;
    }
    if (mm.kind == MountKind::Runner) return;
    const Rect box{x, y, size, size};
    const bool tired = mt.stamina <= 0.0f;
    const int icon = mm.kind == MountKind::Flyer ? 4 : (mm.kind == MountKind::Climber ? 5 : 6);
    art.panel(box.expanded(S(4)), S(10), {8, 12, 26, 210});
    ui.icon(kMountIcons, icon, 32, box, tired ? Color{110, 120, 140, 255} : Color::white());
    if (mt.exerting) {
        art.rim(box.expanded(S(4)), S(10), {120, 200, 255, 230}, S(3));
        r.drawGlow(box.center(), size, Color{120, 200, 255, 60});
    } else {
        art.rim(box.expanded(S(4)), S(10), tired ? Color{255, 77, 109, 160} : Color{57, 240, 216, 90}, S(1.5f));
    }
    // Its keys: Jump for a flyer (its wing beats) and a swimmer (its tail stroke), Up / Down for a climber on a wall.
    keysUnder(mm.kind == MountKind::Climber ? std::vector<Action>{Action::MoveUp, Action::MoveDown} : std::vector<Action>{Action::Jump}, box);
}

}  // namespace

void Hud::drawPowersOf(UIContext& ui, const Player& p, Vec2 o, float k, bool keys) {
    HudArt art(ui.r(), ui.app().resources());
    auto S = [&](float v) { return ui.s(v) * k; };
    if (p.mounted()) {
        drawMountBar(ui, p, o, k, keys);  // 2.157: her powers rest while she rides
        return;
    }
    if (p.powers().empty() && p.powerSlots() <= 0) return;
    float size = S(54);
    const float pitch = size + S(18);
    float x = o.x, y = o.y;
    Renderer& r = ui.r();
    for (size_t i = 0; i < p.powers().size(); ++i) {
        const auto& pw = p.powers()[i];
        Rect box{x, y, size, size};
        bool ready = pw->ready(p);
        bool enough = p.energy + 0.01f >= pw->activationCost(p);
        // Powers that do not use the key of their slot (passive, or on a move of the
        // character) wear the dashed gold frame: the slot key does nothing for them.
        const PowerTrigger trigger = pw->trigger();
        const bool free = trigger != PowerTrigger::SlotKey;
        art.panel(box.expanded(S(4)), S(10), {8, 12, 26, 210});
        ui.icon("ui/icons_powers.png", pw->def().icon, 32, box, ready ? Color::white() : Color{110, 120, 140, 255});
        float cd = pw->cooldownRatio();
        if (cd > 0.0f) art.flat({box.x, box.y + box.h * (1.0f - cd), box.w, box.h * cd}, 0.0f, {0, 0, 0, 140});
        Rect state = free ? box.expanded(S(1)) : box.expanded(S(4));  // inside the dashed frame
        if (!enough) art.rim(state, S(10), {255, 77, 109, 160}, S(2));
        else if (pw->active()) {
            art.rim(state, S(10), pw->def().color, S(free ? 2.0f : 3.0f));
            r.drawGlow(box.center(), size, pw->def().color.withAlpha(60));
        } else if (ready && !free) {
            art.rim(state, S(10), {57, 240, 216, 90}, S(1.5f));
        }
        if (free) Glyphs::drawFreePowerFrame(ui, box.expanded(S(4)), S(10), S(2));
        if (p.powerStolen(pw->id())) {
            // 2.109, « Voleur de pouvoir »: taken, greyed out, the seconds before it comes back over it (digits only).
            art.panel(box, S(8), {10, 8, 18, 200});
            art.rim(box.expanded(S(4)), S(10), {190, 90, 255, 220}, S(2.5f));
            const std::string secs = std::to_string(static_cast<int>(std::ceil(p.stolenLeft())));
            const float fs = ui.fitFont(secs, FontFace::Bold, 26.0f * k, box.w - S(8));
            ui.text().draw(secs, box.center(), style(ui, fs, {230, 200, 255, 255}, FontFace::Bold, Align::Center, VAlign::Middle));
        }
        // Below: the key of its slot, the move that uses it, or « passif » — never wider
        // than its column (a long key name is drawn smaller). A teammate's row: none (its keys are its own).
        if (!keys) {
            x += pitch;
            continue;
        }
        const float gy = box.bottom() + S(22), room = pitch - S(6);
        float gh = S(28);
        if (trigger == PowerTrigger::Passive) {
            float fs = k * 15.0f;
            while (fs > k * 9.0f && ui.text().measure("PASSIF", FontFace::Bold, ui.s(fs)).x > room) fs -= 0.5f;
            ui.text().draw("PASSIF", {box.center().x, gy}, style(ui, fs, Glyphs::freePowerColor(), FontFace::Bold, Align::Center, VAlign::Middle));
        } else {
            std::vector<Action> keys = trigger == PowerTrigger::SlotKey ? std::vector<Action>{powerSlotAction(static_cast<int>(i))} : pw->standardKeys();
            float kw = Glyphs::drawKeys(ui, keys, {0.0f, 0.0f}, gh, false);
            if (kw > room) {
                gh *= room / kw;
                kw = Glyphs::drawKeys(ui, keys, {0.0f, 0.0f}, gh, false);
            }
            Glyphs::drawKeys(ui, keys, {box.center().x - kw * 0.5f, gy}, gh);
        }
        x += pitch;
    }
    // Power slots of the level: the free ones are shown empty, with the count.
    int slots = p.powerSlots();
    if (slots <= 0) return;
    int carried = static_cast<int>(p.powers().size());
    for (int i = carried; i < slots; ++i) {
        Rect box{x, y, size, size};
        art.panel(box.expanded(S(4)), S(10), {8, 12, 26, 190});  // dark enough that the platforms behind don't show through
        art.rim(box.expanded(S(4)), S(10), {140, 160, 185, 70}, S(1.5f));
        art.sprite("croix", box.center(), S(16) * 64.0f / 44.0f, {140, 160, 185, 70});  // its arms 44 px of 64
        x += size + S(18);
    }
    TextStyle cs = style(ui, k * 18, carried >= slots ? ui.theme().warm : ui.theme().textDim, FontFace::Bold, Align::Left);
    const std::string count = std::to_string(carried) + " / " + std::to_string(slots);
    const Vec2 at{x, y + size * 0.5f - S(11)}, cz = ui.text().measure(count, cs.face, cs.size);
    art.panel(Rect{at.x - S(6), at.y - S(3), cz.x + S(12), cz.y + S(6)}, S(8), {8, 12, 26, 190});  // readable over a bright decor
    ui.text().draw(count, at, cs);
}

void Hud::drawTimer(UIContext& ui, GameWorld& w, const LevelRecord* record, Vec2 o, float k) {
    auto S = [&](float v) { return ui.s(v) * k; };
    const LevelTimer& t = w.timer();
    const LevelData& lvl = w.level();
    float x = o.x, y = o.y;
    if (exploration_.total > 0) {
        // 2.191, L'Outremonde: no time to beat, the rooms visited (same place and widths as the timer).
        TextStyle big = style(ui, k * 46, ui.theme().text, FontFace::Title, Align::Right);
        big.glow = S(10);
        big.glowColor = big.color.withAlpha(40);
        const std::string rooms = std::format("{} / {}", exploration_.visited, exploration_.total);
        ui.text().draw(rooms, {x, y}, big);
        // Left of the counter as measured (its own width and a gap), never nearer than the timer's clock: no overlap whatever the count.
        const float tick = std::max(S(270), ui.text().measure(rooms, big.face, big.size).x + S(59));
        ui.icon(kHudIcons, Check, 16, {x - tick, y + S(10), S(32), S(32)}, Color{255, 255, 255, 200});
        TextStyle small = style(ui, k * 20, ui.theme().textDim, FontFace::Body, Align::Right);
        ui.text().draw("salles visitées", {x, y + S(62)}, small);
        if (!exploration_.region.empty()) {
            small.color = exploration_.color;
            ui.text().draw(ui.elide(exploration_.region, FontFace::Body, k * 20, S(300)), {x, y + S(88)}, small);
        }
        return;
    }
    bool limited = t.hasLimit();
    float shown = limited ? t.remaining() : std::max(0.0f, t.elapsed() - timeOrigin_);  // 2.117: from a launched start's checkpoint
    Color c = ui.theme().text;
    if (limited && t.remaining() < 30.0f) {
        float pulse = 0.5f + 0.5f * std::sin(time_ * (t.remaining() < 10.0f ? 14.0f : 6.0f));
        c = Color::lerp(ui.theme().warm, ui.theme().danger, pulse);
    }
    TextStyle st = style(ui, k * 46, c, FontFace::Title, Align::Right);
    st.glow = S(10);
    st.glowColor = c.withAlpha(40);
    ui.text().draw(LevelTimer::format(shown), {x, y}, st);
    ui.icon(kHudIcons, Clock, 16, {x - S(270), y + S(10), S(32), S(32)}, Color{255, 255, 255, 200});
    float line = y + S(62);
    TextStyle small = style(ui, k * 20, ui.theme().textDim, FontFace::Body, Align::Right);
    if (limited) {
        ui.text().draw("Temps écoulé " + LevelTimer::format(std::max(0.0f, t.elapsed() - timeOrigin_), false), {x, line}, small);
        line += S(26);
    }
    if (record && record->bestTime > 0.0f) {
        ui.text().draw("Record " + LevelTimer::format(record->bestTime), {x, line}, small);
        line += S(26);
    }
    // A challenge: its next tier still reachable (the level's medals do not apply).
    if (tierFinish_) {
        // « Finir le niveau » (2.41): Or at the finish (without damage when it says so).
        TextStyle ms = small;
        bool gold = !tierGoldNoDamage_ || w.stats().damageTaken == 0;
        ms.color = gold ? Color{255, 204, 84, 255} : Color{198, 210, 228, 255};
        ui.text().draw(gold ? (tierGoldNoDamage_ ? "Or : finir sans dégât" : "Or : finir le niveau") : "Argent : finir le niveau", {x, line}, ms);
        line += S(26);
    } else if (tierSilver_ > 0.0f || tierGold_ > 0.0f) {
        TextStyle ms = small;
        float e = t.elapsed();
        if (tierGold_ > 0.0f && e <= tierGold_ && (!tierGoldNoDamage_ || w.stats().damageTaken == 0)) {
            ms.color = {255, 204, 84, 255};
            ui.text().draw("Or < " + LevelTimer::format(tierGold_, false), {x, line}, ms);
            line += S(26);
        } else if (tierSilver_ > 0.0f && e <= tierSilver_) {
            ms.color = {198, 210, 228, 255};
            ui.text().draw("Argent < " + LevelTimer::format(tierSilver_, false), {x, line}, ms);
            line += S(26);
        }
    }
    // Next medal objective still reachable
    for (int i = 3; i >= 1 && tierSilver_ <= 0.0f && tierGold_ <= 0.0f && !tierFinish_; --i) {
        const MedalRule& m = lvl.medals[i];
        if (m.maxTime > 0 && t.elapsed() <= m.maxTime) {
            static const char* names[] = {"Bronze", "Argent", "Or", "Platine"};
            static const Color cols[] = {{205, 127, 50, 255}, {200, 210, 225, 255}, {255, 210, 90, 255}, {170, 240, 255, 255}};
            TextStyle ms = small;
            ms.color = cols[i];
            ui.text().draw(std::string(names[i]) + " < " + LevelTimer::format(m.maxTime, false), {x, line}, ms);
            line += S(26);
            break;
        }
    }
    if (w.splitFlashTimer() > 0.0f) {
        float d = w.lastSplitDelta();
        TextStyle ds = style(ui, k * 28, d <= 0 ? ui.theme().success : ui.theme().danger, FontFace::Bold, Align::Right);
        ds.color.a = static_cast<uint8_t>(255 * std::min(1.0f, w.splitFlashTimer()));
        ui.text().draw(LevelTimer::formatDelta(d), {x, line + S(4)}, ds);
    }
}

void Hud::drawCollectibles(UIContext& ui, GameWorld& w, Vec2 o, float k) {
    HudArt art(ui.r(), ui.app().resources());
    auto S = [&](float v) { return ui.s(v) * k; };
    if (w.outremonde) {
        outremonde::hudDessiner(ui, w, o, k, time_, vifEvite_);  // 2.192: lives, shards toward a life, purse, quick object
        return;
    }
    const RunStats& s = w.stats();
    // Nothing to collect in this level (the Outremonde's shards taken on earlier visits are no longer in it, still counted).
    if (s.totalShards == 0 && s.totalRelics == 0 && exploration_.shardsBefore == 0) return;
    float cx = o.x;
    float y = o.y;
    float is = S(34) * (1.0f + 0.25f * shardPulse_);
    std::string shards = std::to_string(s.shards + exploration_.shardsBefore) + " / " + std::to_string(s.totalShards + exploration_.shardsBefore);
    std::string relics = std::to_string(s.relics) + " / " + std::to_string(s.totalRelics);
    TextStyle st = style(ui, k * 26, ui.theme().text, FontFace::Bold, Align::Left, VAlign::Middle);
    float total = S(250);
    float x = cx - total * 0.5f;
    art.panel({x - S(14), y - S(6), total + S(28), S(46)}, S(23), {6, 10, 22, 150});
    ui.icon(kHudIcons, Shard, 16, Rect::fromCenter({x + S(17), y + S(17)}, {is, is}));
    ui.text().draw(shards, {x + S(40), y + S(17)}, st);
    if (s.totalRelics > 0 && s.totalRelics <= 3) {
        // 2.172: a slot per relic, left to right (as star coins): taken in this run, found before (see-through), or not yet.
        int i = 0;
        for (const std::string& id : w.relicOrder()) {
            const Color tint = s.relicIds.count(id) ? Color::white() : w.relicKnown(id) ? Color{170, 200, 255, 140} : Color{60, 66, 90, 200};
            ui.icon(kHudIcons, Relic, 16, {x + S(140) + S(37) * static_cast<float>(i++), y, S(34), S(34)}, tint);
        }
    } else if (s.totalRelics > 0) {
        ui.icon(kHudIcons, Relic, 16, {x + S(140), y, S(34), S(34)});
        st.color = s.relics > 0 ? Color{255, 217, 138, 255} : ui.theme().textDim;
        ui.text().draw(relics, {x + S(180), y + S(17)}, st);
    }
}

void Hud::drawEnemies(UIContext& ui, GameWorld& w, const Place& p) {
    HudArt art(ui.r(), ui.app().resources());
    const Rect a = area(ui, w, HudElement::Enemies, p);
    if (a.w <= 0.0f) return;  // no enemy in this level
    auto S = [&](float v) { return ui.s(v) * p.k; };
    const RunStats& s = w.stats();
    // Every enemy of the level beaten (the rule of « Aucun survivant »: kills >= enemies).
    const bool all = enemiesCleared(s.kills, s.totalEnemies);
    const Color green{120, 230, 140, 255};
    art.panel(a, a.h * 0.5f, {6, 10, 22, 160});
    art.rim(a, a.h * 0.5f, all ? green.withAlpha(200) : Color{255, 255, 255, 40}, S(1.5f));
    const float cy = a.center().y;
    ui.icon(kHudIcons, EnemyIcon, 16, {a.x + S(14), cy - S(14), S(28), S(28)}, all ? green : Color::white());
    TextStyle st = style(ui, p.k * 20, all ? green : ui.theme().text, FontFace::Bold, Align::Left, VAlign::Middle);
    ui.text().draw(enemiesText(s.kills, s.totalEnemies), {a.x + S(14) + S(28) + S(10), cy}, st);
    if (all) ui.icon(kHudIcons, Check, 16, {a.right() - S(14) - S(24), cy - S(12), S(24), S(24)}, green);
}

std::string Hud::ambushText(int left, int wave, int waves) {
    const std::string n = std::to_string(left);
    if (waves > 1) {
        const std::string k = std::to_string(wave), t = std::to_string(waves);
        if (left == 1) return "Embuscade : " + n + " ennemi restant · vague " + k + " / " + t;
        return "Embuscade : " + n + " ennemis restants · vague " + k + " / " + t;
    }
    if (left == 1) return "Embuscade : " + n + " ennemi restant";
    return "Embuscade : " + n + " ennemis restants";
}

void Hud::drawAmbush(UIContext& ui, GameWorld& w, const Place& p) {
    HudArt art(ui.r(), ui.app().resources());
    CombatZoneEntity* z = w.activeAmbush();
    if (!z && editorPreview_ && !w.ambushes().empty()) z = w.ambushes().front();
    const Rect a = area(ui, w, HudElement::Ambush, p);
    if (!z || a.w <= 0.0f) return;
    auto S = [&](float v) { return ui.s(v) * p.k; };
    const Color violet = EnemyArrows::kAmbushColor;  // the colour of the ambush's arrows
    art.panel(a, a.h * 0.5f, {6, 10, 22, 170});
    art.rim(a, a.h * 0.5f, violet.withAlpha(z->suspended() ? 110 : 200), S(1.5f));
    const float cy = a.center().y;
    ui.icon(kHudIcons, Skull, 16, {a.x + S(14), cy - S(14), S(28), S(28)}, violet);
    const std::string text = ambushText(z->enemiesLeft(w), static_cast<int>(z->currentWave()) + 1, static_cast<int>(z->waveCount()));
    // Measured into the room left (the area is that of the longest text: a safety only).
    const float x = a.x + S(14) + S(28) + S(10), room = a.right() - S(12) - x;
    float size = 20.0f * p.k;
    const float tw = ui.text().measure(text, FontFace::Bold, ui.s(size)).x;
    if (tw > room && tw > 0.0f) size *= room / tw;
    ui.text().draw(text, {x, cy}, style(ui, size, ui.theme().text, FontFace::Bold, Align::Left, VAlign::Middle));
}

void Hud::drawStatus(UIContext& ui, GameWorld& w, const GameplaySettings& settings) {
    HudArt art(ui.r(), ui.app().resources());
    struct Chip {
        std::string text;
        Color color;
        float gauge = -1.0f;  // 2.58: >= 0, a gauge after the text (the Titan's heat)
    };
    std::vector<Chip> chips;
    const Player& pl = w.player();
    if (pl.alive() && pl.cursed())
        chips.push_back({"Maudite : sauts alourdis " + std::to_string(static_cast<int>(std::ceil(pl.curseTime()))) + " s", Color{200, 140, 255, 255}});
    if (pl.alive() && pl.stunned())  // 2.236
        chips.push_back({"Paralysée " + std::to_string(static_cast<int>(std::ceil(pl.stunLeft()))) + " s", Color{255, 224, 102, 255}});
    if (const Enemy* b = w.activeBoss(); b && b->alive() && b->warded())
        chips.push_back({"Intouchable : brisez le phylactère", Color{170, 240, 255, 255}});
    if (const Enemy* b = w.activeBoss(); b && b->alive()) {
        // 2.218: its carapace (« armor »), bared while a lever on a timer is open
        if (const auto* s = dynamic_cast<const EnemySpawnEntity*>(w.entity(b->objectId())); s && s->armored()) {
            if (b->raidGuarded())
                chips.push_back({"Carapace : actionne un levier", Color{255, 205, 120, 255}});
            else
                chips.push_back({"À nu : frappe-le · " + std::to_string(static_cast<int>(std::ceil(s->bareLeft(w)))) + " s",
                                 Color{255, 120, 160, 255}});
        }
    }
    if (const Enemy* b = w.activeBoss(); b && b->alive() && b->isTitan() && !b->lastStand()) {
        // 2.58, the Titan Mécanique: stalled (its valves, the time before it restarts), venting (its
        // core bare), or the heat of its phase.
        const int ph = b->phaseIndex();
        const bool gauge = ph >= 0 && ph < static_cast<int>(b->def().phases.size()) && b->def().phases[static_cast<size_t>(ph)].heat > 0.0f;
        if (b->stalled()) {
            const int left = b->valvesLeft();
            const int secs = static_cast<int>(std::ceil(b->stallLeft()));
            chips.push_back({"Calé : " + std::to_string(left) + (left > 1 ? " vannes à tourner · " : " vanne à tourner · ") + std::to_string(secs) + " s",
                             Color{255, 170, 90, 255}});
        } else if (b->venting()) {
            chips.push_back({"Surchauffe : son cœur est à nu · " + std::to_string(static_cast<int>(std::ceil(b->ventLeft()))) + " s",
                             Color{255, 120, 80, 255}});
        } else if (gauge) {
            chips.push_back({"Chaleur du Titan", Color{255, 194, 60, 255}, b->heat()});
        }
    }
    if (chips.empty()) return;
    const float W = ui.screenW(), H = ui.screenH();
    const float h = ui.s(40), pad = ui.s(14), dot = ui.s(10), maxW = std::min(ui.s(440), W - ui.s(80));
    // Each chip as wide as its text (smaller type for a long one), never wider than maxW.
    std::vector<float> sizes, widths;
    float total = 0.0f;
    const float barW = ui.s(120);
    for (const Chip& c : chips) {
        const float bar = c.gauge >= 0.0f ? barW + pad : 0.0f;
        const float room = maxW - pad * 3.0f - dot - bar;
        const float fs = ui.fitFont(c.text, FontFace::Bold, 20, room);
        sizes.push_back(fs);
        widths.push_back(std::min(maxW, pad * 3.0f + dot + bar + ui.text().measure(c.text, FontFace::Bold, ui.s(fs)).x));
        total += h + ui.s(8);
    }
    // Where they cover nothing of the HUD shown: under the left column first, then lower down.
    std::vector<Rect> taken;
    for (int i = 0; i < kHudElements; ++i) {
        auto e = static_cast<HudElement>(i);
        if (e == HudElement::Splits || !hudVisible(settings, e)) continue;
        if (e == HudElement::Boss && !(w.activeBoss() && w.activeBoss()->alive())) continue;
        if (e == HudElement::Ambush && !w.activeAmbush()) continue;
        Rect a = area(ui, w, e, place(ui, w, settings, e));
        if (a.w > 0.0f) taken.push_back(a.expanded(ui.s(6)));
    }
    for (const Rect& t : titleRects_) taken.push_back(t);  // 2.249: off the title shown (last frame's: drawn after the chips)
    float below = ui.s(34);
    for (HudElement e : {HudElement::Vitals, HudElement::Powers, HudElement::Enemies, HudElement::Ambush}) {
        if (!hudVisible(settings, e) || (e == HudElement::Ambush && !w.activeAmbush())) continue;
        Rect a = area(ui, w, e, place(ui, w, settings, e));
        if (a.w > 0.0f && a.x < W * 0.5f) below = std::max(below, a.bottom() + ui.s(12));
    }
    float widest = 0.0f;
    for (float wd : widths) widest = std::max(widest, wd);
    const Vec2 spots[] = {{ui.s(40), below}, {ui.s(40), H * 0.42f}, {ui.s(40), H * 0.56f}, {W - ui.s(40) - widest, H * 0.42f}};
    Vec2 at = spots[0];
    for (const Vec2& o : spots) {
        const Rect all{o.x, o.y, widest, total};
        if (all.bottom() > H || all.right() > W) continue;
        bool free = true;
        for (const Rect& t : taken) free = free && !all.intersects(t);
        if (free) {
            at = o;
            break;
        }
    }
    const float pulse = 0.5f + 0.5f * std::sin(time_ * 5.0f);
    for (size_t i = 0; i < chips.size(); ++i) {
        const Rect r{at.x, at.y, widths[i], h};
        art.panel(r, h * 0.5f, Color{14, 8, 26, 215});
        art.rim(r, h * 0.5f, chips[i].color.withAlpha(static_cast<uint8_t>(120 + 100 * pulse)), ui.s(1.5f));
        ui.r().drawGlow({r.x + pad + dot * 0.5f, r.center().y}, dot * 1.6f, chips[i].color.withAlpha(static_cast<uint8_t>(90 + 80 * pulse)));
        art.dot({r.x + pad + dot * 0.5f, r.center().y}, dot * 0.5f, chips[i].color);
        const float bar = chips[i].gauge >= 0.0f ? barW + pad : 0.0f;
        const float room = r.w - pad * 3.0f - dot - bar;
        TextStyle st = style(ui, sizes[i], chips[i].color, FontFace::Bold, Align::Left, VAlign::Middle);
        ui.text().draw(ui.elide(chips[i].text, FontFace::Bold, sizes[i], room), {r.x + pad * 2.0f + dot, r.center().y}, st);
        if (chips[i].gauge >= 0.0f) {
            // The gauge, at the right end of the chip: ten segments, amber to red; nearly full, it pulses.
            const float g = std::clamp(chips[i].gauge, 0.0f, 1.0f);
            const Rect gr{r.right() - pad - barW, r.center().y - ui.s(7), barW, ui.s(14)};
            art.panel(gr, ui.s(3), Color{40, 30, 26, 230});
            const int seg = 10;
            const float sw = (gr.w - ui.s(2) * (seg + 1)) / seg;
            for (int k = 0; k < seg; ++k) {
                const float u = static_cast<float>(k) / (seg - 1);
                const bool lit = g * seg >= static_cast<float>(k) + 0.5f;
                Color c{255, static_cast<uint8_t>(210 - 150 * u), static_cast<uint8_t>(70 - 40 * u), 255};
                if (!lit) c = Color{58, 44, 36, 255};
                else if (g > 0.75f) c = c.withAlpha(static_cast<uint8_t>(170 + 85 * pulse));
                art.flat({gr.x + ui.s(2) + (sw + ui.s(2)) * k, gr.y + ui.s(2), sw, gr.h - ui.s(4)}, 0.0f, c);
            }
        }
        at.y += h + ui.s(8);
    }
}

void Hud::drawProgress(UIContext& ui, GameWorld& w, Vec2 o, float k, float width) {
    HudArt art(ui.r(), ui.app().resources());
    auto S = [&](float v) { return ui.s(v) * k; };
    if (!track_.valid()) return;
    Renderer& r = ui.r();
    const Color gold{255, 217, 138, 255}, cyan{57, 240, 216, 255}, ember{255, 138, 92, 255}, violet{176, 76, 255, 255};
    const Color red{255, 77, 109, 255}, green{120, 230, 140, 255};
    constexpr float kPi = 3.14159265f;
    float t = time_;
    // Rail centred on the element's anchor (its place and width come from the HUD layout).
    float railH = S(14);
    Rect rail{o.x - width * 0.5f, o.y - railH * 0.5f, width, railH};
    auto xAt = [&](float f) { return rail.x + rail.w * std::clamp(f, 0.0f, 1.0f); };
    const bool racing = !racers_.empty();
    float fill = racing ? std::clamp(racers_.front().at, 0.0f, 1.0f) : shownProgress_;
    float reached = bestProgress_;
    if (racing) {
        reached = 0.0f;
        for (const auto& rc : racers_) reached = std::max(reached, rc.at);
    }
    float headX = xAt(fill);
    // 2.62, a team: each player's place, a dot of its colour on the rail (drawn at the end).
    const bool teamMarks = w.coop() && teamAt_.size() == static_cast<size_t>(w.teamSize());

    // No frame around the bar (the player's choice): only a halo that breathes along the rail,
    // so it stays readable over any background.
    float breathe = 0.75f + 0.25f * std::sin(t * 1.6f);
    for (float x = rail.x; x <= rail.right(); x += S(48)) {
        float k = (x - rail.x) / std::max(1.0f, rail.w);
        r.drawGlow({x, rail.center().y}, S(46), Color::lerp(cyan, violet, k).withAlpha(static_cast<uint8_t>(34 * breathe)));
    }
    r.drawGlow({rail.right() + S(30), rail.center().y}, S(70), violet.withAlpha(static_cast<uint8_t>(60 * breathe)));

    // Header: section on the left, percentage on the right (not with runners: they stand there).
    std::string section = w.level().name;
    for (const auto& m : track_.markers)
        if (m.kind == LevelProgressTrack::Marker::Kind::Checkpoint && m.at <= bestProgress_ + 0.002f && !m.label.empty()) section = m.label;
    int pct = static_cast<int>(std::floor(shownProgress_ * 100.0f + 0.001f));
    TextStyle ps = style(ui, k * 26, gold, FontFace::Title, Align::Right, VAlign::Bottom);
    ps.glow = S(16);
    ps.glowColor = gold.withAlpha(140);
    ps.shadow = true;
    std::string pctText = std::to_string(pct) + " %";
    float pctW = ui.text().measure(pctText, FontFace::Title, ps.size).x;
    float headerY = rail.y - S(14);
    if (!racing) ui.text().draw(pctText, {rail.right() + S(62), headerY + S(2)}, ps);
    float room = rail.w + S(62) - pctW - S(30);
    TextStyle ss = style(ui, k * ui.fitFont(section, FontFace::Bold, 16, room / k, 0.6f), Color{214, 226, 242, 255}, FontFace::Bold, Align::Left,
                         VAlign::Bottom);
    ss.shadow = true;
    if (!racing) ui.text().draw(section, {rail.x, headerY}, ss);

    // Aura of the filled part: a wide bloom brighter towards the head, and sparks rising off it.
    for (float x = rail.x; x <= headX; x += S(18)) {
        float k = (x - rail.x) / std::max(1.0f, headX - rail.x);
        float flick = 0.85f + 0.15f * std::sin(t * 6.0f + x * 0.05f);
        r.drawGlow({x, rail.center().y}, S(54), Color::lerp(cyan, gold, k).withAlpha(static_cast<uint8_t>((30 + 60 * k) * flick)));
    }
    for (int i = 0; i < 14; ++i) {
        float seed = static_cast<float>(i) * 0.6180339f;
        float life = std::fmod(t * (0.55f + 0.25f * std::fmod(seed * 7.0f, 1.0f)) + seed, 1.0f);
        float px = rail.x + (headX - rail.x) * std::fmod(seed * 3.7f + 0.13f, 1.0f);
        if (px > headX) continue;
        float py = rail.center().y - life * S(34);
        Color c = Color::lerp(cyan, gold, (px - rail.x) / std::max(1.0f, headX - rail.x));
        art.dot({px + std::sin(t * 3.0f + seed * 9.0f) * S(3), py}, S(1.8f) * (1.0f - life * 0.6f), c.withAlpha(static_cast<uint8_t>(230 * (1.0f - life))));
    }
    // Rail
    art.panel(rail.expanded(S(5)), S(11), {5, 8, 20, 225});
    art.rim(rail.expanded(S(5)), S(11), gold.withAlpha(150), S(2));
    for (int k = 1; k < 10; ++k) {
        float x = rail.x + rail.w * static_cast<float>(k) / 10.0f;
        if (x > headX) art.flat({x - S(0.75f), rail.y + S(3), S(1.5f), railH - S(6)}, 0.0f, violet.withAlpha(110));
    }
    art.gaugeH({headX, rail.y + S(2), std::max(0.0f, rail.right() - headX), railH - S(4)}, violet.withAlpha(30), violet.withAlpha(90));
    // Fill: cyan -> gold -> ember, rounded start, light running along it.
    if (headX > rail.x + railH * 0.5f) {
        float mid = rail.x + (headX - rail.x) * 0.6f;
        art.gaugeH({rail.x + railH * 0.5f, rail.y, std::max(0.0f, mid - rail.x - railH * 0.5f), railH}, cyan, gold);
        art.gaugeH({mid, rail.y, std::max(0.0f, headX - mid), railH}, gold, ember);
        art.dot({rail.x + railH * 0.5f, rail.center().y}, railH * 0.5f, cyan);
        art.flat({rail.x + railH * 0.5f, rail.y + S(2), std::max(0.0f, headX - rail.x - railH), S(2)}, 0.0f, Color{255, 255, 255, 70}, BlendMode::Additive);
        for (int i = 0; i < 2; ++i) {
            float run = std::fmod(t * 0.4f + 0.5f * static_cast<float>(i), 1.0f);
            float rx = rail.x + (headX - rail.x) * run;
            r.drawGlow({rx, rail.center().y}, S(24), Color{255, 255, 255, 110});
        }
    }

    using Kind = LevelProgressTrack::Marker::Kind;
    // Icons of ambushes and bosses never cover each other: nudged apart along the rail.
    std::vector<float> iconX(track_.markers.size(), 0.0f);
    {
        float minGap = S(34), last = -1e9f;
        for (size_t i = 0; i < track_.markers.size(); ++i) {
            float x = xAt(track_.markers[i].at);
            if (track_.markers[i].kind == Kind::Checkpoint) {
                iconX[i] = x;
                continue;
            }
            x = std::max(x, last + minGap);
            iconX[i] = x;
            last = x;
        }
        float overflow = last - (rail.right() - S(6));
        if (overflow > 0.0f)
            for (size_t i = track_.markers.size(); i-- > 0;) {
                if (track_.markers[i].kind == Kind::Checkpoint) continue;
                iconX[i] -= overflow;
                float limit = iconX[i] - minGap;
                overflow = 0.0f;
                for (size_t j = i; j-- > 0;)
                    if (track_.markers[j].kind != Kind::Checkpoint) {
                        overflow = std::max(0.0f, iconX[j] - limit);
                        break;
                    }
                if (overflow <= 0.0f) break;
            }
    }
    std::vector<std::pair<float, float>> labelSpans;  // no two labels overlap
    auto label = [&](const std::string& text, float x, Color c) {
        if (racing) return;
        float fs = 14.0f;
        float tw = ui.text().measure(text, FontFace::Bold, S(fs)).x;
        float a = x - tw * 0.5f, b = x + tw * 0.5f;
        for (const auto& [l, rr] : labelSpans)
            if (a < rr + S(10) && b > l - S(10)) return;
        labelSpans.push_back({a, b});
        TextStyle ls = style(ui, k * fs, c, FontFace::Bold, Align::Center, VAlign::Top);
        ls.glow = S(10);
        ls.glowColor = c.withAlpha(110);
        ls.shadow = true;
        ui.text().draw(text, {x, rail.center().y + S(34)}, ls);
    };
    auto nearMajor = [&](float x) {
        for (size_t i = 0; i < track_.markers.size(); ++i)
            if (track_.markers[i].kind != Kind::Checkpoint && std::abs(iconX[i] - x) < S(20)) return true;
        return false;
    };
    // Checkpoints first (small), then ambushes and bosses on top; boss labels win.
    for (size_t i = 0; i < track_.markers.size(); ++i) {
        const auto& m = track_.markers[i];
        if (m.kind != Kind::Checkpoint || nearMajor(iconX[i])) continue;
        Vec2 c{iconX[i], rail.center().y};
        bool on = (!racing && w.checkpointId() == m.objectId) || m.at <= reached + 0.002f;
        float s = S(8);
        if (on) r.drawGlow(c, S(22), cyan.withAlpha(140));
        // Its diamond (« losange »: its tips at 29 px of 64 from its centre), its edge then its heart.
        art.sprite("losange", c, (s + S(2)) * 64.0f / 29.0f, on ? cyan : Color{90, 106, 144, 255});
        art.sprite("losange", c, s * 64.0f / 29.0f, on ? Color{210, 255, 250, 255} : Color{10, 14, 30, 255});
    }
    for (int pass = 0; pass < 2; ++pass)
        for (size_t i = 0; i < track_.markers.size(); ++i) {
            const auto& m = track_.markers[i];
            if (m.kind == Kind::Checkpoint || (pass == 0) != (m.kind == Kind::Boss)) continue;
            float x = iconX[i];
            Vec2 c{x, rail.center().y};
            if (std::abs(x - xAt(m.at)) > S(2))  // nudged: a thin tick shows the real place
                art.flat({xAt(m.at) - S(1), rail.y - S(6), S(2), railH + S(12)}, 0.0f, Color{255, 255, 255, 110});
            if (m.kind == Kind::Ambush) {
                auto* zone = dynamic_cast<CombatZoneEntity*>(w.entity(m.objectId));
                bool cleared = zone && zone->cleared();
                bool active = zone && zone->started() && !cleared;
                Color col = m.color;
                if (cleared) col = Color{150, 160, 180, 255};
                float pulse = active ? 1.0f + 0.3f * std::sin(t * 9.0f) : (cleared ? 1.0f : 1.0f + 0.15f * std::sin(t * 3.0f));
                if (!cleared) {
                    r.drawGlow(c, S(50) * pulse, col.withAlpha(active ? 230 : 170));
                    r.drawGlow(c, S(22), Color{255, 255, 255, 60});
                }
                float k = S(1.45f) * (active ? 1.0f + 0.08f * std::sin(t * 9.0f) : 1.0f);
                // The skull (ui/hud_parts.png « crane »): its rim the colour of the ambush, its bone lighter, its eyes lit.
                Color bone = cleared ? Color{170, 178, 196, 255} : Color::lerp(col, Color::white(), 0.55f);
                const float side = 32.0f * k;  // the frame's skull: 42 px across of 64, as its old cranium (21 k)
                const Vec2 sc = c;
                art.sprite("crane", sc, side, bone);
                if (!cleared) art.sprite("crane_yeux", sc, side, Color::lerp(col, Color::white(), 0.25f).withAlphaF(std::min(1.0f, pulse)));
                if (cleared) {
                    // Green badge with a check mark.
                    Vec2 b = c + Vec2{9.0f * k, 7.0f * k};
                    r.drawGlow(b, S(14), green.withAlpha(150));
                    art.sprite("coche", b, 12.8f * k, green);  // its disc: radius 30 of 64 (6 k)
                }
                Color lc = cleared ? green : Color::lerp(col, Color::white(), 0.35f);
                label(cleared ? "nettoyée" : active ? "en cours !" : m.label, x, lc);
            } else {
                bool alive = false;
                for (const auto& e : w.enemies())
                    if (e->objectId() == m.objectId && e->alive()) alive = true;
                const EnemyDefinition* def = w.enemyDefinition(m.enemyId);
                Color col = !alive ? Color{140, 150, 175, 255} : def ? BossBadge::color(*def) : gold;
                float rad = S(17);
                if (alive) {
                    float pulse = 1.0f + 0.2f * std::sin(t * 4.0f);
                    r.drawGlow(c, S(80) * pulse, Color::lerp(col, ember, 0.4f).withAlpha(140));
                    r.drawGlow(c, S(40), col.withAlpha(190));
                    // Rays turning around the boss.
                    for (int k = 0; k < 8; ++k) {
                        float a = t * 0.8f + static_cast<float>(k) * kPi / 4.0f;
                        Vec2 dir{std::cos(a), std::sin(a)};
                        art.line(c + dir * (rad + S(6)), c + dir * (rad + S(16 + 5 * std::sin(t * 3.0f + k))), S(2.5f), col.withAlpha(190));
                    }
                }
                if (def) BossBadge::draw(r, w.resources(), *def, c, rad, !alive, t);
                label(alive ? m.label : m.label + " — vaincu", x, col);
            }
        }

    // Exit portal at the end of the rail: turning rings in a violet glow.
    {
        Vec2 c{rail.right() + S(22), rail.center().y};
        bool done = (racing ? reached : shownProgress_) >= 0.995f;
        float pulse = 1.0f + 0.12f * std::sin(t * 2.0f);
        r.drawGlow(c, S(84) * pulse, violet.withAlpha(done ? 240 : 180));
        r.drawGlow(c, S(36), cyan.withAlpha(170));
        art.ring(c, S(18), S(3.5f), violet);
        art.ring(c, S(22), S(1.5f), violet.withAlpha(140));
        for (int k = 0; k < 3; ++k) {
            float a0 = t * 2.4f + static_cast<float>(k) * 2.0943951f;
            art.arc(c, S(13), S(3), a0, a0 + 1.3f, cyan);
            float a1 = -t * 1.6f + static_cast<float>(k) * 2.0943951f;
            art.arc(c, S(8), S(2), a1, a1 + 1.0f, Color{230, 200, 255, 255});
        }
        art.dot(c, S(4), Color{240, 255, 252, 255});
        label("portail", c.x, Color{212, 166, 255, 255});
    }

    // Runners (replay comparison): each one's character on the rail, the first above it,
    // the second below it, so they never cover each other; a letter in their colour.
    if (racing) {
        for (size_t i = 0; i < racers_.size() && i < 2; ++i) {
            const ProgressRacer& rc = racers_[i];
            float x = xAt(rc.at);
            bool above = i == 0;
            float bodyH = S(72);
            r.drawGlow({x, rail.center().y}, S(30), rc.color.withAlpha(200));
            art.dot({x, rail.center().y}, S(5), rc.color);
            float top = above ? rail.y - S(2) - bodyH : rail.bottom() + S(2);
            if (rc.texture && rc.src.w > 0.0f && rc.src.h > 0.0f) {
                float bw = bodyH * rc.src.w / rc.src.h;
                Rect dst{x - bw * 0.5f, top, bw, bodyH};
                r.drawGlow(dst.center(), S(26), rc.color.withAlpha(90));
                const float o = std::max(1.0f, S(1.4f));
                const Vec2 offs[4] = {{-o, 0}, {o, 0}, {0, -o}, {0, o}};
                for (Vec2 d : offs)
                    r.drawTexture(*rc.texture, &rc.src, {dst.x + d.x, dst.y + d.y, dst.w, dst.h}, rc.color.withAlpha(150), BlendMode::Additive,
                                  rc.flip);
                r.drawTexture(*rc.texture, &rc.src, dst, Color::lerp(Color{255, 255, 255, 255}, rc.color, 0.35f), BlendMode::Alpha, rc.flip);
            }
            // The letter: above the first one's head, under the second one's feet.
            Vec2 bc{x, above ? top - S(9) : top + bodyH + S(9)};
            art.dot(bc, S(10), rc.color);
            art.ring(bc, S(10), S(1.5f), Color{8, 12, 26, 230});
            TextStyle ls = style(ui, k * 13, Color{8, 12, 26, 255}, FontFace::Bold, Align::Center, VAlign::Middle);
            ui.text().draw(rc.letter, bc, ls);
        }
        return;
    }

    // The player: bright head, pulsing halo, expanding ring, orbiting sparks and a trail.
    {
        Vec2 h{xAt(std::clamp(progress_, 0.0f, 1.0f)), rail.center().y};
        for (int i = 1; i <= 8; ++i) {
            float bx = h.x - static_cast<float>(i) * S(8);
            if (bx < rail.x) break;
            float k = 1.0f - static_cast<float>(i) / 9.0f;
            art.dot({bx, h.y + std::sin(t * 7.0f + static_cast<float>(i)) * S(2)}, S(3.2f) * k, gold.withAlpha(static_cast<uint8_t>(220 * k)));
        }
        float pulse = 1.0f + 0.15f * std::sin(t * 5.0f);
        r.drawGlow(h, S(72) * pulse, gold.withAlpha(190));
        r.drawGlow(h, S(28), Color{255, 255, 255, 170});
        // Lens flare: a thin horizontal streak through the head.
        float fl = S(110) * pulse;
        // (« rayon »: a gaussian across, its 3 px core in a frame row 4 times as tall)
        art.streak({h.x - fl, h.y - S(6), fl, S(12)}, Color{255, 250, 235, 230}, HudArt::Side::Right);
        art.streak({h.x, h.y - S(6), fl, S(12)}, Color{255, 250, 235, 230}, HudArt::Side::Left);
        float wave = std::fmod(t, 1.2f) / 1.2f;
        art.ring(h, S(12) + S(22) * wave, S(2.5f), gold.withAlpha(static_cast<uint8_t>(220 * (1.0f - wave))));
        for (int k = 0; k < 4; ++k) {
            float a = t * 3.0f + static_cast<float>(k) * kPi * 0.5f;
            art.dot(h + Vec2{std::cos(a), std::sin(a) * 0.6f} * S(17), S(2.2f), Color{255, 240, 200, 230});
        }
        art.dot(h, S(11), gold);
        art.dot(h, S(8), Color{255, 252, 236, 255});
    }
    if (teamMarks) {
        // 2.62: every player on the rail, a dot of its colour ringed in white (a soul: dimmed).
        for (int i = w.teamSize(); i-- > 0;) {
            const GameWorld::TeamMember& m = w.member(i);
            if (m.presence == GameWorld::Presence::Gone) continue;
            const Vec2 c{xAt(teamAt_[static_cast<size_t>(i)]), rail.center().y};
            const bool inPlay = m.presence == GameWorld::Presence::Playing || m.presence == GameWorld::Presence::Aside;
            art.dot(c, S(8), Color{255, 255, 255, static_cast<uint8_t>(inPlay ? 235 : 120)});
            art.dot(c, S(6), teamColor(i).withAlpha(static_cast<uint8_t>(inPlay ? 255 : 110)));
        }
    }
}

void Hud::drawBoss(UIContext& ui, GameWorld& w, Vec2 o, float k) {
    HudArt art(ui.r(), ui.app().resources());
    auto S = [&](float v) { return ui.s(v) * k; };
    Enemy* b = w.activeBoss();
    if (!b || !b->alive()) return;
    float bw = S(900), bh = S(22);
    Rect bar{o.x - bw * 0.5f, o.y, bw, bh};
    art.panel(bar.expanded(S(4)), S(8), {6, 8, 18, 220});
    art.gauge({bar.x, bar.y, bar.w * bossBarDelayed_, bar.h}, S(6), {255, 230, 230, 200}, {255, 230, 230, 200});
    art.gauge({bar.x, bar.y, bar.w * b->hpRatio(), bar.h}, S(6), {255, 120, 140, 255}, {163, 18, 58, 255});
    // Phase thresholds
    for (const auto& ph : b->def().phases)
        if (ph.hpThreshold < 0.999f) art.flat({bar.x + bar.w * ph.hpThreshold - S(1), bar.y - S(4), S(3), bar.h + S(8)}, 0.0f, {255, 217, 138, 220});
    art.rim(bar.expanded(S(4)), S(8), {255, 77, 109, 160}, S(2));
    // 2.250: on its own plate, never wider than the bar: the boss standing under it no longer shows through the letters.
    std::string title = b->def().bossTitle.empty() ? b->def().name : b->def().bossTitle;
    const float fs = ui.fitFont(title, FontFace::Title, k * 26, bw - S(24));
    TextStyle st = style(ui, fs, {255, 230, 235, 255}, FontFace::Title, Align::Center, VAlign::Bottom);
    const Vec2 tsz = ui.text().measure(title, FontFace::Title, st.size);
    const Vec2 at{bar.center().x, bar.y - S(10)};
    art.panel({at.x - tsz.x * 0.5f - S(12), at.y - tsz.y - S(3), tsz.x + S(24), tsz.y + S(6)}, S(8), {6, 8, 18, 200});
    ui.text().draw(title, at, st);
}

void Hud::drawInteractPrompt(UIContext& ui, GameWorld& w, const WorldView& view) {
    HudArt art(ui.r(), ui.app().resources());
    Player& player = w.player();
    if (!player.alive()) return;
    const LevelEntity* e = w.nearestInteractable();
    const char* prompt = e ? e->interactPrompt() : "";
    // Grapple anchors: prompt when nothing else can be used (or in the air).
    if ((!e || !player.grounded()) && !player.movementPower()) {
        if (const Power* g = player.power("grapple"))
            if (const LevelEntity* t = GrapplePower::findTarget(player, w, g->def().param("range", 170.0f))) {
                e = t;
                prompt = "Grappin";
            }
    }
    Rect at = e ? e->box : Rect{};
    if (!e) {
        // 2.155: a creature to ride again, or one weak enough to tame.
        const Player::MountTarget t = player.findMountTarget(w);
        if (t.parked >= 0) {
            const ParkedMount& m = w.parkedMounts()[static_cast<size_t>(t.parked)];
            at = Rect::fromBottomCenter(m.feet, m.def->size);
            prompt = "Monter";
        } else if (t.enemy) {
            at = t.enemy->box;
            prompt = "Dompter";
        } else {
            return;
        }
    }
    Vec2 sp = view.toScreen({at.center().x, at.y - 10});
    float h = ui.s(34);
    TextStyle st = style(ui, 22, ui.theme().text, FontFace::Bold, Align::Left, VAlign::Middle);
    float tw = ui.text().measure(prompt, FontFace::Bold, st.size).x;
    float total = h + ui.s(10) + tw;
    float bob = std::sin(time_ * 4.0f) * ui.s(3);
    Vec2 pos{sp.x - total * 0.5f, sp.y - h + bob};
    const Rect plate{pos.x - ui.s(10), pos.y - h * 0.5f - ui.s(6), total + ui.s(20), h + ui.s(12)};
    promptRect_ = plate.expanded(ui.s(3));  // 2.129: the floating bars keep off it (its bob included)
    art.panel(plate, ui.s(10), {6, 10, 22, 190});
    Glyphs::drawHint(ui, Action::Interact, prompt, pos, h);
}

void Hud::drawPowerUse(UIContext& ui, const PowerDefinition& def, int slot, Vec2 center, float h, float alpha) {
    const PowerTriggerInfo t = powerTriggerInfo(def);
    if (t.kind == PowerTrigger::SlotKey) {
        // The key of the slot it went to.
        const std::string text = "pour l'utiliser";
        Action key = powerSlotAction(slot);
        float w = Glyphs::measureAction(ui, key, h) + h * 0.3f + ui.text().measure(text, FontFace::Body, h * 0.62f).x;
        Glyphs::drawHint(ui, key, text, {center.x - w * 0.5f, center.y}, h);
        return;
    }
    // Not on the key of its slot: its move, or « passif », in the dashed gold frame.
    const std::string text = t.kind == PowerTrigger::Passive ? "Passif : toujours actif" : t.how;
    float w = Glyphs::drawFreePowerUse(ui, t.keys, text, {0.0f, 0.0f}, h, alpha, false);
    Glyphs::drawFreePowerUse(ui, t.keys, text, {center.x - w * 0.5f, center.y}, h, alpha);
}

void Hud::drawMessages(UIContext& ui, GameWorld& w) {
    HudArt art(ui.r(), ui.app().resources());
    // The Outremonde's rooms end two tiles under their floor: there the hints go above Nova, not over her.
    float hintY = ui.screenH() - ui.s(w.activeBoss() ? 210 : exploration_.total > 0 ? 290 : 150);
    // One title at a time (the newest): several guardians of an ambush may speak at once (their phases, their rage), a region's
    // name may still be up when its boss wakes (2.249: everywhere, not only in the raids), never one title over another.
    const WorldMessage* newestTitle = nullptr;
    titleRects_.clear();
    hintRects_.clear();  // the hints of this frame (2.128: the floating bars keep off them at the next; 2.129: under the titles)
    for (const auto& m : w.messages())
        if (w.shownHere(m) && (m.style == WorldMessage::Style::Title || m.style == WorldMessage::Style::Boss) && m.age < m.duration) newestTitle = &m;
    // 2.129: the titles first (where they are, measured: titleRects_), then the rest: a hint never goes over a title and
    // its subtitle (a gigaboss waking: its name, its description), it stays under them or is not shown while they are.
    const auto overTitle = [&](const Rect& box) {
        return std::any_of(titleRects_.begin(), titleRects_.end(), [&](const Rect& t) { return t.intersects(box.expanded(ui.s(4))); });
    };
    for (int pass = 0; pass < 2; ++pass)
    for (const auto& m : w.messages()) {
        if (!w.shownHere(m)) continue;  // 2.84: another player's (a power they picked up)
        const bool title = m.style == WorldMessage::Style::Title || m.style == WorldMessage::Style::Boss;
        if (title != (pass == 0)) continue;
        if (newestTitle && title && &m != newestTitle) continue;
        float a = std::min({1.0f, m.age / 0.3f, (m.duration - m.age) / 0.5f});
        if (a <= 0.0f) continue;
        switch (m.style) {
            case WorldMessage::Style::Hint: {
                TextStyle st = style(ui, 26, ui.theme().text.withAlphaF(a), FontFace::Body, Align::Center, VAlign::Middle);
                Vec2 sz = ui.text().measure(m.text, FontFace::Body, st.size);
                if (!hintAvoid_.empty() || sz.x > ui.screenW() - ui.s(92)) {
                    // The raids' HUD: between its panels at this height (the chat at the bottom left…), smaller, then on two lines.
                    // A text wider than the screen (a long sign of the Outremonde) takes the same way, with no panel to avoid.
                    const float cx = ui.screenW() * 0.5f;
                    float half = cx - ui.s(16);
                    for (const Rect& o : hintAvoid_) {
                        if (o.bottom() < hintY - ui.s(48) || o.y > hintY + ui.s(48)) continue;
                        if (o.right() <= cx) half = std::min(half, cx - o.right() - ui.s(12));
                        else if (o.x >= cx) half = std::min(half, o.x - cx - ui.s(12));
                    }
                    const float maxW = std::max(ui.s(240), half * 2.0f - ui.s(60));
                    if (sz.x > maxW) {
                        const float fs = ui.fitFont(m.text, FontFace::Body, 26, maxW, 0.8f);
                        st.size = ui.s(fs);
                        sz = ui.text().measure(m.text, FontFace::Body, st.size);
                        if (sz.x > maxW) {
                            const Vec2 wsz = ui.text().measureWrapped(m.text, FontFace::Body, st.size, maxW);
                            Rect bg = Rect::fromCenter({cx, hintY - (wsz.y - sz.y) * 0.5f}, {wsz.x + ui.s(60), wsz.y + ui.s(22)});
                            if (overTitle(bg)) break;  // 2.129: under the title, or not shown while it is
                            hintRects_.push_back(bg);
                            art.panel(bg, ui.s(18), Color{6, 10, 24, 200}.withAlphaF(0.8f * a));
                            art.rim(bg, ui.s(18), ui.theme().accent.withAlphaF(0.4f * a), ui.s(1.5f));
                            TextStyle wst = st;
                            wst.align = Align::Left;
                            wst.valign = VAlign::Top;
                            ui.text().drawWrapped(m.text, {cx - wsz.x * 0.5f, bg.y + ui.s(11)}, maxW, wst);
                            hintY = bg.y - ui.s(32);
                            break;
                        }
                    }
                }
                Rect bg = Rect::fromCenter({ui.screenW() * 0.5f, hintY}, {sz.x + ui.s(60), sz.y + ui.s(22)});
                if (overTitle(bg)) break;  // 2.129: under the title, or not shown while it is
                hintRects_.push_back(bg);
                art.panel(bg, bg.h * 0.5f, Color{6, 10, 24, 200}.withAlphaF(0.8f * a));
                art.rim(bg, bg.h * 0.5f, ui.theme().accent.withAlphaF(0.4f * a), ui.s(1.5f));
                ui.text().draw(m.text, {ui.screenW() * 0.5f, hintY}, st);
                hintY -= ui.s(64);
                break;
            }
            case WorldMessage::Style::Title:
            case WorldMessage::Style::Boss: {
                bool boss = m.style == WorldMessage::Style::Boss;
                float y = ui.screenH() * (boss ? 0.36f : 0.26f);
                // 2.251: never over the boss's bar, where the player put it (a region's name as its boss wakes)
                const Rect& bossBar = drawn_[static_cast<size_t>(HudElement::Boss)];
                if (bossBar.w > 0.0f && Rect{0, y - ui.s(60), ui.screenW(), ui.s(150)}.intersects(bossBar))
                    y = bossBar.bottom() + ui.s(158) <= ui.screenH() ? bossBar.bottom() + ui.s(68) : bossBar.y - ui.s(98);
                float slide = (1.0f - std::min(1.0f, m.age / 0.4f)) * ui.s(30);
                // Titan 20 / Horloger 4: a giga-boss's in the colours of its arena (setBossTitleColors).
                const Color bossText = bossTint_ ? bossTitle_ : Color{255, 120, 140, 255};
                const Color bossGlow = bossTint_ ? bossGlow_ : ui.theme().danger;
                TextStyle st = style(ui, boss ? 64 : 52, (boss ? bossText : Color::white()).withAlphaF(a), FontFace::Title, Align::Center,
                                     VAlign::Middle);
                st.glow = ui.s(24);
                st.glowColor = (boss ? bossGlow : ui.theme().accent).withAlphaF(0.35f * a);
                art.fade({0, y - ui.s(60), ui.screenW() * 0.5f, ui.s(150)}, Color{4, 8, 18, 170}.withAlphaF(a), HudArt::Side::Right);
                art.fade({ui.screenW() * 0.5f, y - ui.s(60), ui.screenW() * 0.5f, ui.s(150)}, Color{4, 8, 18, 170}.withAlphaF(a), HudArt::Side::Left);
                // The raids' HUD: the title between its panels at that height (smaller, then shortened), never under one.
                std::string titleText = m.text;
                float textRoom = ui.s(1100);
                if (raidView_ && !hintAvoid_.empty()) {
                    const float cx = ui.screenW() * 0.5f;
                    float half = cx - ui.s(16);
                    for (const Rect& o : hintAvoid_) {
                        if (o.bottom() < y - ui.s(56) || o.y > y + ui.s(96)) continue;
                        if (o.right() <= cx) half = std::min(half, cx - o.right() - ui.s(12));
                        else if (o.x >= cx) half = std::min(half, o.x - cx - ui.s(12));
                    }
                    textRoom = std::max(ui.s(200), half * 2.0f - ui.s(30) - slide);
                    const float fs = ui.fitFont(m.text, FontFace::Title, boss ? 64 : 52, textRoom, 0.45f);
                    st.size = ui.s(fs);
                    st.glow = ui.s(24.0f * fs / (boss ? 64.0f : 52.0f));
                    titleText = ui.elide(m.text, FontFace::Title, fs, textRoom);
                }
                ui.text().draw(titleText, {ui.screenW() * 0.5f + slide, y}, st);
                const Vec2 titleSize = ui.text().measure(titleText, FontFace::Title, st.size);
                float titleW = titleSize.x;
                // Below the title, one after the other: subtitle, characteristics, button.
                float yy = y + (raidView_ && !hintAvoid_.empty() ? std::max(ui.s(30), titleSize.y * 0.5f + ui.s(10)) : ui.s(44));
                if (!m.subtitle.empty()) {
                    TextStyle sub = style(ui, 26, ui.theme().text.withAlphaF(a), FontFace::Body, Align::Center, VAlign::Top);
                    float maxW = std::min(ui.s(1100), textRoom);
                    Vec2 sz = ui.text().measureWrapped(m.subtitle, FontFace::Body, sub.size, maxW);
                    sub.align = Align::Left;
                    ui.text().drawWrapped(m.subtitle, {ui.screenW() * 0.5f - sz.x * 0.5f, yy}, maxW, sub);
                    yy += sz.y + ui.s(12);
                    titleW = std::max(titleW, sz.x);
                }
                // Raid 2: where it is (its text and its slide), what is written over the world keeps off it.
                titleRects_.push_back({ui.screenW() * 0.5f - titleW * 0.5f - ui.s(24), y - titleSize.y * 0.5f - ui.s(10), titleW + ui.s(48) + slide,
                                       yy - (y - titleSize.y * 0.5f - ui.s(10))});
                if (!m.detail.empty()) {
                    // A power picked up: its characteristics on a band.
                    float fs = ui.fitFont(m.detail, FontFace::Bold, 22, ui.s(1100));
                    float tw = ui.text().measure(m.detail, FontFace::Bold, ui.s(fs)).x;
                    Rect band{ui.screenW() * 0.5f - tw * 0.5f - ui.s(18), yy, tw + ui.s(36), ui.s(40)};
                    art.panel(band, ui.s(20), Color{8, 14, 30, 210}.withAlphaF(a));
                    art.rim(band, ui.s(20), ui.theme().warm.withAlphaF(0.6f * a), std::max(1.0f, ui.s(1.2f)));
                    ui.label(m.detail, band.center(), fs, ui.theme().warm.withAlphaF(a), Align::Center, FontFace::Bold, VAlign::Middle);
                    yy += band.h + ui.s(12);
                }
                // Power unlock: how to use the new power, centred below the rest.
                if (const PowerDefinition* def = m.power.empty() ? nullptr : w.content().power(m.power))
                    drawPowerUse(ui, *def, m.powerSlot, {ui.screenW() * 0.5f, std::max(y + ui.s(130), yy + ui.s(30))}, ui.s(40), a);
                break;
            }
            case WorldMessage::Style::Secret: {
                TextStyle st = style(ui, 34, Color{255, 217, 138, 255}.withAlphaF(a), FontFace::Title, Align::Center, VAlign::Middle);
                st.glow = ui.s(16);
                st.glowColor = Color{255, 217, 138, 60};
                ui.text().draw(m.text, {ui.screenW() * 0.5f, ui.screenH() * 0.2f}, st);
                break;
            }
            case WorldMessage::Style::Dialogue: {
                float bw = ui.s(1100), bh = ui.s(150);
                Rect box{(ui.screenW() - bw) * 0.5f, ui.screenH() - bh - ui.s(50), bw, bh};
                art.panel(box, ui.s(14), Color{8, 12, 28, 230}.withAlphaF(a));
                art.rim(box, ui.s(14), ui.theme().accent.withAlphaF(0.6f * a), ui.s(2));
                TextStyle sp = style(ui, 24, ui.theme().accent.withAlphaF(a), FontFace::Bold);
                ui.text().draw(m.speaker, {box.x + ui.s(28), box.y + ui.s(18)}, sp);
                TextStyle tx = style(ui, 24, ui.theme().text.withAlphaF(a), FontFace::Body);
                ui.text().drawWrapped(m.text, {box.x + ui.s(28), box.y + ui.s(56)}, box.w - ui.s(56), tx);
                break;
            }
        }
    }
}

void Hud::drawCinematic(UIContext& ui, GameWorld& w) {
    HudArt art(ui.r(), ui.app().resources());
    const CinematicPlayer& c = w.cinematic();
    float lb = c.letterbox();
    if (lb > 0.0f) {
        float h = ui.screenH() * 0.11f * applyEase(Ease::InOutCubic, lb);
        art.flat({0, 0, ui.screenW(), h}, 0.0f, {0, 0, 0, 255});
        art.flat({0, ui.screenH() - h, ui.screenW(), h}, 0.0f, {0, 0, 0, 255});
    }
    float ta = c.titleAlpha();
    if (ta > 0.0f && !c.title().empty()) {
        if (c.titleIsCaption()) {
            TextStyle st = style(ui, 30, ui.theme().text.withAlphaF(ta), FontFace::Body, Align::Center, VAlign::Middle);
            ui.text().draw(c.title(), {ui.screenW() * 0.5f, ui.screenH() * 0.82f}, st);
        } else {
            TextStyle st = style(ui, 74, Color::white().withAlphaF(ta), FontFace::Title, Align::Center, VAlign::Middle);
            st.glow = ui.s(30);
            st.glowColor = ui.theme().accent.withAlphaF(0.3f * ta);
            ui.text().draw(c.title(), {ui.screenW() * 0.5f, ui.screenH() * 0.42f}, st);
            if (!c.subtitle().empty()) {
                TextStyle sub = style(ui, 30, ui.theme().accent.withAlphaF(ta), FontFace::Body, Align::Center, VAlign::Middle);
                ui.text().draw(c.subtitle(), {ui.screenW() * 0.5f, ui.screenH() * 0.42f + ui.s(70)}, sub);
            }
        }
    }
    float da = c.dialogueAlpha();
    if (da > 0.0f && !c.dialogue().empty()) {
        float bw = ui.s(1100);
        Rect box{(ui.screenW() - bw) * 0.5f, ui.screenH() * 0.89f - ui.s(150), bw, ui.s(130)};
        art.panel(box, ui.s(14), Color{8, 12, 28, 220}.withAlphaF(da));
        art.rim(box, ui.s(14), ui.theme().accent.withAlphaF(0.5f * da), ui.s(2));
        TextStyle sp = style(ui, 24, ui.theme().accent.withAlphaF(da), FontFace::Bold);
        ui.text().draw(c.speaker(), {box.x + ui.s(28), box.y + ui.s(16)}, sp);
        TextStyle tx = style(ui, 24, ui.theme().text.withAlphaF(da), FontFace::Body);
        ui.text().drawWrapped(c.dialogue(), {box.x + ui.s(28), box.y + ui.s(52)}, box.w - ui.s(56), tx);
    }
    if (c.active() && c.skippable()) {
        float h = ui.s(30);
        Vec2 pos{ui.screenW() - ui.s(330), ui.screenH() - ui.s(40)};
        Glyphs::drawHint(ui, Action::MenuConfirm, "Maintenir pour passer", pos, h);
        if (skipHold_ > 0.0f)
            art.flat({pos.x, pos.y + h * 0.7f, ui.s(290) * std::min(1.0f, skipHold_), ui.s(3)}, 0.0f, ui.theme().accent);
    }
    if (c.fade() > 0.0f)
        art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, Color{2, 4, 10, 255}.withAlphaF(c.fade()));
}

}  // namespace cosmic
