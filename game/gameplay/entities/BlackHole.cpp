// La Mer de nuages: the black hole under a room without ground (BlackHole.h). Its rules run in fixedUpdate (simulation
// 47); its whirl, its star dust and the draft over it are display only.

#include "game/gameplay/entities/BlackHole.h"

#include <algorithm>
#include <cmath>

#include "engine/core/DetMath.h"
#include "engine/physics/PhysicsWorld.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/gameplay/entities/Mechanics6.h"

namespace cosmic {

namespace {
constexpr const char* kSheet = "sprites/objects/black_hole.png";
// The sheet (logical px, tools/assetgen/environment/black_hole.py): the band's 8 frames (64 × 32) on its first row; under
// them the spiral (64 × 64), its heart (64 × 64), four motes of star dust (8 × 8) and a streak of the draft (8 × 48).
constexpr float kBandW = 64.0f, kBandH = 32.0f;
constexpr int kBandFrames = 8;
const Rect kSpiral{0.0f, 32.0f, 64.0f, 64.0f};
const Rect kHeart{64.0f, 32.0f, 64.0f, 64.0f};
const Rect kStreak{160.0f, 32.0f, 8.0f, 48.0f};
Rect mote(int k) { return {128.0f + 8.0f * static_cast<float>(k % 4), 32.0f, 8.0f, 8.0f}; }

float frac(float x) { return x - std::floor(x); }
// A fixed scatter of [0, 1) from an index (display only).
float scatter(int i, int salt) {
    uint32_t h = static_cast<uint32_t>(i) * 2654435761u ^ static_cast<uint32_t>(salt) * 40503u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return static_cast<float>(h & 0xFFFFu) / 65536.0f;
}
float smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
}  // namespace

float BlackHoleEntity::pullHeight() const { return std::clamp(obj_.prop<float>("pull", 4.0f), 0.0f, 40.0f) * 16.0f; }

void BlackHoleEntity::init(GameWorld& w) {
    // Its room: the camera zone over its band, else the column over it up to the top of the level.
    const Vec2 above{box.center().x, box.y - 1.0f};
    room_ = {box.x, w.level().bounds.y, box.w, std::max(0.0f, box.y - w.level().bounds.y)};
    for (const auto& e : w.entities())
        if (auto* cz = dynamic_cast<const CameraZoneEntity*>(e.get()); cz && cz->box.contains(above)) {
            room_ = cz->box;
            break;
        }
}

void BlackHoleEntity::onPlayerRespawn(GameWorld&) {
    // A respawn at a checkpoint: every player comes into the room anew.
    for (Track& t : track_) t = Track{};
}

void BlackHoleEntity::digest(std::vector<float>& out) const {
    for (const Track& t : track_) {
        if (t.t < 0.0f && !t.inRoom) continue;
        out.push_back(t.t), out.push_back(t.ground.x), out.push_back(t.ground.y), out.push_back(static_cast<float>(t.cloud));
    }
}

Vec2 BlackHoleEntity::comeBack(const GameWorld& w, int i) const {
    if (i < 0 || i >= kMaxPlayers) return w.respawnPoint();
    const Track& tr = track_[i];
    const float half = w.playerAt(i).box.w * 0.5f;
    // The cloud she stood on last, where it is now, as long as it has not sunk to the edge of the draft.
    if (tr.cloud != 0)
        if (const Collider* c = w.physics().get(tr.cloud); c && c->enabled && c->box.y <= box.y - 16.0f && c->box.w >= 2.0f * half)
            return {std::clamp(c->box.x + tr.cloudX, c->box.x + half, c->box.right() - half), c->box.y};
    if (tr.hasGround) return tr.ground;
    if (tr.hasEntry) return tr.entry;
    return w.respawnPoint();
}

void BlackHoleEntity::fixedUpdate(GameWorld& w, float dt) {
    if (!active) return;
    w.forEachPlayer([&](Player& p) {
        const int i = w.currentPlayer();
        if (i >= 0 && i < kMaxPlayers) step(w, p, i, dt);
    });
    engulf(w);
}

void BlackHoleEntity::step(GameWorld& w, Player& p, int i, float dt) {
    Track& tr = track_[i];
    if (tr.t >= 0.0f) {
        swallowStep(w, p, tr, dt);
        return;
    }
    const Vec2 feet = p.feet();
    const bool free = p.alive() && !p.respawning() && !p.inPipe();
    // Her way into the room, and the last safe ground she stood on there (out of the band's edge).
    const bool inside = p.alive() && room_.expanded(2.0f).contains(p.center());
    if (inside && !tr.inRoom) {
        tr.hasEntry = true;
        tr.entry = feet;
        tr.hasGround = false;
        tr.cloud = 0;
    }
    tr.inRoom = inside;
    if (inside && free && p.grounded() && p.vel.y >= 0.0f && feet.y <= box.y - 8.0f && feet.x >= box.x && feet.x <= box.right()) {
        // Her ground really under her feet (not the one she stood on before a pipe or a portal moved her).
        if (const Collider* c = w.physics().get(p.groundCollider());
            c && std::fabs(c->box.y - feet.y) <= 3.0f && p.box.right() > c->box.x && p.box.x < c->box.right()) {
            if (c->dynamic) {
                tr.cloud = c->id;
                tr.cloudX = feet.x - c->box.x;
            } else {
                tr.cloud = 0;
                tr.hasGround = true;
                tr.ground = feet;
            }
        }
    }
    if (!free) return;
    // The band takes her.
    if (box.intersects(p.box)) {
        tr.t = 0.0f;
        tr.from = feet;
        p.holdInVortex(feet, 0.0f, 1.0f);
        w.playSound("sounds/gravity_well.wav", p.center(), 0.9f, 0.8f);
        w.particles().emit("teleport_out", p.center(), 0.8f);
        return;
    }
    // The draft over it: drawn down, the harder the closer (never on the ground, nor in a dash: it drives her).
    const float pull = pullHeight();
    if (pull > 0.0f && !p.grounded() && !p.dashing() && feet.x >= box.x && feet.x <= box.right() && feet.y > box.y - pull && feet.y <= box.y) {
        const float k = 1.0f - (box.y - feet.y) / pull;
        p.vel.y += kPullAccel * k * dt;
    }
}

void BlackHoleEntity::swallowStep(GameWorld& w, Player& p, Track& tr, float dt) {
    tr.t += dt;
    if (!p.alive()) {  // gone some other way meanwhile (the level's end, a team's rule)
        tr.t = -1.0f;
        return;
    }
    const float k = smooth(tr.t / kSwallow);
    const Vec2 heart{std::clamp(tr.from.x, box.x, box.right()), box.center().y + 4.0f};
    const Vec2 at = tr.from + (heart - tr.from) * k;
    if (tr.t < kSwallow) {
        // Turning faster and faster as she shrinks toward its heart.
        p.holdInVortex(at, 720.0f * k * k, 1.0f - 0.92f * k);
        return;
    }
    tr.t = -1.0f;
    p.holdInVortex(at, 0.0f, 0.08f);  // the last step inside it (the hearts are lost here)
    DamageInfo d;
    d.amount = static_cast<float>(std::clamp(obj_.prop<int>("damage", 1), 0, 20));
    d.type = DamageType::Hazard;
    d.source = at;
    d.knockback = 0.0f;
    d.ignoreShield = true;
    d.pastArmour = true;          // what holds a pool holds it: the armour never takes it
    d.pastInvulnerability = true;  // a heart for each fall, even right after another
    if (d.amount > 0.0f) w.damagePlayer(d);
    if (!p.alive()) return;  // the last heart: the usual death
    const int i = w.currentPlayer();
    const Vec2 back = comeBack(w, i);
    p.teleportTo(back);
    p.vel = {};
    p.startRespawnAnimation();
    p.setInvulnerable(p.config().invulnerability);
    w.playSound("sounds/respawn.wav", back, 0.7f);
    w.particles().emit("teleport_in", back + Vec2{0.0f, -11.0f}, 0.8f);
}

void BlackHoleEntity::engulf(GameWorld& w) {
    // The creatures that fall into it (a boss and a flyer fly over it), the shots, the crates (back to their place).
    for (auto& e : w.enemies()) {
        if (!e->alive() || e->def().isBoss || e->def().flying || !box.intersects(e->box)) continue;
        w.particles().emit("teleport_out_enemy", e->center(), 0.7f);
        e->despawn();
    }
    for (Projectile& pr : w.projectiles())
        if (pr.alive && box.contains(pr.pos)) pr.alive = false;
    for (const auto& e : w.entities()) {
        if (e.get() == this || e->removed || !box.intersects(e->box)) continue;
        auto* carry = dynamic_cast<CarryBlockEntity*>(e.get());
        if (carry && carry->carried()) continue;
        if (!carry && !dynamic_cast<PushBlockEntity*>(e.get())) continue;
        w.particles().emit("teleport_out_enemy", e->box.center(), 0.6f);
        e->handleAction(w, "reset", Json::object());
    }
}

// ----------------------------------------------------------------------------- looks

void BlackHoleEntity::render(RenderContext& ctx) {
    const float pull = pullHeight();
    if (ctx.editor) {
        ctx.r.fillWorldRect(box, {120, 60, 220, 70});
        ctx.r.drawWorldRect(box, {190, 120, 255, 200});
        if (pull > 0.0f) ctx.r.drawWorldRect({box.x, box.y - pull, box.w, pull}, {160, 110, 255, 110});
    }
    if (!visible) return;
    auto tex = ctx.res.texture(kSheet);
    const float t = ctx.time;
    // The draft: a faint indigo veil darkening toward the band, and streaks drawn down into it.
    if (pull > 0.0f) {
        constexpr int kBands = 8;
        for (int b = 0; b < kBands; ++b) {
            const float y0 = box.y - pull + pull * static_cast<float>(b) / kBands;
            const uint8_t a = static_cast<uint8_t>(8 + 7 * b);
            ctx.r.fillWorldRect({box.x, y0, box.w, pull / kBands + 0.5f}, Color{40, 18, 90, a});
        }
        if (tex) {
            const int streaks = std::max(1, static_cast<int>(box.w / 40.0f));
            for (int s = 0; s < streaks; ++s) {
                const float x = box.x + (static_cast<float>(s) + scatter(s, 1)) * box.w / static_cast<float>(streaks);
                const float ph = frac(t * (0.55f + 0.35f * scatter(s, 2)) + scatter(s, 3));
                const float y = box.y - pull - 24.0f + (pull + 24.0f) * ph * ph;
                const float fade = std::sin(ph * 3.1415927f);
                ctx.r.drawWorldTexture(*tex, &kStreak, {x - 2.5f, y, 5.0f, 28.0f}, Color{180, 140, 255, static_cast<uint8_t>(160 * fade)},
                                       BlendMode::Additive);
            }
        }
    }
    if (!tex) {
        ctx.r.fillWorldRect(box, {26, 10, 52, 235});
        return;
    }
    // The band: its whirl tiled along the whole width, scaled to its height.
    const int frame = static_cast<int>(t * 10.0f) % kBandFrames;
    const float scale = box.h / kBandH, tileW = kBandW * scale;
    for (float x = box.x; x < box.right() - 0.01f; x += tileW) {
        const float wdt = std::min(tileW, box.right() - x);
        const Rect src{kBandW * static_cast<float>(frame), 0.0f, kBandW * (wdt / tileW), kBandH};
        ctx.r.drawWorldTexture(*tex, &src, {x, box.y, wdt, box.h}, Color::white());
    }
    // Its eyes, along the band: a spiral turning over a deep heart, each its own way round.
    const int eyes = std::max(1, static_cast<int>(std::round(box.w / 176.0f)));
    const float side = std::min(box.h * 2.2f, box.w / static_cast<float>(eyes));
    for (int k = 0; k < eyes; ++k) {
        const Vec2 c{box.x + box.w * (static_cast<float>(k) + 0.5f) / static_cast<float>(eyes), box.center().y};
        const float dir = k % 2 == 0 ? 1.0f : -1.0f;
        const Rect dst = Rect::fromCenter(c, {side, side * 0.5f});
        ctx.r.drawWorldGlow(c, side * 0.55f, Color{120, 50, 230, 90});
        ctx.r.drawWorldTexture(*tex, &kHeart, dst, Color::white());
        const Vec2 pivot{side * 0.5f, side * 0.25f};
        ctx.r.drawWorldTexture(*tex, &kSpiral, dst, Color{255, 255, 255, 230}, BlendMode::Additive, false, dir * t * 70.0f, &pivot);
        ctx.lights.add(c, side * 0.9f, Color{150, 80, 255, 255});
    }
    // Star dust drawn in: each mote turns toward the nearest eye as it falls, then is gone.
    const int motes = std::max(4, static_cast<int>(box.w / 20.0f));
    const float reach = std::max(box.h * 1.5f, pull * 0.8f);
    for (int m = 0; m < motes; ++m) {
        const int eye = std::min(eyes - 1, static_cast<int>(scatter(m, 4) * static_cast<float>(eyes)));
        const Vec2 c{box.x + box.w * (static_cast<float>(eye) + 0.5f) / static_cast<float>(eyes), box.center().y};
        const float ph = frac(t * (0.25f + 0.2f * scatter(m, 5)) + scatter(m, 6));
        const float r = (1.0f - ph) * (side * 0.45f + reach * scatter(m, 7));
        const float a = scatter(m, 8) * 6.2831853f + ph * 5.0f * (eye % 2 == 0 ? 1.0f : -1.0f);
        Vec2 p{c.x + dmath::cos(a) * r * 1.6f, c.y + dmath::sin(a) * r * 0.45f - (1.0f - ph) * reach * 0.35f};
        p.x = std::clamp(p.x, box.x + 2.0f, box.right() - 2.0f);
        const float fade = std::min(1.0f, ph * 4.0f) * (1.0f - ph * ph);
        const float sz = 3.0f + 3.0f * (1.0f - ph);
        const Rect src = mote(m);
        ctx.r.drawWorldTexture(*tex, &src, Rect::fromCenter(p, {sz, sz}), Color{255, 240, 255, static_cast<uint8_t>(230 * fade)},
                               BlendMode::Additive);
    }
}

}  // namespace cosmic
