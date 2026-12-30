// 2.176, lot 3 of the editor's mechanics (Mechanics3.h). Their rules run in fixedUpdate (simulation); their looks
// are display only.

#include "game/gameplay/entities/Mechanics3.h"

#include <algorithm>
#include <cmath>

#include "engine/core/DetMath.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/GameWorld.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/LiquidBody.h"
#include "game/gameplay/entities/Mechanics6.h"
#include "game/outremonde/Formes.h"

namespace cosmic {

namespace {
/// A player standing on top of `b` (on the ground, feet on its top, over it).
bool standsOn(const Player& p, const Rect& b) {
    const float cx = p.box.center().x;
    return p.alive() && p.grounded() && std::abs(p.box.bottom() - b.y) <= 3.0f && p.box.right() > b.x + 1.0f &&
           p.box.x < b.right() - 1.0f && cx > b.x - p.box.w && cx < b.right() + p.box.w;
}

Color keyColor(const std::string& c) {
    if (c == "blue") return {80, 150, 255, 255};
    if (c == "green") return {90, 230, 120, 255};
    if (c == "yellow") return {255, 214, 70, 255};
    return {255, 84, 104, 255};
}

void drawKey(RenderContext& ctx, Vec2 c, Color col, float s) {
    ctx.r.fillWorldCircle({c.x - 4.0f * s, c.y}, 4.0f * s, col);
    ctx.r.fillWorldCircle({c.x - 4.0f * s, c.y}, 1.6f * s, Color{20, 24, 36, 255});
    ctx.r.fillWorldRect({c.x - 1.0f * s, c.y - 1.2f * s, 8.0f * s, 2.4f * s}, col);
    ctx.r.fillWorldRect({c.x + 4.0f * s, c.y, 1.6f * s, 3.0f * s}, col);
    ctx.r.fillWorldRect({c.x + 6.4f * s, c.y, 1.6f * s, 2.2f * s}, col);
    ctx.lights.add(c, 24.0f * s, col);
}
}  // namespace

// ------------------------------------------------------------------ melting ice

void MeltIceEntity::init(GameWorld& w) { collider_ = w.physics().add(box, ColliderKind::Solid, ColliderTag::None, this); }

void MeltIceEntity::fixedUpdate(GameWorld& w, float dt) {
    if (!solid_) {
        gone_ = std::max(0.0f, gone_ - dt);
        if (gone_ > 0.0f || w.playerIn(box)) return;
        solid_ = true;
        melt_ = 0.0f;
        w.physics().setEnabled(collider_, true);
        w.particles().emit("reform", box.center(), std::max(1.0f, box.w / 48.0f));
        return;
    }
    bool on = false;
    w.forEachPlayer([&](Player& p) { on = on || standsOn(p, box); });
    const float melt = std::max(0.1f, obj_.prop<float>("melt", 1.2f));
    melt_ = on ? melt_ + dt : std::max(0.0f, melt_ - dt * 0.5f);  // it freezes back slower than it melts
    if (melt_ < melt) return;
    solid_ = false;
    gone_ = std::max(0.2f, obj_.prop<float>("refreeze", 3.0f));
    w.physics().setEnabled(collider_, false);
    w.playSound("sounds/ice_shatter.wav", box.center(), 0.7f);
    w.particles().emit("ice_burst", box.center(), std::max(1.0f, box.w / 48.0f));
}

void MeltIceEntity::onPlayerRespawn(GameWorld& w) {
    solid_ = true;
    melt_ = gone_ = 0.0f;
    w.physics().setEnabled(collider_, true);
}

void MeltIceEntity::render(RenderContext& ctx) {
    if (!solid_ && !ctx.editor) {
        ctx.r.drawWorldRect(box, Color{170, 230, 255, 70}, 1.0f);  // where it freezes back
        return;
    }
    const float k = std::clamp(melt_ / std::max(0.1f, obj_.prop<float>("melt", 1.2f)), 0.0f, 1.0f);
    const float h = box.h * (1.0f - 0.35f * k);  // it sags as it melts
    const Rect b{box.x, box.bottom() - h, box.w, h};
    mechart::tile(ctx, "ice", 3, b, mechart::seedOf(id()), Color{255, 255, 255, static_cast<uint8_t>(255 - 120 * k)});
    if (k > 0.0f)
        for (float x = b.x + 5.0f; x < b.right(); x += 11.0f)
            ctx.r.fillWorldRect({x, b.bottom(), 2.0f, 3.0f + 6.0f * k}, Color{170, 230, 255, static_cast<uint8_t>(200 * k)});
    ctx.lights.add(b.center(), std::max(b.w, b.h) * 0.6f, Color{150, 215, 245, 255});
}

// ------------------------------------------------------------------ vanishing floor

void VanishFloorEntity::init(GameWorld& w) {
    const int n = std::max(1, static_cast<int>(std::lround(box.w / 16.0f)));
    const float tw = box.w / static_cast<float>(n);
    tiles_.resize(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i)
        tiles_[static_cast<size_t>(i)].collider = w.physics().add({box.x + tw * i, box.y, tw, box.h}, ColliderKind::Solid, ColliderTag::None, this);
}

void VanishFloorEntity::fixedUpdate(GameWorld& w, float dt) {
    const float tw = box.w / static_cast<float>(tiles_.size());
    const float delay = std::max(0.0f, obj_.prop<float>("delay", 0.3f));
    const float respawn = obj_.prop<float>("respawn", 0.0f);
    for (size_t i = 0; i < tiles_.size(); ++i) {
        Tile& t = tiles_[i];
        const Rect r{box.x + tw * static_cast<float>(i), box.y, tw, box.h};
        if (t.gone >= 0.0f) {
            t.gone += dt;
            if (respawn > 0.0f && t.gone >= respawn && !w.playerIn(r)) {
                t.gone = t.touched = -1.0f;
                w.physics().setEnabled(t.collider, true);
            }
            continue;
        }
        bool under = false;
        w.forEachPlayer([&](Player& p) { under = under || standsOn(p, r); });
        if (under) {
            t.under = true;
            t.touched = 0.0f;
            continue;
        }
        if (t.touched < 0.0f) continue;
        t.under = false;
        t.touched += dt;
        if (t.touched < delay) continue;
        t.gone = 0.0f;
        w.physics().setEnabled(t.collider, false);
        w.particles().emit("crumble_debris", r.center(), 0.5f);
    }
}

void VanishFloorEntity::onPlayerRespawn(GameWorld& w) {
    for (Tile& t : tiles_) {
        t = Tile{t.collider};
        w.physics().setEnabled(t.collider, true);
    }
}

int VanishFloorEntity::tilesGone() const {
    return static_cast<int>(std::count_if(tiles_.begin(), tiles_.end(), [](const Tile& t) { return t.gone >= 0.0f; }));
}

void VanishFloorEntity::digest(std::vector<float>& out) const {
    float s = 0.0f;
    for (const Tile& t : tiles_) s += (t.gone >= 0.0f ? 2.0f : 0.0f) + (t.touched >= 0.0f ? 1.0f : 0.0f);
    out.push_back(s);
}

void VanishFloorEntity::render(RenderContext& ctx) {
    const size_t n = std::max<size_t>(1, tiles_.empty() ? static_cast<size_t>(std::lround(box.w / 16.0f)) : tiles_.size());
    const float tw = box.w / static_cast<float>(n);
    const uint32_t seed = mechart::seedOf(id());
    for (size_t i = 0; i < n; ++i) {
        const Rect r{box.x + tw * static_cast<float>(i), box.y, tw, box.h};
        const Tile t = i < tiles_.size() ? tiles_[i] : Tile{};
        if (t.gone >= 0.0f && !ctx.editor) {
            ctx.r.drawWorldRect(r, Color{200, 160, 255, 40}, 1.0f);
            continue;
        }
        // A violet crystal (one of three); it pales and shakes once stepped on.
        const float k = t.touched >= 0.0f ? 1.0f : 0.0f;
        const float shake = k > 0.0f && !t.under ? std::sin(ctx.time * 60.0f + static_cast<float>(i)) * 1.0f : 0.0f;
        const Rect d{r.x + shake, r.y, r.w, r.h};
        mechart::draw(ctx, mechart::variant("vanish", 3, seed + static_cast<uint32_t>(i) * 2654435761U), d,
                      Color::lerp(Color::white(), Color{255, 200, 230, 200}, k));
    }
    ctx.lights.add(box.center(), box.w * 0.4f, Color{180, 120, 255, 255});
}

// ------------------------------------------------------------------ currents

namespace {
Vec2 currentDir(const std::string& d) {
    if (d == "left") return {-1.0f, 0.0f};
    if (d == "up") return {0.0f, -1.0f};
    if (d == "down") return {0.0f, 1.0f};
    return {1.0f, 0.0f};
}
}  // namespace

void CurrentEntity::init(GameWorld& /*w*/) {
    const std::string d = obj_.propStr("dir", "right");
    spin_ = d == "cw" ? 1 : d == "ccw" ? -1 : 0;
    running_ = obj_.prop<bool>("active", true);
    cycle(0.0f);
}

void CurrentEntity::cycle(float t) {
    // A jet (« on » > 0 and « off » > 0): « on » s beating, then « off » s still, the last « warn » s of which bubble.
    const float on = obj_.prop<float>("on", 0.0f), off = obj_.prop<float>("off", 0.0f);
    if (on <= 0.0f || off <= 0.0f) {
        on_ = true, warn_ = 0.0f;
        return;
    }
    const float period = on + off;
    float u = std::fmod(t + obj_.prop<float>("phase", 0.0f) * period, period);
    if (u < 0.0f) u += period;
    on_ = u < on;
    const float warn = std::clamp(obj_.prop<float>("warn", 0.6f), 0.0f, off);
    warn_ = !on_ && warn > 0.0f && u >= period - warn ? (u - (period - warn)) / warn : 0.0f;
}

Vec2 CurrentEntity::pushAt(Vec2 c, float dt) const {
    if (!running_ || !on_) return {};
    const float speed = obj_.prop<float>("speed", 120.0f) * dt;
    if (!spin_) return currentDir(obj_.propStr("dir", "right")) * speed;
    // A whirlpool: round its middle (its ellipse), drawn towards it by « pull » (0: it goes round, 1: straight in).
    const Vec2 m = box.center();
    const float rx = std::max(1.0f, box.w * 0.5f), ry = std::max(1.0f, box.h * 0.5f);
    const Vec2 r = c - m;
    const float e = (r.x * r.x) / (rx * rx) + (r.y * r.y) / (ry * ry);
    if (e > 1.0f) return {};
    const float len = std::sqrt(r.x * r.x + r.y * r.y);
    if (len < 2.0f) return {};
    const Vec2 u{r.x / len, r.y / len};
    const Vec2 t{-u.y * static_cast<float>(spin_), u.x * static_cast<float>(spin_)};  // y down: (−y, x) turns clockwise
    const float pull = std::clamp(obj_.prop<float>("pull", 0.35f), 0.0f, 1.0f);
    Vec2 v = t * (1.0f - pull) + u * -pull;
    const float vl = std::sqrt(v.x * v.x + v.y * v.y);
    if (vl > 0.0f) v = v * (1.0f / vl);
    v = v * speed;
    const float in = -(v.x * u.x + v.y * u.y);  // never past the middle in one step
    if (in > len) v = v * (len / in);
    return v;
}

void CurrentEntity::fixedUpdate(GameWorld& w, float dt) {
    if (w.simulationVersion() < kStrongCurrentsSimulation) {  // the rules of 53 and before: the players only, straight
        if (!obj_.prop<bool>("active", true)) return;
        const Vec2 d = currentDir(obj_.propStr("dir", "right")) * (obj_.prop<float>("speed", 120.0f) * dt);
        w.forEachPlayer([&](Player& p) {
            if (!p.alive() || !p.box.intersects(box)) return;
            w.physics().move(p.box, p.forme() == outremonde::Forme::Poisson ? d * w.formesReglages()[outremonde::Reglage::PoissonCourant] : d, p.moveOptions());
            if (d.y < 0.0f) p.vel.y = std::min(p.vel.y, 0.0f);  // a rising current holds a fall
        });
        return;
    }
    clock_ += dt;
    cycle(clock_);
    if (!running_ || !on_) return;
    w.forEachPlayer([&](Player& p) {
        if (!p.alive() || !p.box.intersects(box)) return;
        Vec2 d = pushAt(p.box.center(), dt) * p.currentShare();  // her mount fights it (EnemyMount::current)
        if (p.forme() == outremonde::Forme::Poisson && !p.mounted()) d = d * w.formesReglages()[outremonde::Reglage::PoissonCourant];
        if (d.x == 0.0f && d.y == 0.0f) return;
        w.physics().move(p.box, d, p.moveOptions());
        if (d.y < 0.0f) p.vel.y = std::min(p.vel.y, 0.0f);  // a rising current holds a fall
    });
    // The creatures (a boss holds its ground; the heavy ones by their knockback resistance; a wild mount by its share).
    for (auto& e : w.enemies()) {
        if (!e->alive() || e->frozen() || e->def().isBoss || !e->box.intersects(box) || !w.zoneAwake(e->zone)) continue;
        float k = 1.0f - std::clamp(e->def().knockbackResist, 0.0f, 1.0f);
        if (e->def().mount) k *= e->def().mount->current;
        if (k <= 0.0f) continue;
        const Vec2 d = pushAt(e->box.center(), dt) * k;
        if (d.x != 0.0f || d.y != 0.0f) e->drift(w, d);
    }
    // The crates no one carries.
    for (LevelEntity* o : w.weights())
        if (auto* c = dynamic_cast<CarryBlockEntity*>(o); c && !c->removed && !c->carried() && c->box.intersects(box)) {
            const Vec2 d = pushAt(c->box.center(), dt);
            if (d.x != 0.0f || d.y != 0.0f) c->drift(w, d);
        }
}

bool CurrentEntity::handleAction(GameWorld& /*w*/, const std::string& action, const Json&) {
    if (action == "activate" || action == "enable" || action == "open") running_ = true;
    else if (action == "disable" || action == "close") running_ = false;
    else if (action == "toggle") running_ = !running_;
    else return false;
    return true;
}

void CurrentEntity::digest(std::vector<float>& out) const {
    if (clock_ <= 0.0f) return;  // the rules of 53 and before: nothing (their digests as before)
    out.push_back(clock_);
    out.push_back(running_ ? 1.0f : 0.0f);
}

bool CurrentEntity::loopReset(GameWorld& /*w*/) {
    clock_ = 0.0f;
    running_ = obj_.prop<bool>("active", true);
    cycle(0.0f);
    return true;
}

void CurrentEntity::update(GameWorld&, float dt) { scroll_ = std::fmod(scroll_ + obj_.prop<float>("speed", 120.0f) * dt, 64.0f); }

void CurrentEntity::render(RenderContext& ctx) {
    const Color c{150, 220, 255, 255};
    const bool live = ctx.editor || (running_ && on_);
    if (spin_) {
        // 2.241: a whirlpool, its texture (tools/assetgen/environment/whirlpools.py): a funnel of water seen from above,
        // drawn turning clockwise (mirrored for « ccw »), wound tight when it sucks in (« pull » 0.5 and more). Its
        // arms turn by a whole arm over the loop's frames: the frame shown follows its « speed » round its middle.
        if (ctx.editor) ctx.r.drawWorldRect(box, c.withAlphaF(0.5f), 1.0f);
        const float alpha = live ? 0.82f : ctx.editor ? 0.4f : 0.16f + 0.55f * warn_;
        if (!live && !ctx.editor && warn_ <= 0.0f) return;
        auto fx = ctx.res.animation("animations/whirlpool.json");
        const bool tight = obj_.prop<float>("pull", 0.35f) >= 0.5f;
        const AnimationClip* clip = fx ? fx->clip(tight ? "whirl_tight" : "whirl_loose") : nullptr;
        if (!clip || !fx->texture) return;
        constexpr float kArmsLoose = 3.0f, kArmsTight = 4.0f;  // whirlpools.py: KINDS « arms »
        const int n = std::max(1, clip->frameCount());
        const float radius = std::max(24.0f, 0.6f * std::min(box.w, box.h) * 0.5f);
        const float turns = ctx.time * obj_.prop<float>("speed", 120.0f) / radius / 6.2831853f;  // turns of its water
        const int f = static_cast<int>(std::floor(turns * (tight ? kArmsTight : kArmsLoose) * static_cast<float>(n))) % n;
        const Rect src = liquidFrame(*fx, *clip, std::max(0, f));
        ctx.r.drawWorldTexture(*fx->texture, &src, box, Color::white().withAlphaF(alpha), BlendMode::Alpha, spin_ < 0);
        if (live) ctx.lights.add(box.center(), std::max(box.w, box.h) * 0.6f, Color{57, 240, 216, 255}.withAlphaF(0.35f));
        return;
    }
    // 2.241: a straight current, its textures (tools/assetgen/environment/current_flow.py), laid tile by tile over its
    // frame: streaks of light and foam carried its way, as fast as its « speed » (each frame moves them 8 px); a jet
    // between two beats: bubbles welling up, more as it comes. Nothing drawn in shapes (CLAUDE.md « Graphismes »).
    if (ctx.editor) ctx.r.drawWorldRect(box, c.withAlphaF(0.5f), 1.0f);
    const std::string dir = obj_.propStr("dir", "right");
    const bool vertical = dir == "up" || dir == "down";
    const char* row = live ? (vertical ? "flow_v" : "flow_h") : "bubbles";
    const float alpha = live ? 1.0f : ctx.editor ? 0.35f : std::clamp(warn_, 0.0f, 1.0f);
    if (alpha <= 0.0f) return;
    auto fx = ctx.res.animation("animations/current_flow.json");
    const AnimationClip* clip = fx ? fx->clip(row) : nullptr;
    if (!clip || !fx->texture) return;
    constexpr float kFlowTile = 64.0f, kFlowStep = 8.0f;  // current_flow.py: T, T / N
    const int n = std::max(1, clip->frameCount());
    const float rate = live ? obj_.prop<float>("speed", 120.0f) : 64.0f;  // bubbles rise at their own pace
    const Rect fr = liquidFrame(*fx, *clip, static_cast<int>(std::floor(ctx.time * rate / kFlowStep)) % n);
    const bool flipX = dir == "left", flipY = dir == "down";
    const Color tint = Color::white().withAlphaF(alpha);
    for (float y = box.y; y < box.bottom() - 0.5f; y += kFlowTile)
        for (float x = box.x; x < box.right() - 0.5f; x += kFlowTile) {
            const float w = std::min(kFlowTile, box.right() - x), h = std::min(kFlowTile, box.bottom() - y);
            const Rect src{fr.x, fr.y, w, h};
            ctx.r.drawWorldTexture(*fx->texture, &src, {x, y, w, h}, tint, BlendMode::Alpha, flipX, 0.0f, nullptr, flipY);
        }
}

// ------------------------------------------------------------------ coloured keys and doors

const std::string& ColorKeyEntity::color() const {
    static const std::string red = "red";
    const auto it = obj_.props.find("color");
    return it != obj_.props.end() && it->is_string() ? it->get_ref<const std::string&>() : red;
}

void ColorKeyEntity::fixedUpdate(GameWorld& w, float dt) {
    t_ += dt;
    if (used_) return;
    if (taken_) {
        w.forEachPlayer([&](Player& p) {
            if (p.alive()) carrier_ = p.box;  // display: the last living player carries it
        });
        return;
    }
    if (!w.playerIn(box)) return;
    taken_ = true;
    w.playSound("sounds/collect_relic.wav", box.center(), 0.8f, 1.2f);
    w.particles().emit("collect_relic", box.center(), 0.8f);
    w.emit(id(), "collect");
}

void ColorKeyEntity::render(RenderContext& ctx) {
    if (used_ && !ctx.editor) return;
    const Color c = keyColor(color());
    if (taken_ && !ctx.editor) {
        drawKey(ctx, {carrier_.center().x, carrier_.y - 14.0f + std::sin(t_ * 4.0f) * 2.0f}, c, 0.8f);
        return;
    }
    drawKey(ctx, {box.center().x, box.center().y + std::sin(t_ * 3.0f) * 3.0f}, c, 1.2f);
}

void KeyDoorEntity::init(GameWorld& w) {
    collider_ = w.physics().add(box, ColliderKind::Solid, ColliderTag::None, this);
    look_ = mechart::lookNear(w, box);
}

void KeyDoorEntity::open(GameWorld& w) {
    open_ = true;
    w.physics().setEnabled(collider_, false);
    w.playSound("sounds/door_open.wav", box.center(), 0.9f);
    w.particles().emit("door_sparks", box.center(), 1.0f);
    w.emit(id(), "open");
}

void KeyDoorEntity::fixedUpdate(GameWorld& w, float dt) {
    if (open_) {
        fade_ = std::min(1.0f, fade_ + dt * 2.0f);
        return;
    }
    if (!w.playerIn(box.expanded(4.0f))) return;
    const std::string want = obj_.propStr("color", "red");
    for (auto& e : w.entities()) {
        auto* k = dynamic_cast<ColorKeyEntity*>(e.get());
        if (!k || !k->held() || k->color() != want) continue;
        k->use();
        open(w);
        return;
    }
}

bool KeyDoorEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action != "open" || open_) return false;
    open(w);
    return true;
}

void KeyDoorEntity::render(RenderContext& ctx) {
    const Color c = keyColor(obj_.propStr("color", "red"));
    if (open_ && fade_ >= 1.0f && !ctx.editor) return;
    const uint8_t a = static_cast<uint8_t>(255 * (1.0f - fade_));
    // 2.181: bars of the planet's metal tinted with the key's colour, a lock plate with its keyhole in the middle.
    Color bars = Color::lerp(mechart::metal(look_), c, 0.5f);
    bars.a = a;
    mechart::gate(ctx, box, mechart::seedOf(id()), bars);
    const Vec2 m = box.center();
    const float g = std::min({14.0f, box.w, box.h});
    ctx.r.fillWorldCircle(m, g * 0.6f, Color{30, 32, 44, a});
    mechart::draw(ctx, "glyph_key", Rect::fromCenter(m, {g * 0.8f, g * 0.8f}), Color{c.r, c.g, c.b, a});
    ctx.lights.add(m, 40.0f, c);
}

// ------------------------------------------------------------------ linked portals

void PortalEntity::init(GameWorld& w) { look_ = mechart::lookNear(w, box); }

void PortalEntity::fixedUpdate(GameWorld& w, float dt) {
    flash_ = std::max(0.0f, flash_ - dt * 2.0f);
    t_ += dt;
    auto* other = dynamic_cast<PortalEntity*>(w.entity(obj_.propStr("link")));
    int i = 0;
    w.forEachPlayer([&](Player& p) {
        const uint32_t bit = 1u << (i++ & 31);
        const bool inside = p.alive() && p.box.intersects(box);
        if (!inside) {
            armed_ |= bit;
            return;
        }
        if (!(armed_ & bit) || !other || other == this) return;
        armed_ &= ~bit;
        other->armed_ &= ~bit;  // out of the other one before it takes them back
        w.particles().emit("teleport_out", p.box.center(), 1.0f);
        p.teleportTo(other->box.bottomCenter());
        w.particles().emit("teleport_in", p.box.center(), 1.0f);
        w.playSound("sounds/portal.wav", other->box.center(), 0.8f);
        flash_ = other->flash_ = 1.0f;
        w.emit(id(), "activate");
    });
}

void PortalEntity::render(RenderContext& ctx) {
    const std::string col = obj_.propStr("color", "violet");
    const Color c = col == "orange" ? Color{255, 160, 60, 255} : col == "cyan" ? Color{57, 240, 216, 255} : Color{190, 110, 255, 255};
    const Vec2 m = box.center();
    const float rx = box.w * 0.5f, ry = box.h * 0.5f;
    // 2.181: a ring of the planet's stone around it, and an oval of rings turning inward.
    mechart::draw(ctx, "portal", Rect::fromCenter(m, {box.w * 1.3f, box.h * 1.3f}), mechart::metal(look_, {210, 205, 220, 255}));
    for (int k = 0; k < 4; ++k) {
        const float f = 1.0f - std::fmod(t_ * 0.6f + k * 0.25f, 1.0f);
        const int seg = 24;
        for (int s = 0; s < seg; ++s) {
            const float a0 = 6.2831853f * s / seg, a1 = 6.2831853f * (s + 1) / seg;
            ctx.r.drawWorldLine({m.x + std::cos(a0) * rx * f, m.y + std::sin(a0) * ry * f},
                                {m.x + std::cos(a1) * rx * f, m.y + std::sin(a1) * ry * f}, c.withAlphaF(0.3f + 0.5f * f), 1.5f);
        }
    }
    ctx.r.fillWorldCircle(m, std::min(rx, ry) * 0.35f, c.withAlphaF(0.5f + 0.4f * flash_));
    ctx.lights.add(m, std::max(rx, ry) * (1.4f + flash_), c);
}

}  // namespace cosmic
