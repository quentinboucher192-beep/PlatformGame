// 2.186: pipes and hit blocks (Mechanics8.h). Their rules run in fixedUpdate (simulation); their looks are display
// only.

#include "game/gameplay/entities/Mechanics8.h"

#include <algorithm>
#include <cmath>

#include "engine/rendering/Renderer.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"

namespace cosmic {

namespace {
constexpr const char* kSheet = "sprites/objects/pipes_blocks";
}  // namespace

// ----------------------------------------------------------------------------- pipe

void PipeEntity::init(GameWorld& w) {
    collider_ = w.physics().add(box, ColliderKind::Solid, ColliderTag::None, this);
    look_ = mechart::lookNear(w, box);
}

void PipeEntity::onPlayerRespawn(GameWorld&) {
    for (float& t : trip_) t = -1.0f;
    armed_ = 0;
}

void PipeEntity::fixedUpdate(GameWorld& w, float dt) {
    auto* other = dynamic_cast<PipeEntity*>(w.entity(obj_.propStr("link")));
    if (other == this) other = nullptr;
    // L'Outremonde, grand monde step 5: a couture's pipe leads into another file of the world, its way out is there.
    const std::string fichier = obj_.propStr("fichier");
    const bool couture = !other && !fichier.empty() && !down();
    int i = 0;
    w.forEachPlayer([&](Player& p) {
        const int me = i++;
        if (me >= kMaxRiders) return;
        const unsigned bit = 1u << me;
        if (trip_[me] >= 0.0f) {
            trip_[me] += dt;
            const float t = trip_[me];
            if (!other && couture && me == 0) {
                const float h = p.box.h + 2.0f;
                if (t < kSink) {  // going in
                    p.holdInPipe({box.center().x, box.y + h * (t / kSink)}, box.y, true);
                    return;
                }
                if (t - dt < kSink) w.requestCouture({fichier, obj_.propStr("vers")});  // the scene goes on from here
                if (t < kSink + 1.0f) {  // inside, while the other file opens
                    p.holdInPipe({box.center().x, box.y + h}, box.y, true);
                    return;
                }
                // Still here: the scene refused it (a departure under way, Nova fallen). Back out on its mouth.
            }
            if (!other) {  // its way out is gone: back out on its mouth
                trip_[me] = -1.0f;
                p.teleportTo({box.center().x, box.y});
                return;
            }
            const float h = p.box.h + 2.0f;
            if (t < kSink) {  // going in
                p.holdInPipe({box.center().x, box.y + h * (t / kSink)}, box.y, true);
                return;
            }
            const float k = std::min(1.0f, (t - kSink) / kSink);
            const bool d = other->down();
            const Vec2 feet = d ? Vec2{other->box.center().x, other->box.bottom() + h * k}
                                : Vec2{other->box.center().x, other->box.y + h * (1.0f - k)};
            if (t - dt < kSink) {  // across: no sweep between the two pipes
                p.teleportTo(feet);
                w.playSound("sounds/story_steam.wav", other->box.center(), 0.5f, 1.2f);
                w.particles().emit("dust_run", d ? Vec2{feet.x, other->box.bottom()} : feet, 0.8f);
            }
            if (t < 2.0f * kSink) {  // coming out
                p.holdInPipe(feet, d ? other->box.bottom() : other->box.y, !d);
                return;
            }
            trip_[me] = -1.0f;  // out: hers again (from a ceiling pipe, she falls)
            p.teleportTo(feet);
            p.vel = {};
            return;
        }
        if (p.inPipe() || !p.alive()) {
            armed_ &= ~bit;
            return;
        }
        // Down on its mouth (standing, crouching or sliding onto it), her middle over the opening.
        const bool onMouth = !down() && p.grounded() && p.groundCollider() == collider_ &&
                             std::abs(p.box.center().x - box.center().x) <= box.w * 0.3f;
        if (!p.downHeld()) {  // Down let go: the next press takes her in (not the one she came out of a pipe with)
            armed_ |= bit;
            return;
        }
        if (!onMouth || !(armed_ & bit) || (!other && !(couture && me == 0))) return;
        armed_ &= ~bit;
        trip_[me] = 0.0f;
        p.holdInPipe({box.center().x, box.y}, box.y, true);
        w.playSound("sounds/slide.wav", box.center(), 0.7f, 0.6f);
        w.emit(id(), "activate");
    });
}

void PipeEntity::render(RenderContext& ctx) {
    // Its round metal (tinted toward the place's material): lengths of body from the collar of its mouth.
    // The art is 64 px wide: scaled to its width, the collar and the lengths keep their proportions.
    const Color tint = mechart::metal(look_, {214, 214, 224, 255});
    const bool d = down();
    const float k = box.w / 64.0f, lip = std::min(16.0f * k, box.h), seg = std::max(1.0f, 16.0f * k);
    const float bw = 56.0f * k, bx = box.center().x - bw * 0.5f;
    const float y0 = d ? box.y : box.y + lip, y1 = d ? box.bottom() - lip : box.bottom();
    for (float y = y0; y < y1 - 0.01f; y += seg) {
        const float h = std::min(seg, y1 - y);
        const Rect part{0.0f, 0.0f, 56.0f, h / k};
        mechart::drawSheet(ctx, kSheet, "pipe_body", {bx, y, bw, h}, tint, &part);
    }
    const Rect part{0.0f, 0.0f, 64.0f, lip / k};
    mechart::drawSheet(ctx, kSheet, "pipe_lip", {box.x, d ? box.bottom() - lip : box.y, box.w, lip}, tint, &part, d);
}

// ------------------------------------------------------------------------------ hit block

void HitBlockEntity::init(GameWorld& w) {
    collider_ = w.physics().add(box, ColliderKind::Solid, ColliderTag::Bumpable, this);
    look_ = mechart::lookNear(w, box);
    const std::string c = contents();
    left_ = c == "shards" ? std::max(1, obj_.prop<int>("count", 1)) : brick() ? 0 : 1;
    hidden_ = obj_.prop<bool>("invisible", false);
    if (hidden_) w.physics().setEnabled(collider_, false);
}

bool HitBlockEntity::onPowerHit(GameWorld& w, const std::string& power, const Rect& area) {
    if ((power != "bump" && power != "ground_pound") || broken_ || hidden_ || !area.intersects(box)) return false;
    hit(w);
    return true;
}

void HitBlockEntity::hit(GameWorld& w) {
    if (cool_ > 0.0f) return;
    cool_ = 0.25f;
    bounce_ = 1.0f;
    const std::string c = contents();
    const Vec2 top{box.center().x, box.y - 12.0f};
    if (brick()) {  // broken for good
        broken_ = true;
        w.physics().setEnabled(collider_, false);
        w.particles().emit("crumble_debris", box.center(), std::max(1.0f, box.h / 32.0f));
        w.playSound("sounds/crumble.wav", box.center(), 0.8f, 1.2f);
        w.emit(id(), "break");
        return;
    }
    if (left_ <= 0) {  // spent: a dull knock
        w.playSound("sounds/land.wav", box.center(), 0.5f, 0.7f);
        return;
    }
    --left_;
    Player& p = w.nearestPlayer(box.center());
    if (c == "shards") {  // counted in the level's shards (GameWorld: « count » per block)
        w.stats().shards++;
        w.stats().scoreBonus += 50;
        w.playSound("sounds/collect_shard.wav", top, 0.6f, 1.0f + 0.04f * static_cast<float>(left_));
        w.particles().emit("collect_shard", top, 1.0f);
        p.addEnergy(4.0f);
    } else if (c == "heart") {
        grantHeartContainer(w, p, std::max(1, obj_.prop<int>("hearts", 1)), top);
    } else if (c == "health") {
        p.heal(std::max(1, obj_.prop<int>("amount", 1)));
        w.playSound("sounds/collect_orb.wav", top, 0.8f, 0.9f);
        w.particles().emit("heal", top, 1.0f);
    } else if (c == "vine") {
        w.playSound("sounds/root_burst.wav", top, 0.7f, 1.1f);
    }
    w.emit(id(), "activate");
}

void HitBlockEntity::fixedUpdate(GameWorld& w, float dt) {
    if (hidden_) {
        // 2.221: a head rising into its lower part (at least a quarter of a tile across) makes it appear and strikes it:
        // the player is set back under it, her rise stopped, as against a ceiling.
        w.forEachPlayer([&](Player& p) {
            const float across = std::min(p.box.right(), box.right()) - std::max(p.box.x, box.x);
            if (!hidden_ || !p.alive() || p.vel.y >= 0.0f || across < 4.0f || p.box.y <= box.y + box.h * 0.4f ||
                p.box.y >= box.bottom())
                return;
            hidden_ = false;
            w.physics().setEnabled(collider_, true);
            p.box.y = box.bottom();
            p.vel.y = 0.0f;
            w.particles().emit("checkpoint", box.center(), 0.6f);
            hit(w);
        });
    }
    cool_ = std::max(0.0f, cool_ - dt);
    bounce_ = std::max(0.0f, bounce_ - dt * 5.0f);
    if (left_ == 0 && contents() == "vine")
        vine_ = std::min(vine_ + kVineSpeed * dt, static_cast<float>(std::max(1, obj_.prop<int>("count", 4))) * kTile);
}

void HitBlockEntity::onPlayerStay(GameWorld& w, float) {
    w.player().onLadder = true;  // as a ladder (LadderEntity)
    w.player().ladderRect = vineRect();
}

void HitBlockEntity::render(RenderContext& ctx) {
    if (vine_ > 0.0f) {  // the vine, from its bud down to the block (its tiles, the last one cut)
        const Rect v = vineRect();
        for (float y = v.y + kTile; y < v.bottom() - 0.01f; y += kTile) {
            const Rect part{0.0f, 0.0f, kTile, std::min(kTile, v.bottom() - y)};
            mechart::drawSheet(ctx, kSheet, "vine_seg", {v.x, y, kTile, part.h}, Color::white(), &part);
        }
        const Rect part{0.0f, 0.0f, kTile, std::min(kTile, v.h)};
        mechart::drawSheet(ctx, kSheet, "vine_top", {v.x, v.y, kTile, part.h}, Color::white(), &part);
    }
    if (broken_ && !ctx.editor) return;
    if (hidden_ && !ctx.editor) return;  // 2.221: nothing to see before it is struck
    const uint8_t a = broken_ || hidden_ ? uint8_t(90) : uint8_t(255);
    const Rect b = box.translated({0.0f, -4.0f * std::sin(bounce_ * 3.1415927f)});  // the jolt of a hit
    const uint32_t seed = mechart::seedOf(id());
    if (brick()) {  // bricks: a variant per tile (its 32 px art at half size), in the place's colours
        const Color tint = mechart::metal(look_, {236, 228, 222, a});
        for (float y = b.y; y < b.bottom() - 0.01f; y += kTile)
            for (float x = b.x; x < b.right() - 0.01f; x += kTile) {
                const uint32_t cell = seed + static_cast<uint32_t>(std::lround((x - b.x) / kTile)) * 7U +
                                      static_cast<uint32_t>(std::lround((y - b.y) / kTile)) * 13U;
                const float w = std::min(kTile, b.right() - x), h = std::min(kTile, b.bottom() - y);
                const Rect part{0.0f, 0.0f, w * 2.0f, h * 2.0f};
                mechart::drawSheet(ctx, kSheet, mechart::variant("brick", 3, cell), {x, y, w, h}, tint, &part);
            }
        return;
    }
    const bool full = left_ > 0;
    mechart::drawSheet(ctx, kSheet, full ? "block_rune" : "block_used", b, Color{255, 255, 255, a});
    if (full) ctx.lights.add(b.center(), std::max(b.w, b.h) * 1.4f, {255, 190, 90, 255});
}

}  // namespace cosmic
