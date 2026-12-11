// 2.107, « L'œuf » (docs/ENEMY_FORMAT.md § 2.3, EnemyEgg): a rule any enemy may use, never a boss.
//
// At its first death (its health run out by a blow, takeDamage or wound) the enemy leaves an egg where it fell:
// its own small box and health, its own clip (its frames are the stages of its cracks, chosen by the time left,
// never by the clip's own pace), and a countdown shown above it (a ring that empties, red at the end; the egg
// throbs faster and faster and shakes before it hatches). It falls to the floor (a flyer's egg too), never moves,
// never hurts, never resists a blow (every type of damage counts, no immunity), and is never frozen.
//   * Broken in time (or lost: a deadly liquid, a pit): its shell bursts, and that is its real end (score, drops,
//     the level's « killed », its creatures vanishing with it: GameWorld::onEnemyKilled).
//   * Not broken: after `hatchSeconds` it hatches, once, into its rage form: itself, or the entity `rageId` (never a
//     boss), with the overrides of `rage` (health, speed, damage, cooldowns, look, light, score). That form never
//     lays again; its end is its real end. It keeps its uid, its object id, its summoner and its creatures: the
//     level's spawners, arenas and statistics follow it as the same enemy.
// Everything here runs in the fixed step and reads no random number: records, replays and the TAS replay it
// exactly (InputFrame's digest carries its stage and its countdown). An enemy without an egg never comes here.

#include <algorithm>
#include <cmath>

#include "engine/core/DetMath.h"
#include "engine/resources/ResourceManager.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/AttackFx.h"
#include "game/gameplay/GameWorld.h"

namespace cosmic {

namespace {
constexpr float kLaidGuard = 0.3f;    // the blow (or the combo) that laid it does not break it at once
constexpr float kHatchGuard = 0.35f;  // nor the first blow on its rage form as it comes out
constexpr float kShakeSeconds = 1.5f; // it shakes for the last seconds before hatching

/// A box of `size` with its feet at `feet`, or the nearest place beside it out of the walls (the same order on
/// every machine); as it is when there is none.
Rect freeBox(GameWorld& w, Vec2 feet, Vec2 size) {
    MoveOptions opt;
    opt.isEnemy = true;
    for (int k = 0; k <= 16; ++k)
        for (float side : {1.0f, -1.0f}) {
            if (k == 0 && side < 0.0f) continue;
            const Rect r = Rect::fromBottomCenter(feet + Vec2{side * 2.0f * static_cast<float>(k), 0.0f}, size);
            if (!w.physics().overlapsSolid(r, opt)) return r;
        }
    return Rect::fromBottomCenter(feet, size);
}

uint8_t mul8(uint8_t a, uint8_t b) { return static_cast<uint8_t>((static_cast<int>(a) * static_cast<int>(b) + 127) / 255); }
}  // namespace

bool Enemy::laysEgg() const {
    return def_.egg && !def_.isBoss && eggStage_ == 0 && mirrorOf_ == 0 && !vanishing && !lastStand_;
}

void Enemy::layEgg(GameWorld& w) {
    const EnemyEgg& egg = *def_.egg;
    // Whatever it was doing ends with it, as at its death; its lasting effects (cages, frost, lava) go with it.
    attack_ = nullptr;
    staged_.clear();
    burstsLeft_ = 0;
    comboLeft_ = 0;
    perched_ = dropThrough_ = false;
    stage_ = Stage::None;
    golem_ = GolemStage::None;
    frozenTimer_ = slowTimer_ = 0.0f;
    w.hazards().removeOwner(w, uid_);
    const Vec2 was = box.center();
    eggStage_ = 1;
    eggTotal_ = eggTimer_ = egg.hatchSeconds;
    eggAnim_ = egg.anim;
    hp_ = maxHp_ = egg.hp;
    // The egg where it fell: its feet where the enemy's were.
    box = freeBox(w, box.bottomCenter(), egg.size);
    prevBox = box;
    vel = {0.0f, -40.0f};  // it drops out of it with a little hop
    engaged_ = true;
    state_ = EnemyState::Egg;
    stateTimer_ = 0.0f;
    invuln_ = kLaidGuard;
    hurtFlash_ = 0.0f;
    playClip(eggAnim_, true);
    w.playSound(def_.deathSound, was, 0.9f);
    w.particles().emit("enemy_death", was, 0.8f);
    w.shake(0.15f);
}

void Enemy::stepEgg(GameWorld& w, float dt) {
    eggTimer_ = std::max(0.0f, eggTimer_ - dt);
    vel.x = approach(vel.x, 0.0f, 500.0f * dt);
    applyPhysics(w, dt);  // it falls to the floor (applyPhysics: an egg never flies)
    if (box.y > w.level().bounds.bottom() + 64.0f) {
        kill(w);  // fallen out of the world (a pit): lost, its real end
        return;
    }
    if (eggTimer_ <= 0.0f) hatch(w);
}

bool Enemy::hitEgg(GameWorld& w, const DamageInfo& dmg) {
    // Its shell takes every blow as it is: no resistance, no immunity (it can always be broken), never pushed.
    const float amount = dmg.amount;
    if (!(amount > 0.0f)) return false;
    hp_ -= amount;
    w.noteEnemyDamaged(*this, dmg, amount);
    hurtFlash_ = 0.14f;
    invuln_ = 0.12f;
    w.particles().emit("hit_spark", box.center(), 0.8f);
    if (hp_ <= 0.0f) {
        kill(w);  // broken in time: its real end (Enemy::kill, its shell bursting)
        return true;
    }
    w.playSound("sounds/story_egg_crack.wav", box.center(), 0.55f, w.fxRng().range(1.15f, 1.35f));
    return true;
}

void Enemy::adopt(GameWorld& w, const EnemyDefinition& d) {
    def_ = d;
    if (!def_.assetRoot.empty()) w.resources().pushMount(def_.assetRoot);
    AnimationSetPtr set = w.resources().animation(def_.animation);
    if (!def_.assetRoot.empty()) w.resources().popMount();
    if (set) anim_.setSet(std::move(set));
    scanAttacks();
    teleportTimer_ = def_.teleportCooldown;
    defendCooldown_ = 0.0f;
}

void Enemy::hatch(GameWorld& w) {
    const EnemyEgg egg = *def_.egg;  // a copy: its definition may be another one below
    const Vec2 feet = box.bottomCenter();
    if (!egg.rageId.empty())
        if (const EnemyDefinition* other = w.enemyDefinition(egg.rageId); other && !other->isBoss && other->id != def_.id) adopt(w, *other);
    // Its rage: what changes from the form that hatches (its own copy of its definition: nothing else sees it).
    const EggRage& r = egg.rage;
    if (r.hp > 0.0f) def_.hp = r.hp;
    def_.speed = std::clamp(def_.speed * r.speedMultiplier, 0.0f, 1000.0f);
    def_.contactDamage = std::min(50.0f, def_.contactDamage * r.damageMultiplier);
    for (AttackDef& a : def_.attacks) {
        a.damage = std::min(50.0f, a.damage * r.damageMultiplier);
        a.cooldown = std::clamp(a.cooldown * r.cooldownMultiplier, 0.0f, 60.0f);
    }
    def_.scale = std::clamp(def_.scale * r.scaleMultiplier, 0.25f, 4.0f);
    def_.tint = Color{mul8(def_.tint.r, r.tint.r), mul8(def_.tint.g, r.tint.g), mul8(def_.tint.b, r.tint.b), mul8(def_.tint.a, r.tint.a)};
    if (r.hasLight) {
        def_.lightColor = r.lightColor;
        def_.lightRadius = r.lightRadius;
    }
    if (r.score >= 0) def_.scoreValue = r.score;
    def_.egg.reset();  // its rage never lays again
    eggStage_ = 2;
    eggTimer_ = 0.0f;
    rageAnim_ = r.anim;
    hp_ = maxHp_ = def_.hp;
    standSize_ = def_.size;
    box = freeBox(w, feet, def_.size);
    prevBox = box;
    vel = {0.0f, def_.flying ? -70.0f : -120.0f};  // it bursts out of its shell
    engaged_ = true;
    state_ = EnemyState::Alert;
    stateTimer_ = 0.35f;
    invuln_ = kHatchGuard;
    hurtFlash_ = 0.14f;
    for (size_t i = 0; i < attackCooldowns_.size(); ++i) attackCooldowns_[i] = 0.7f + 0.25f * static_cast<float>(i);
    face(w.nearestPlayer(box.center()).center().x - box.center().x);
    playClip("idle", true);  // its rage clip (playClip)
    w.playSound("sounds/story_egg_crack.wav", box.center(), 1.0f);
    w.playSound(def_.alertSound, box.center(), 0.9f, 0.85f);
    w.particles().emit("rock_shatter", feet + Vec2{0.0f, -egg.size.y * 0.5f}, 1.0f);
    w.particles().emit("enemy_spawn", box.center(), 1.0f);
    w.shake(0.3f);
}

void Enemy::renderEgg(RenderContext& ctx, const Texture& tex, Rect src, Vec2 feet, bool flip) const {
    const AnimationSet& set = *anim_.set();
    const float prog = eggBroken_ ? 1.0f : eggProgress();
    // Its cracks: the frame of the time gone by (whole .. bursting); broken, its last one.
    if (const AnimationClip* c = set.clip(eggAnim_); c && c->frameCount() > 0) {
        const int n = c->frameCount();
        src = set.frameRect(*c, eggBroken_ ? n - 1 : std::clamp(static_cast<int>(prog * static_cast<float>(n)), 0, n - 1));
    }
    // It throbs faster and faster (2 → 7 beats a second), on its own clock: the same on every screen.
    const float T = std::max(0.1f, eggTotal_);
    const float e = T - eggTimer_;
    const float phase = 2.0f * kPi * (2.0f * e + 5.0f * e * e * e / (3.0f * T * T));
    const float pulse = eggBroken_ ? 0.0f : 0.5f + 0.5f * dmath::sin(phase);
    Vec2 at = feet;
    if (!eggBroken_ && eggTimer_ < kShakeSeconds) at.x += dmath::sin(phase * 3.0f) * (kShakeSeconds - eggTimer_) * 0.7f;
    const Rect dst = anim_.destRect(at, flip, def_.scale * (1.0f + (0.03f + 0.07f * prog) * pulse));
    Color tint = def_.tint;
    if (state_ == EnemyState::Dead) tint.a = static_cast<uint8_t>(std::clamp(deathTimer_ / 0.9f, 0.0f, 1.0f) * tint.a);
    ctx.r.drawWorldTexture(tex, &src, dst, tint, BlendMode::Alpha, flip);
    if (hurtFlash_ > 0.0f)
        ctx.r.drawWorldTexture(tex, &src, dst, Color{255, 255, 255, static_cast<uint8_t>(hurtFlash_ / 0.14f * 220)}, BlendMode::Additive, flip);
    if (eggBroken_) return;
    // Its fire grows inside it, and its light.
    const Color lc = def_.lightColor;
    const Vec2 mid = feet + Vec2{0.0f, -box.h * 0.5f};
    ctx.r.drawWorldTexture(tex, &src, dst, Color{lc.r, lc.g, lc.b, static_cast<uint8_t>(30 + 150 * prog * pulse)}, BlendMode::Additive, flip);
    ctx.r.drawWorldGlow(mid, (6.0f + 10.0f * prog) * (0.8f + 0.4f * pulse), lc.withAlpha(static_cast<uint8_t>(50 + 110 * prog)));
    ctx.lights.add(mid, std::max(12.0f, def_.lightRadius * (0.4f + 0.6f * prog)), lc);
}

void Enemy::renderEggTimer(RenderContext& ctx) const {
    // How long it has left: a ring over it that empties clockwise from the top, red for its last third.
    // Lot D of the textures: its track a soft ring, its time the pieces of a ring of AttackFx.
    const Vec2 feet = lerpv(prevBox.bottomCenter(), box.bottomCenter(), ctx.alpha);
    const Vec2 c = feet + Vec2{0.0f, -box.h * def_.scale - 9.0f};
    const float rr = 5.0f, th = 1.7f;
    const float left = eggTotal_ > 0.0f ? std::clamp(eggTimer_ / eggTotal_, 0.0f, 1.0f) : 0.0f;
    const bool late = left < 0.34f;
    const float blink = late ? 0.5f + 0.5f * dmath::sin(ctx.time * 18.0f) : 1.0f;
    AttackFx afx(ctx);
    afx.halo(c, rr, th + 1.5f, Color{16, 10, 22, 190}, 1.0f, BlendMode::Alpha);
    afx.arcRing(c, rr, -kPi * 0.5f, 2.0f * kPi * left, late ? Color{255, 84, 64, static_cast<uint8_t>(150 + 100 * blink)} : Color{255, 236, 196, 235});
}

}  // namespace cosmic
