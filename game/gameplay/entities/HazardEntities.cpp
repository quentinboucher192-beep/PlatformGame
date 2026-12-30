// Hazards: spikes, liquids (acid, water, lava), damage / slow zones and lasers.

#include <cstdlib>
#include <algorithm>
#include <cmath>

#include "engine/physics/Collision.h"
#include "engine/resources/ResourceManager.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/AttackFx.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/LiquidBody.h"
#include "game/gameplay/entities/Entities.h"
#include "engine/core/DetMath.h"

namespace cosmic {

namespace {
int quarterTurns(float rotation) {
    int q = static_cast<int>(std::lround(rotation / 90.0f)) % 4;
    return q < 0 ? q + 4 : q;
}
}  // namespace

// ------------------------------------------------------------------- spikes

void SpikesEntity::init(GameWorld& w) {
    tex_ = w.resources().texture("sprites/objects/spikes.png");
    // Forgiving hitbox: only the pointy part hurts.
    int q = quarterTurns(obj_.rotation);
    hitbox_ = box;
    switch (q) {
        case 0: hitbox_ = {box.x + 2, box.y + box.h * 0.45f, box.w - 4, box.h * 0.55f}; break;
        case 1: hitbox_ = {box.x, box.y + 2, box.w * 0.55f, box.h - 4}; break;
        case 2: hitbox_ = {box.x + 2, box.y, box.w - 4, box.h * 0.55f}; break;
        case 3: hitbox_ = {box.x + box.w * 0.45f, box.y + 2, box.w * 0.55f, box.h - 4}; break;
    }
}

void SpikesEntity::onPlayerStay(GameWorld& w, float /*dt*/) {
    if (obj_.prop<bool>("instantKill", false)) {
        if (!w.player().invulnerable()) w.player().kill(w);
        return;
    }
    // Direction the points face: 0 up, 1 right (90°), 2 down, 3 left (270°).
    int q = quarterTurns(obj_.rotation);
    Vec2 out = q == 0 ? Vec2{0, -1} : q == 1 ? Vec2{1, 0} : q == 2 ? Vec2{0, 1} : Vec2{-1, 0};
    DamageInfo d;
    d.amount = static_cast<float>(obj_.prop<int>("damage", 1));
    d.type = DamageType::Hazard;
    d.source = q == 0 || q == 2 ? Vec2{w.player().center().x, box.center().y - out.y * 8.0f} : box.center() - out * 16.0f;
    d.knockback = 120.0f;
    if (w.damagePlayer(d)) {
        // Pop the player out of the spikes, away from their base (never into the wall).
        Vec2 push = q == 0 ? Vec2{0, -260} : q == 2 ? Vec2{0, 120} : Vec2{out.x * 200.0f, -150.0f};
        w.player().vel = push;
    }
}

void SpikesEntity::render(RenderContext& ctx) {
    if (!tex_) return;
    int q = quarterTurns(obj_.rotation);
    bool vertical = q == 1 || q == 3;
    float length = vertical ? box.h : box.w;
    int count = std::max(1, static_cast<int>(std::round(length / 16.0f)));
    for (int i = 0; i < count; ++i) {
        Rect src{static_cast<float>((i * 7 + static_cast<int>(box.x)) % 2) * 16.0f, 0, 16, 16};
        Rect dst;
        if (!vertical)
            dst = {box.x + i * 16.0f, box.bottom() - 16.0f, 16, 16};
        else
            dst = {box.x + (box.w - 16.0f) * 0.5f, box.y + i * 16.0f, 16, 16};
        if (q == 2) dst.y = box.y;
        ctx.r.drawWorldTexture(*tex_, &src, dst, Color::white(), BlendMode::Alpha, false, q * 90.0f);
    }
    ctx.lights.add(box.center(), std::max(box.w, box.h) * 0.6f, {176, 76, 255, 255});
}

// ------------------------------------------------------------------- liquid

void LiquidEntity::init(GameWorld& w) {
    kind_ = obj_.propStr("kind", "acid");
    tex_ = w.resources().texture("sprites/objects/liquid_" + kind_ + ".png");
    // Lot E (2.236): a bubble floating in the air (game/gameplay/LiquidShape.h); a pool as it always was.
    form_ = liquidForm(obj_.propStr("forme", "bassin"));
    shape_ = liquidShape(box, form_, 3.0f);
    swell_ = liquidSwellOf(obj_);  // simulation 48: its waves (none: flat, as before)
    swellClock_ = 0.0f;
}

bool LiquidEntity::overlaps(const Rect& body) const {
    if (bubble()) return shapeIntersects(shape_, body);
    if (!overlapBox().intersects(body)) return false;
    if (!swell_.on()) return true;
    // Simulation 48: under its waves — 5 px under the highest of its surface over the body's width, as a flat pool's.
    const float x0 = std::max(body.x, box.x) - box.x, x1 = std::min(body.right(), box.right()) - box.x;
    return body.bottom() > box.y - swell_.highest(x0, x1, swellClock_) + 5.0f;
}

float LiquidEntity::surfaceAt(float x) const {
    if (bubble()) return shapeTopAt(shape_, x);
    if (!swell_.on()) return box.y;
    return box.y - swell_.lift(std::clamp(x, box.x, box.right()) - box.x, swellClock_);
}

void LiquidEntity::digest(std::vector<float>& out) const {
    if (swell_.on()) out.push_back(swellClock_);  // a flat pool: nothing (its digests as before)
}

bool LiquidEntity::loopReset(GameWorld& /*w*/) {
    if (!swell_.on()) return false;
    swellClock_ = 0.0f;
    return true;
}

bool LiquidEntity::swimmable() const { return kind_ == "water" || kind_ == "icewater"; }

void LiquidEntity::onPlayerEnter(GameWorld& w) {
    // A bubble: the splash where she goes through its membrane (by any side).
    const Vec2 at = bubble() ? w.player().center() : Vec2{w.player().center().x, box.y};
    w.particles().emit(swimmable() ? "splash_water" : "splash_acid", at, 1.0f);
    w.playSound("sounds/land.wav", at, 0.6f, 0.7f);
}

void LiquidEntity::onPlayerStay(GameWorld& w, float /*dt*/) {
    Player& p = w.player();
    // Simulation 50 (game/player/LavaSuit.h): on a creature that floats on lava, she sails it (Player::floatOnLava): the
    // lava never touches her.
    if (kind_ == "lava" && !bubble() && p.ridesLava() && p.alive() && !p.respawning()) {
        const float x = p.center().x, top = surfaceAt(x);
        if (!p.onLava || top < p.lavaTop) {
            p.lavaTop = top;
            p.lavaSlope = (surfaceAt(x + 8.0f) - surfaceAt(x - 8.0f)) / 16.0f;
        }
        p.onLava = true;
        return;
    }
    // Simulation 50 (game/player/LavaSuit.h): in the lava suit, with some reserve left, she swims in the lava as in water.
    const bool suited = kind_ == "lava" && p.swimsInLava() && p.alive() && !p.respawning();
    if (suited) p.inLava = true;
    if (swimmable() || suited) {
        const float top = surfaceAt(p.center().x);  // a bubble: its outline above her
        // Lot E: the top of a bubble (its upper arc, not its sides): Jump there leaps out of it (Player::tryJump).
        if (!p.inWater || top < p.waterTop) p.waterLeap = bubble() && top < shape_.core().y - shape_.ry * 0.5f;
        p.waterTop = p.inWater ? std::min(p.waterTop, top) : top;  // 2.168: the highest surface (a swimming creature)
        p.inWater = true;
        return;
    }
    if (p.alive() && !p.respawning()) {
        w.particles().emit(kind_ == "lava" ? "lava_burn" : "acid_dissolve", p.center(), 1.0f);
        p.kill(w);
    }
}

void LiquidEntity::fixedUpdate(GameWorld& w, float dt) {
    if (swell_.on()) swellClock_ += dt;  // simulation 48: its waves run on its zone's clock
    // Enemies (walkers) die in deadly liquids.
    if (!swimmable()) {
        for (auto& e : w.enemies())
            if (e->alive() && !e->flies() && overlaps(e->box)) {
                // Simulation 50: a creature that floats on lava (EnemyMount::lava) floats there, never burnt.
                if (kind_ == "lava" && !bubble() && e->def().mount && e->def().mount->lava) {
                    const float top = surfaceAt(e->center().x) + kLavaFloatSink;
                    if (e->box.bottom() > top) {
                        e->box.y = std::max(top - e->box.h, e->box.y - kLavaFloatMaxRise * dt);
                        e->vel.y = std::min(e->vel.y, 0.0f);
                    }
                    continue;
                }
                e->kill(w);  // 2.107: a flyer's egg too
            }
    }
    if (bubble()) return;  // a bubble: its beads rise in its own texture (LiquidBubble.cpp)
    bubbleTimer_ -= dt;
    if (bubbleTimer_ <= 0.0f) {
        Rect vis = w.camera().visibleArea(1920, 1080).expanded(64);
        float x0 = std::max(box.x + 4, vis.x), x1 = std::min(box.right() - 4, vis.right());
        bubbleTimer_ = std::max(0.08f, 1.2f / std::max(1.0f, (x1 - x0) / 64.0f));
        if (x1 <= x0) return;
        float x = w.fxRng().range(x0, x1);
        const char* fx = kind_ == "acid" ? "acid_bubbles" : kind_ == "lava" ? "lava_bubbles" : "bubbles";
        w.particles().emit(fx, {x, surfaceAt(x) + 4}, 1.0f);
    }
}

void LiquidEntity::render(RenderContext& ctx) {
    if (bubble()) {
        drawLiquidBubble(ctx, liquidShape(box, form_), kind_, ctx.time, obj_.prop<float>("waveHeight", 1.0f));
        return;
    }
    if (!tex_) return;
    if (swell_.on()) {  // simulation 48: its waves, drawn from the very surface that hurts
        drawSwellPool(ctx, box, kind_, *tex_, swell_, swellClock_, ctx.time);
        return;
    }
    float amp = obj_.prop<float>("waveHeight", 1.0f);
    int frame = static_cast<int>(ctx.time * 8.0f) % 8;
    BlendMode bm = BlendMode::Alpha;
    const Rect vis = ctx.r.view().visibleWorld().expanded(32);
    float startX = box.x + std::max(0.0f, std::floor((vis.x - box.x) / 16.0f) * 16.0f);
    float endX = std::min(box.right(), vis.right());
    float endY = std::min(box.bottom(), vis.bottom() + 16.0f);
    for (float x = startX; x < endX - 0.5f; x += 16.0f) {
        float w = std::min(16.0f, box.right() - x);
        float bob = dmath::sin(ctx.time * 2.0f + x * 0.05f) * amp;
        Rect src{static_cast<float>(frame) * 16.0f, 0, w, 16};
        ctx.r.drawWorldTexture(*tex_, &src, {x, box.y + bob - 2, w, 16}, Color::white(), bm);
        // 2.242 (the rooms drowned in lava): from the first row in view, not from a surface far above it.
        const float y0 = box.y + 14 + bob;
        for (float y = y0 + std::max(0.0f, std::floor((vis.y - y0) / 16.0f) * 16.0f); y < endY - 0.5f; y += 16.0f) {
            float h = std::min(16.0f, box.bottom() - y);
            Rect bsrc{static_cast<float>((frame + static_cast<int>(x / 16)) % 8) * 16.0f, 16, w, h};
            ctx.r.drawWorldTexture(*tex_, &bsrc, {x, y, w, h}, Color::white(), bm);
        }
    }
    Color glow = kind_ == "acid"       ? Color{157, 255, 58, 255}
                 : kind_ == "lava"     ? Color{255, 120, 40, 255}
                 : kind_ == "icewater" ? Color{95, 176, 255, 255}
                                       : Color{31, 120, 140, 255};
    for (float x = std::floor(startX / 96.0f) * 96.0f + 40.0f; x < endX + 96.0f; x += 96.0f)
        if (x > box.x && x < box.right()) ctx.lights.add({x, box.y}, 110.0f, glow);
    // 2.242 (La Forge noyée, rooms drowned in lava): its depths glow too, where they are in view (display only).
    if (kind_ == "lava" && box.h > 96.0f) {
        const float top = std::max(box.y + 96.0f, std::floor((vis.y - box.y) / 160.0f) * 160.0f + box.y + 96.0f);
        for (float y = top; y < endY; y += 160.0f)
            for (float x = std::floor(startX / 160.0f) * 160.0f + 80.0f; x < endX + 160.0f; x += 160.0f)
                if (x > box.x && x < box.right()) ctx.lights.add({x, y}, 150.0f, Color{255, 110, 40, 170});
    }
}

// -------------------------------------------------------------- damage zone

namespace {
/// Raid « L'Horloger », la Forge en Boucle (docs/HORLOGER.md): the lava flow (style « coulee »): the raids' magma (announced,
/// spreading, receding: the same rules as « magma »), but poured along the floor from its crucible (« from »: the wall it
/// comes from, « east » or « west »), its front running out over the floor rather than a pool rising.
bool coulee(const LevelObject& o) { return o.propStr("style", "toxic") == "coulee"; }
}  // namespace

void DamageZoneEntity::init(GameWorld&) {
    // 2.33: a zone may start off (switched on by an event: the plasma of Singularis's arena).
    active = obj_.prop<bool>("active", true);
    shown_ = active ? 1.0f : 0.0f;
    // 2.72: the raids' rising magma (docs/RAIDS.md §15).
    rising_ = obj_.propStr("style", "toxic") == "rising";
    magma_ = obj_.propStr("style", "toxic") == "magma" || coulee(obj_) || rising_;
    level_ = magma_ && active ? 1.0f : 0.0f;
    if (rising_) {
        const std::string dir = obj_.propStr("dir", "up");
        dir_ = dir == "right" ? 1 : (dir == "left" ? 2 : 0);
        // 2.171: it starts at its bottom (« level »: a share of its box) and waits for « enable » unless placed on.
        level_ = std::clamp(obj_.prop<float>("level", 0.0f), 0.0f, 1.0f);
        cpLevel_ = level_;
        // « speeds »: "0:1.6,14:1.08,52:1.12" (from that height up, in tiles above its bottom: that speed).
        const std::string text = obj_.propStr("speeds", "0:1");
        size_t at = 0;
        while (at < text.size()) {
            size_t end = text.find(',', at);
            if (end == std::string::npos) end = text.size();
            const std::string part = text.substr(at, end - at);
            const size_t colon = part.find(':');
            if (colon != std::string::npos) {
                char* stop = nullptr;
                const float h = std::strtof(part.c_str(), &stop);
                const float v = std::strtof(part.c_str() + colon + 1, &stop);
                if (std::isfinite(h) && std::isfinite(v)) speeds_.push_back({h, std::clamp(v, 0.0f, 20.0f)});
            }
            at = end + 1;
        }
        std::sort(speeds_.begin(), speeds_.end());
        if (speeds_.empty()) speeds_.push_back({0.0f, 1.0f});
    }
}

float DamageZoneEntity::riseSpeed() const {
    // The speed of the height its surface has reached (tiles per second, a tile being 16 px).
    const float above = level_ * axisLength() / 16.0f;
    float v = speeds_.front().second;
    for (const auto& [h, s] : speeds_)
        if (above >= h) v = s;
    return v;
}

void DamageZoneEntity::onPlayerRespawn(GameWorld& w) {
    if (!rising_) return;
    // Where the last checkpoint found it, never closer than « margin » tiles under the respawn point; then it holds.
    const float margin = std::max(0.0f, obj_.prop<float>("margin", 10.0f)) * 16.0f;
    const Vec2 at = w.respawnPoint();
    const float room = dir_ == 1 ? at.x - margin - box.x : (dir_ == 2 ? box.right() - at.x - margin : box.bottom() - (at.y + margin));
    const float safe = room / std::max(1.0f, axisLength());
    level_ = std::clamp(std::min(cpLevel_, safe), 0.0f, 1.0f);
    grace_ = std::max(0.0f, obj_.prop<float>("grace", 2.0f));
    hidden_.clear();
}

Rect DamageZoneEntity::magmaBody() const {
    if (coulee(obj_)) {
        // The Forge's lava flow: its front runs along the floor from the wall it comes from.
        const float w = box.w * std::clamp(level_, 0.0f, 1.0f);
        return obj_.propStr("from", "west") == "east" ? Rect{box.right() - w, box.y, w, box.h} : Rect{box.x, box.y, w, box.h};
    }
    if (rising_ && dir_ != 0) {  // 2.176: a wall of lava running sideways
        const float w = box.w * std::clamp(level_, 0.0f, 1.0f);
        return dir_ == 2 ? Rect{box.right() - w, box.y, w, box.h} : Rect{box.x, box.y, w, box.h};
    }
    const float h = box.h * std::clamp(level_, 0.0f, 1.0f);
    // A pool rises from the bottom of its box; a fall (taller than wide) pours from its top. A tower's lava (2.171) rises.
    if (box.w >= box.h || rising_) return {box.x, box.bottom() - h, box.w, h};
    return {box.x, box.y, box.w, h};
}

float DamageZoneEntity::front() const {
    const Rect b = magmaBody();
    return dir_ == 1 ? b.right() : (dir_ == 2 ? b.x : b.y);
}

float DamageZoneEntity::gapTo(const Rect& p) const {
    const float f = front();
    return (dir_ == 1 ? p.x - f : (dir_ == 2 ? f - p.right() : f - p.bottom())) / 16.0f;
}

Rect DamageZoneEntity::overlapBox() const {
    if (!magma_) return box;
    const Rect b = magmaBody();
    return (dir_ != 0 && rising_ ? b.w : b.h) > 0.5f ? b : Rect{box.x, box.bottom() + 1.0f, box.w, 0.0f};  // drained: touches nothing
}

void DamageZoneEntity::onPlayerStay(GameWorld& w, float dt) {
    if (rising_) {  // 2.171: a tower's lava kills at a touch (a « disable » holds it, harmless while off)
        if (level_ > 0.0f && w.player().alive()) w.player().kill(w);
        return;
    }
    if (!active) return;
    if (magma_ && level_ <= 0.02f) return;  // 2.72: nothing has risen yet
    Player& pl = w.player();
    if (obj_.prop<bool>("bounce", false) && pl.alive() && pl.vel.y > -200.0f) {
        // 2.33: it throws Nova back up (plasma: hurt, never stuck in it).
        pl.launch(w, {pl.vel.x * 0.5f, -390.0f}, false);
    }
    tick_ -= dt;
    if (tick_ > 0.0f) return;
    tick_ = obj_.prop<float>("interval", 0.8f);
    if (obj_.prop<bool>("shieldProtects", true) && w.player().shieldActive()) return;
    DamageInfo d;
    d.amount = static_cast<float>(obj_.prop<int>("damage", 1));
    d.type = DamageType::Hazard;
    d.source = box.center();
    d.knockback = 60.0f;
    d.ignoreShield = !obj_.prop<bool>("shieldProtects", true);
    d.pastArmour = true;  // what the armour's sheet says: « La lave et les liquides mortels ignorent l'armure. »
    w.damagePlayer(d);
}

void DamageZoneEntity::fixedUpdate(GameWorld& w, float dt) {
    if (!playerInside) tick_ = 0.0f;
    if (magma_) {
        // 2.72: it rises while on, drains after « disable » (still hurting until it is gone).
        const float rise = std::max(0.1f, obj_.prop<float>("rise", 1.4f)), fall = std::max(0.1f, obj_.prop<float>("fall", 1.2f));
        if (rising_) {
            // 2.171: a checkpoint just taken remembers its level; it rises at the speed of its height, held after a respawn.
            if (w.checkpointId() != cpSeen_) cpSeen_ = w.checkpointId(), cpLevel_ = level_;
            if (grace_ > 0.0f) grace_ = std::max(0.0f, grace_ - dt);
            else if (active) {
                // 2.172: « maxGap » (tiles, 0: none): further under the player than that, it catches up at « catchUp » tiles a second.
                float speed = riseSpeed();
                const float maxGap = obj_.prop<float>("maxGap", 0.0f);
                if (maxGap > 0.0f && w.player().alive()) {
                    const float gap = gapTo(w.player().box);
                    if (gap > maxGap) speed = std::max(speed, std::min(obj_.prop<float>("catchUp", 8.0f), (gap - maxGap) / std::max(dt, 1e-4f)));
                }
                level_ = std::min(1.0f, level_ + speed * 16.0f / std::max(1.0f, axisLength()) * dt);
            }
        } else {
            level_ = active && !draining_ ? std::min(1.0f, level_ + dt / rise) : std::max(0.0f, level_ - dt / fall);
        }
        if (draining_ && level_ <= 0.0f) {
            draining_ = false;
            active = false;
        }
        warnLeft_ = std::max(0.0f, warnLeft_ - dt);
        hidden_.clear();
        const Rect body = magmaBody();
        if (active && body.h > 2.0f) {
            // Every enemy caught in it burns like the players (not a boss, nor one still asleep).
            enemyTick_ -= dt;
            const bool burn = enemyTick_ <= 0.0f;
            if (burn) enemyTick_ = obj_.prop<float>("interval", 0.8f);
            for (auto& e : w.enemies()) {
                if (!e->alive() || !body.intersects(e->box)) continue;
                if (body.y < e->box.y) hidden_.push_back(e->center().x);  // display: under the surface
                if (!burn || e->dormant() || e->def().isBoss || !w.zoneAwake(e->zone)) continue;  // 2.112: nor one whose zone waits
                if (e->summonedBy != 0)  // a boss's creatures (Pyroclast's weak points) are its fight's
                    if (const Enemy* owner = w.findEnemy(e->summonedBy); owner && owner->def().isBoss) continue;
                DamageInfo d;
                d.amount = static_cast<float>(obj_.prop<int>("damage", 1));
                d.type = DamageType::Hazard;
                d.source = {e->center().x, body.bottom()};
                d.knockback = 40.0f;
                e->takeDamage(w, d);
            }
            for (int i = 0; i < w.teamSize(); ++i) {
                const Player& p = w.playerAt(i);
                if (p.alive() && body.intersects(p.box) && body.y < p.box.y) hidden_.push_back(p.center().x);
            }
        } else {
            enemyTick_ = 0.0f;
        }
    }
    shown_ = active ? std::min(1.0f, shown_ + dt / 0.6f) : std::max(0.0f, shown_ - dt / 0.4f);
    if (!active || !obj_.prop<bool>("visible", true)) return;
    fxTimer_ -= dt;
    if (fxTimer_ <= 0.0f) {
        const std::string style = obj_.propStr("style", "toxic");
        bool plasma = style == "plasma";
        bool abyss = style == "abyss";  // 2.53: the dark water of the Kraken's arena
        bool embers = style == "embers";  // 2.56: the embers under the ash of the Phénix's nest
        bool souls = style == "souls";    // 2.57: the souls of the Liche's ossuary
        fxTimer_ = std::max(0.05f, (plasma || abyss || embers || souls ? 1.2f : 2.0f) / std::max(1.0f, box.w * box.h / 2000.0f));
        static const Color kSoul{150, 240, 220, 255};
        w.particles().emit(plasma ? "lava_bubbles" : (abyss ? "bubbles" : (embers || souls ? "embers_rising" : "toxic_mist")),
                           {w.fxRng().range(box.x, box.right()), w.fxRng().range(box.y, box.bottom())}, 1.0f, {}, souls ? &kSoul : nullptr);
    }
}

bool DamageZoneEntity::loopReset(GameWorld& /*w*/) {
    if (magma_) return false;  // the raids' magma keeps its own rules
    active = obj_.prop<bool>("active", true);
    tick_ = 0.0f;
    return true;
}

bool DamageZoneEntity::handleAction(GameWorld& w, const std::string& action, const Json& params) {
    const std::string style = obj_.propStr("style", "toxic");
    if (magma_) {
        // 2.72: the raids' rising magma: announced, rising, draining.
        if (action == "warn") {
            warnLeft_ = std::max(0.5f, jget<float>(params, "seconds", 3.0f));
            w.playSound("sounds/lava_rise.wav", box.center(), 0.45f, 0.7f);
            return true;
        }
        if (action == "enable" || action == "activate" || (action == "toggle" && (!active || draining_))) {
            if (!active || draining_) {
                w.playSound("sounds/lava_rise.wav", box.center(), 0.9f);
                w.shakeAt(box, 0.3f);  // 2.129: the world's (weak in a team, where it is seen)
            }
            active = true;
            draining_ = false;
            warnLeft_ = 0.0f;
            return true;
        }
        if (rising_ && (action == "disable" || action == "toggle")) {  // 2.171: held where it is, never drained
            active = false;
            return true;
        }
        if (action == "disable" || action == "toggle") {
            if (active) draining_ = true;
            return true;
        }
        return false;
    }
    if ((action == "enable" || action == "activate") && !active &&
        (style == "plasma" || style == "abyss" || style == "embers" || style == "souls")) {
        w.playSound("sounds/lava_rise.wav", box.center(), 0.9f);
        w.shakeAt(box, 0.3f);  // 2.129: the world's
    }
    if (action == "enable" || action == "activate") active = true;
    else if (action == "disable") active = false;
    else if (action == "toggle") active = !active;
    else return false;
    return true;
}

void DamageZoneEntity::render(RenderContext& ctx) {
    if (ctx.editor) {
        ctx.r.fillWorldRect(box, {255, 60, 60, 40});
        ctx.r.drawWorldRect(box, {255, 60, 60, 160});
    }
    if (magma_) {
        renderMagma(ctx);
        return;
    }
    if (!obj_.prop<bool>("visible", true) || shown_ <= 0.0f) return;
    if (obj_.propStr("style", "toxic") == "plasma") {
        renderPlasma(ctx);
        return;
    }
    if (obj_.propStr("style", "toxic") == "abyss") {
        renderAbyss(ctx);
        return;
    }
    if (obj_.propStr("style", "toxic") == "embers") {
        renderEmbers(ctx);
        return;
    }
    if (obj_.propStr("style", "toxic") == "souls") {
        renderSouls(ctx);
        return;
    }
    if (obj_.propStr("style", "toxic") == "snow") {
        renderSnow(ctx);
        return;
    }
    if (obj_.prop<bool>("overActors", false) && box.w >= box.h) {
        // A raid's periodic acid (tools/levelgen/raid_asterion.py, the abdomen's reflux): a pool
        // of acid filling its basin wall to wall down to the ground, fading in when switched on.
        drawLiquidZone(ctx, box, "acid", active, shown_);
        return;
    }
    drawToxicMist(ctx, box, shown_);  // 2.128: a mist hanging in it (LiquidZones.cpp)
}

// The magma, the pools and the curtains are drawn in LiquidZones.cpp (2.128).

void DamageZoneEntity::renderSnow(RenderContext& ctx) const {
    // Raid « L'Horloger », the Glacier de Demain's law of time: a slow avalanche of snow (textures only: its crest of powder
    // rolling over its mass, tools/assetgen/environment/horloger_glace_fx.py), fading in when switched on.
    const float a = shown_;
    auto fx = ctx.res.animation("animations/avalanche_lente.json");
    const AnimationClip* surf = fx && fx->texture ? fx->clip("surface") : nullptr;
    const AnimationClip* body = fx && fx->texture ? fx->clip("body") : nullptr;
    if (!surf || !body) return;
    const int frame = static_cast<int>(ctx.time * 4.0f);
    const float fw = static_cast<float>(fx->frameWidth), fh = static_cast<float>(fx->frameHeight);
    const Color tint{255, 255, 255, static_cast<uint8_t>(255 * a)};
    for (float x = box.x; x < box.right(); x += fw) {
        const float wdt = std::min(fw, box.right() - x);
        Rect s = fx->frameRect(*surf, frame % std::max(1, surf->frameCount()));
        s.w = s.w * (wdt / fw);
        ctx.r.drawWorldTexture(*fx->texture, &s, {x, box.y - fh * 0.5f, wdt, fh}, tint);
        for (float y = box.y + fh * 0.5f; y < box.bottom(); y += fh) {
            Rect b = fx->frameRect(*body, (frame + static_cast<int>(x / fw)) % std::max(1, body->frameCount()));
            const float hgt = std::min(fh, box.bottom() - y);
            b.w = b.w * (wdt / fw);
            b.h = b.h * (hgt / fh);
            ctx.r.drawWorldTexture(*fx->texture, &b, {x, y, wdt, hgt}, tint);
        }
    }
    for (float x = box.x + 40.0f; x < box.right(); x += 160.0f)
        ctx.lights.add({x, box.y}, 120.0f, Color{191, 246, 255, static_cast<uint8_t>(200 * a)});
}

// ---------------------------------------------------------------- slow zone

void SlowZoneEntity::onPlayerStay(GameWorld& w, float /*dt*/) {
    w.player().speedMultiplier = std::min(w.player().speedMultiplier, obj_.prop<float>("factor", 0.5f));
}

namespace {
// Cloud look of the slow zones: tint + particle presets per style.
struct CloudStyle {
    Color tint;
    const char* motes;
    const char* puffs;
};
CloudStyle cloudStyle(const std::string& s) {
    if (s == "frost") return {{127, 246, 255, 255}, "frosted", "frost_mist"};
    if (s == "ash") return {{170, 150, 140, 255}, "ash_fall", "ash_cloud"};
    return {{224, 138, 255, 255}, "spores", "spore_cloud"};
}
}  // namespace

void SlowZoneEntity::fixedUpdate(GameWorld& w, float dt) {
    if (!obj_.prop<bool>("visible", true)) return;
    CloudStyle st = cloudStyle(obj_.propStr("style", "spores"));
    float area = std::max(1.0f, box.w * box.h / 3000.0f);
    fxTimer_ -= dt;
    if (fxTimer_ <= 0.0f) {
        fxTimer_ = std::max(0.04f, 0.9f / area);
        w.particles().emit(st.motes, {w.fxRng().range(box.x, box.right()), w.fxRng().range(box.y, box.bottom())}, 1.0f);
        if (w.fxRng().chance(0.85f))
            w.particles().emit(st.puffs, {w.fxRng().range(box.x + 8, box.right() - 8), w.fxRng().range(box.y + 8, box.bottom() - 4)},
                               1.0f);
    }
}

void SlowZoneEntity::render(RenderContext& ctx) {
    if (ctx.editor) ctx.r.drawWorldRect(box, {120, 120, 255, 160});
    if (!obj_.prop<bool>("visible", true)) return;
    CloudStyle st = cloudStyle(obj_.propStr("style", "spores"));
    // Soft, slowly drifting glowing blobs (no hard edge) give the cloud its volume.
    int n = std::clamp(static_cast<int>(box.w * box.h / 1100.0f), 4, 40);
    for (int i = 0; i < n; ++i) {
        float hx = std::fmod(dmath::sin(static_cast<float>(i) * 12.9898f + box.x) * 43758.5453f, 1.0f);
        float hy = std::fmod(dmath::sin(static_cast<float>(i) * 78.233f + box.y) * 12345.678f, 1.0f);
        hx = hx < 0 ? hx + 1.0f : hx;
        hy = hy < 0 ? hy + 1.0f : hy;
        float drift = std::fmod(hx + ctx.time * (0.008f + 0.004f * static_cast<float>(i % 3)), 1.0f);
        Vec2 c{box.x + 10.0f + drift * std::max(0.0f, box.w - 20.0f),
               box.y + 10.0f + hy * std::max(0.0f, box.h - 20.0f) + dmath::sin(ctx.time * 0.7f + static_cast<float>(i)) * 3.0f};
        float r = 18.0f + 16.0f * std::fmod(hx * 7.0f, 1.0f);
        ctx.r.drawWorldGlow(c, r, st.tint.withAlpha(52));
    }
    ctx.lights.add(box.center(), std::max(box.w, box.h) * 0.6f, st.tint.withAlpha(120));
}

// -------------------------------------------------------------------- laser

void LaserEntity::init(GameWorld& w) {
    enabled_ = obj_.prop<bool>("active", true);
    cycle_ = obj_.prop<float>("phase", 0.0f);
    emitter_.load(w.resources(), "animations/laser_emitter.json", "off");
    beam_ = w.resources().texture("sprites/objects/laser_beam.png");
    end_ = origin();
}

Vec2 LaserEntity::origin() const {
    float a = degToRad(obj_.rotation);
    Vec2 dir{dmath::cos(a), dmath::sin(a)};
    return box.center() - dir * (box.w * 0.5f - 8.0f);
}

Rect LaserEntity::reach() const {
    const float a = degToRad(obj_.rotation);
    const Vec2 o = origin();
    const Vec2 far = o + Vec2{dmath::cos(a), dmath::sin(a)} * (box.w - 8.0f);
    return Rect{std::min(o.x, far.x), std::min(o.y, far.y), std::abs(far.x - o.x), std::abs(far.y - o.y)}.expanded(4.0f);
}

void LaserEntity::fixedUpdate(GameWorld& w, float dt) {
    if (closing_.waiting && closing_.ready(w)) enabled_ = true;  // 2.80: the whole team is through
    emitter_.anim.update(dt);
    hitTimer_ = std::max(0.0f, hitTimer_ - dt);
    float onT = obj_.prop<float>("onTime", 1.5f), offT = obj_.prop<float>("offTime", 1.5f);
    float warnT = std::min(obj_.prop<float>("warnTime", 0.6f), offT);
    bool wasOn = on_;
    if (!enabled_) {
        on_ = warning_ = false;
    } else if (offT <= 0.0f) {
        on_ = true;
        warning_ = false;
    } else {
        cycle_ += dt;
        float period = onT + offT;
        float t = std::fmod(cycle_, period);
        on_ = t < onT;
        warning_ = !on_ && t > period - warnT;
    }
    if (on_ != wasOn) {
        emitter_.anim.play(on_ ? "on" : "off", true);
        if (on_) w.playSound("sounds/laser_fire.wav", box.center(), 0.5f);
    }
    if (warning_ && emitter_.anim.current() != "charging") {
        emitter_.anim.play("charging", true);
        w.playSound("sounds/laser_charge.wav", box.center(), 0.35f);
    }
    float a = degToRad(obj_.rotation);
    Vec2 o = origin();
    Vec2 far = o + Vec2{dmath::cos(a), dmath::sin(a)} * (box.w - 8.0f);
    end_ = far;
    if (on_) {
        if (auto t = w.physics().raycast(o + Vec2{dmath::cos(a), dmath::sin(a)} * 9.0f, far)) end_ = o + (far - o) * *t;
        if (hitTimer_ <= 0.0f) {
            bool hurt = false;
            w.forEachPlayer([&](Player& p) {  // 2.62: every player in the beam (alone: the only one)
                if (!p.alive() || !Collision::segmentIntersectsRect(o, end_, p.box.expanded(-1))) return;
                DamageInfo d;
                d.amount = static_cast<float>(obj_.prop<int>("damage", 1));
                d.type = DamageType::Hazard;
                d.source = {p.center().x, p.center().y + 10};
                if (w.damagePlayer(d)) hurt = true;
            });
            if (hurt) hitTimer_ = 0.5f;
        }
        if (static_cast<int>(cycle_ * 30) % 3 == 0) w.particles().emit("laser_sparks", end_, 0.5f);
    }
}

bool LaserEntity::loopReset(GameWorld& /*w*/) {
    enabled_ = obj_.prop<bool>("active", true);
    cycle_ = obj_.prop<float>("phase", 0.0f);
    on_ = warning_ = false;
    hitTimer_ = 0.0f;
    closing_.waiting = false;
    return true;
}

bool LaserEntity::handleAction(GameWorld& w, const std::string& action, const Json& params) {
    if (action == "close") {
        // 2.80 (rules of cooperation 4): a beam that closes a way behind a team waits for the whole team.
        if (enabled_ || closing_.ask(w, reach(), params)) {
            closing_.waiting = false;
            enabled_ = true;
        }
        return true;
    }
    if (action == "enable" || action == "activate") enabled_ = true;
    else if (action == "disable" || action == "open") enabled_ = false;
    else if (action == "toggle") enabled_ = !enabled_;
    else return false;
    closing_.waiting = false;
    return true;
}

bool LaserEntity::firesIn(float seconds) const {
    if (!enabled_) return false;
    const float onT = obj_.prop<float>("onTime", 1.5f), offT = obj_.prop<float>("offTime", 1.5f);
    if (offT <= 0.0f) return true;
    return std::fmod(cycle_ + seconds, onT + offT) < onT;
}

Vec2 LaserEntity::beamTo() const { return end_; }

std::string LaserEntity::debugInfo() const { return enabled_ ? (on_ ? "actif" : "en attente") : "désactivé"; }

void LaserEntity::render(RenderContext& ctx) {
    Vec2 o = origin();
    float ang = obj_.rotation;
    // The emitter sprite rotates around its bottom-centre pivot (8 px below its centre):
    // place that pivot so the sprite centre stays on the beam origin for any rotation.
    float ar = degToRad(ang);
    emitter_.draw(ctx, o + Vec2{-8.0f * dmath::sin(ar), 8.0f * dmath::cos(ar)}, false, Color::white(), ang);
    if (ctx.editor) {
        float a = degToRad(ang);
        ctx.r.drawWorldLine(o, o + Vec2{dmath::cos(a), dmath::sin(a)} * (box.w - 8), {255, 77, 109, 120}, 1.0f);
        return;
    }
    if (warning_) {
        // Its warning: a thin soft line flickering along the beam to come (lot D of the textures).
        float flick = 0.5f + 0.5f * dmath::sin(ctx.time * 40.0f);
        AttackFx(ctx).streak(o, end_, 5.0f, Color{255, 77, 109, static_cast<uint8_t>(80 + 110 * flick)});
    }
    if (on_ && beam_) {
        Vec2 d = end_ - o;
        float len = d.length();
        int frame = static_cast<int>(ctx.time * 16.0f) % 4;
        for (float s = 0; s < len; s += 16.0f) {
            float segLen = std::min(16.0f, len - s);
            Vec2 c = o + d.normalized() * (s + segLen * 0.5f);
            Rect src{frame * 16.0f, 0, segLen, 8};
            ctx.r.drawWorldTexture(*beam_, &src, Rect::fromCenter(c, {segLen, 8}), Color::white(), BlendMode::Additive,
                                   false, ang);
        }
        ctx.lights.add((o + end_) * 0.5f, len * 0.5f + 20.0f, {255, 77, 109, 255});
        ctx.r.drawWorldGlow(end_, 10.0f, {255, 140, 160, 200});
    }
}

}  // namespace cosmic
