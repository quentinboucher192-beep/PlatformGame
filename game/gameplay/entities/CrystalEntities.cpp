// Simulation 52: the crystals of the Cavernes de cristal (CrystalEntities.h). Their rules run in onPowerHit and
// fixedUpdate (simulation); their looks (render) are display only.

#include "game/gameplay/entities/CrystalEntities.h"

#include <algorithm>
#include <cmath>

#include "engine/core/DetMath.h"
#include "engine/physics/PhysicsWorld.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/MechanicArt.h"
#include "game/player/Player.h"

namespace cosmic {

namespace cristaux {

namespace {
constexpr float kFrame = 48.0f;  // a frame (logical px), in a cell with a gutter of 2 around it
constexpr float kCell = 52.0f;
constexpr float kGut = 2.0f;
constexpr float kSlice = 16.0f;  // the corners and the tiles of its sides
constexpr int kFrames = 8;
constexpr float kFps = 6.0f;

void spans(float len, std::vector<std::pair<float, float>>& out, std::vector<int>& part) {
    out.clear();
    part.clear();
    const float c = std::min(kSlice, len * 0.5f);
    out.push_back({0.0f, c});
    part.push_back(0);
    for (float x = c; x < len - c - 0.01f; x += kSlice) {
        out.push_back({x, std::min(kSlice, len - c - x)});
        part.push_back(1);
    }
    out.push_back({len - c, c});
    part.push_back(2);
}
}  // namespace

void draw(RenderContext& ctx, const Texture& sheet, int row, const Rect& r, float phase, Color tint) {
    const int frame = static_cast<int>(ctx.time * kFps + phase) % kFrames;
    const float sx = kGut + static_cast<float>(frame) * kCell, sy = kGut + static_cast<float>(row) * kCell;
    std::vector<std::pair<float, float>> cx, cy;
    std::vector<int> px, py;
    spans(r.w, cx, px);
    spans(r.h, cy, py);
    for (size_t j = 0; j < cy.size(); ++j)
        for (size_t i = 0; i < cx.size(); ++i) {
            const float wx = cx[i].second, wy = cy[j].second;
            const float ox = px[i] == 0 ? 0.0f : px[i] == 1 ? kSlice : kFrame - wx;
            const float oy = py[j] == 0 ? 0.0f : py[j] == 1 ? kSlice : kFrame - wy;
            const Rect src{sx + ox, sy + oy, wx, wy};
            ctx.r.drawWorldTexture(sheet, &src, {r.x + cx[i].first, r.y + cy[j].first, wx, wy}, tint);
        }
}

bool inCaverns(GameWorld& w, const Rect& r) {
    const Vec2 c = r.center();
    std::string best;
    float bestD = 1e30f;
    for (const auto& o : w.level().objects) {
        if (o.type != "solid") continue;
        const Rect& b = o.rect;
        const float dx = std::max({b.x - c.x, 0.0f, c.x - b.right()}), dy = std::max({b.y - c.y, 0.0f, c.y - b.bottom()});
        const float d = dx * dx + dy * dy;
        if (d < bestD) bestD = d, best = o.propStr("material", "ruin_stone");
    }
    return best == "crystal_rock";
}

}  // namespace cristaux

namespace {
/// The row of the stage reached after `taken` of `need` (0: whole, 3: about to go).
int stageOf(int taken, int need) {
    if (taken <= 0) return 0;
    return std::clamp(1 + (taken - 1) * (cristaux::kStages - 1) / std::max(1, need), 1, cristaux::kStages - 1);
}

void drawFallback(RenderContext& ctx, const Rect& r, Color c) {
    mechart::Look none;  // its sheet missing: the tint of a crystal, as every mechanic draws it then
    none.tone = c;
    mechart::fillMaterial(ctx, none, r, 0);
}
}  // namespace

// ------------------------------------------------------------------------- resistant crystal

bool CrystalBlockEntity::counts(const std::string& power) {
    return power == "melee" || power == "dash" || power == "mount" || power == "impulse" || power == "ground_pound" ||
           power == "charge_shot";
}

void CrystalBlockEntity::init(GameWorld& w) {
    need_ = std::clamp(obj_.prop<int>("hits", 3), 1, 9);
    collider_ = w.physics().add(box, ColliderKind::Solid, ColliderTag::Breakable, this);
    sheet_ = w.resources().texture(cristaux::kSheet);
}

void CrystalBlockEntity::fixedUpdate(GameWorld&, float dt) {
    guard_ = std::max(0.0f, guard_ - dt);
    flash_ = std::max(0.0f, flash_ - dt * 3.0f);
}

bool CrystalBlockEntity::onPowerHit(GameWorld& w, const std::string& power, const Rect& area) {
    if (broken_ || !counts(power) || !area.intersects(box.expanded(2))) return false;
    if (guard_ > 0.0f) return true;  // the same blow, still touching it
    guard_ = kGuard;
    ++taken_;
    flash_ = 1.0f;
    if (taken_ >= need_) {
        shatter(w);
        return true;
    }
    w.particles().emit("block_sparks", area.center(), 0.8f);
    w.particles().emit("crystal_shatter", area.center(), 0.35f);
    w.playSound("sounds/ice_shatter.wav", box.center(), 0.55f, 1.25f + 0.08f * static_cast<float>(taken_));
    w.hitStop(0.03f);
    if (w.teamNotice("cristal:" + id())) w.hint("Un cristal épais : chaque coup le fend un peu plus.", 3.0f);
    return true;
}

void CrystalBlockEntity::shatter(GameWorld& w) {
    if (broken_) return;
    broken_ = true;
    taken_ = std::max(taken_, need_);
    w.physics().setEnabled(collider_, false);
    w.particles().emit("crystal_shatter", box.center(), std::max(1.0f, std::max(box.w, box.h) / 48.0f));
    w.playSound("sounds/ice_shatter.wav", box.center(), 0.85f, 0.9f);
    w.shake(0.25f);
    w.hitStop(0.05f);
    w.emit(id(), "break");
}

bool CrystalBlockEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action != "break" && action != "open") return false;
    shatter(w);
    return true;
}

void CrystalBlockEntity::digest(std::vector<float>& out) const {
    out.push_back(static_cast<float>(taken_));
    out.push_back(broken_ ? 1.0f : 0.0f);
    out.push_back(guard_);
}

void CrystalBlockEntity::render(RenderContext& ctx) {
    if (broken_ && !ctx.editor) return;
    const Color tint = broken_ ? Color{255, 255, 255, 90} : Color::white();
    if (sheet_)
        cristaux::draw(ctx, *sheet_, cristaux::kRowBlock + stageOf(taken_, need_), box, box.x * 0.011f, tint);
    else
        drawFallback(ctx, box, {120, 200, 230, tint.a});
    ctx.lights.add(box.center(), std::max(box.w, box.h) * (0.6f + 0.3f * flash_), Color{130, 230, 255, 255}.withAlphaF(0.3f + 0.5f * flash_));
}

// ------------------------------------------------------------------------- melting crystal

void CrystalMeltEntity::init(GameWorld& w) {
    need_ = std::clamp(obj_.prop<int>("heat", 3), 1, 9);
    collider_ = w.physics().add(box, ColliderKind::Solid, ColliderTag::Breakable, this);
    sheet_ = w.resources().texture(cristaux::kSheet);
}

void CrystalMeltEntity::fixedUpdate(GameWorld&, float dt) {
    hintCooldown_ = std::max(0.0f, hintCooldown_ - dt);
    glow_ = std::max(0.0f, glow_ - dt * 1.5f);
}

bool CrystalMeltEntity::onPowerHit(GameWorld& w, const std::string& power, const Rect& area) {
    if (melted_ || !area.intersects(box.expanded(2))) return false;
    if (power == "fire") {
        ++taken_;
        glow_ = 1.0f;
        if (taken_ >= need_) {
            melt(w);
            return true;
        }
        w.particles().emit("steam_puff", {area.center().x, box.y}, 1.0f);
        w.playSound("sounds/lava_bubble.wav", box.center(), 0.6f, 1.2f);
        return true;
    }
    if (!CrystalBlockEntity::counts(power) || hintCooldown_ > 0.0f) return false;
    // A blow in vain: it rings, and says once what melts it.
    hintCooldown_ = 0.6f;
    w.particles().emit("block_sparks", area.center(), 0.6f);
    w.playSound("sounds/shield_block.wav", area.center(), 0.55f);
    if (w.teamNotice("fondant:" + id()))
        w.hint("Aucun coup n'entame ce cristal. Le feu le ferait fondre : le crachat d'une monture comme la Scorielle.", 4.0f);
    return true;
}

void CrystalMeltEntity::melt(GameWorld& w) {
    if (melted_) return;
    melted_ = true;
    taken_ = std::max(taken_, need_);
    w.physics().setEnabled(collider_, false);
    w.particles().emit("steam_burst", box.center(), std::max(1.0f, std::max(box.w, box.h) / 40.0f));
    w.playSound("sounds/lava_bubble.wav", box.center(), 0.9f, 0.8f);
    w.emit(id(), "break");
}

bool CrystalMeltEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action != "break" && action != "open") return false;
    melt(w);
    return true;
}

void CrystalMeltEntity::digest(std::vector<float>& out) const {
    out.push_back(static_cast<float>(taken_));
    out.push_back(melted_ ? 1.0f : 0.0f);
    out.push_back(hintCooldown_);
}

void CrystalMeltEntity::render(RenderContext& ctx) {
    if (melted_ && !ctx.editor) return;
    const Color tint = melted_ ? Color{255, 255, 255, 90} : Color::white();
    if (sheet_)
        cristaux::draw(ctx, *sheet_, cristaux::kRowMelt + stageOf(taken_, need_), box, box.x * 0.013f, tint);
    else
        drawFallback(ctx, box, {240, 170, 120, tint.a});
    const float heat = static_cast<float>(taken_) / static_cast<float>(std::max(1, need_));
    ctx.lights.add(box.center(), std::max(box.w, box.h) * (0.5f + 0.4f * heat), Color{255, 150, 80, 255}.withAlphaF(0.2f + 0.4f * heat + 0.3f * glow_));
}

}  // namespace cosmic
