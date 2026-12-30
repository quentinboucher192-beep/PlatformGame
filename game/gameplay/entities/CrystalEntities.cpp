// Simulation 52: the crystals of the Cavernes de cristal (CrystalEntities.h). Their rules run in onPowerHit and
// fixedUpdate (simulation); their looks (render) are display only.

#include "game/gameplay/entities/CrystalEntities.h"

#include <algorithm>
#include <cmath>

#include "engine/core/DetMath.h"
#include "engine/physics/PhysicsWorld.h"
#include "game/gameplay/GameWorld.h"
#include "game/enemies/Enemy.h"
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

void drawPiece(RenderContext& ctx, const Texture& sheet, int row, const Rect& src, const Rect& dst, float phase, Color tint) {
    const int frame = static_cast<int>(ctx.time * kFps + phase) % kFrames;
    const Rect s{kGut + static_cast<float>(frame) * kCell + src.x, kGut + static_cast<float>(row) * kCell + src.y, src.w, src.h};
    ctx.r.drawWorldTexture(sheet, &s, dst, tint);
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
std::vector<std::string> splitIds(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == ',' || c == ';' || c == ' ') {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

/// The row of the stage reached after `taken` of `need` (0: whole, 3: about to go).
int stageOf(int taken, int need) {
    if (taken <= 0) return 0;
    return std::clamp(1 + (taken - 1) * (cristaux::kStages - 1) / std::max(1, need), 1, cristaux::kStages - 1);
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
    if (!sheet_) return;  // a texture or nothing: never a shape drawn in the code (CLAUDE.md)
    cristaux::draw(ctx, *sheet_, cristaux::kRowBlock + stageOf(taken_, need_), box, box.x * 0.011f, tint);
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
    if (!sheet_) return;  // a texture or nothing (CLAUDE.md)
    cristaux::draw(ctx, *sheet_, cristaux::kRowMelt + stageOf(taken_, need_), box, box.x * 0.013f, tint);
    const float heat = static_cast<float>(taken_) / static_cast<float>(std::max(1, need_));
    ctx.lights.add(box.center(), std::max(box.w, box.h) * (0.5f + 0.4f * heat), Color{255, 150, 80, 255}.withAlphaF(0.2f + 0.4f * heat + 0.3f * glow_));
}

// ------------------------------------------------------------------------- regrowing crystal

void CrystalRegrowEntity::init(GameWorld& w) {
    regrow_ = std::clamp(obj_.prop<float>("regrow", 4.0f), 1.0f, 20.0f);
    collider_ = w.physics().add(box, ColliderKind::Solid, ColliderTag::Breakable, this);
    sheet_ = w.resources().texture(cristaux::kSheet);
}

bool CrystalRegrowEntity::blocked(GameWorld& w) {
    bool in = false;
    w.forEachPlayer([&](Player& p) { in = in || p.box.intersects(box); });
    for (const auto& e : w.enemies())
        if (e->alive() && e->box.intersects(box)) in = true;
    return in;
}

void CrystalRegrowEntity::fixedUpdate(GameWorld& w, float dt) {
    if (!broken_) return;
    left_ = std::max(0.0f, left_ - dt);
    if (left_ <= 0.0f && !blocked(w)) grow(w);  // never on a body: it waits until the place is clear
}

bool CrystalRegrowEntity::onPowerHit(GameWorld& w, const std::string& power, const Rect& area) {
    if (broken_ || !CrystalBlockEntity::counts(power) || !area.intersects(box.expanded(2))) return false;
    shatter(w);
    if (w.teamNotice("repousse:" + id())) w.hint("Ce cristal repousse : passe avant qu'il ne se reforme.", 3.0f);
    return true;
}

void CrystalRegrowEntity::shatter(GameWorld& w) {
    if (broken_) return;
    broken_ = true;
    left_ = regrow_;
    w.physics().setEnabled(collider_, false);
    w.particles().emit("crystal_shatter", box.center(), std::max(1.0f, std::max(box.w, box.h) / 48.0f));
    w.playSound("sounds/ice_shatter.wav", box.center(), 0.75f, 1.1f);
    w.hitStop(0.03f);
    w.emit(id(), "break");
}

void CrystalRegrowEntity::grow(GameWorld& w) {
    broken_ = false;
    left_ = 0.0f;
    w.physics().setEnabled(collider_, true);
    w.particles().emit("crystal_shatter", box.center(), 0.4f);
    w.playSound("sounds/ice_shatter.wav", box.center(), 0.45f, 1.6f);
    w.emit(id(), "regrow");
}

bool CrystalRegrowEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action == "break" || action == "open") {
        shatter(w);
        return true;
    }
    if (action == "close" && broken_) {
        left_ = 0.0f;  // as soon as the place is clear
        return true;
    }
    return false;
}

void CrystalRegrowEntity::onPlayerRespawn(GameWorld& w) {
    if (broken_ && !blocked(w)) grow(w);  // a fresh try: whole again
}

void CrystalRegrowEntity::digest(std::vector<float>& out) const {
    out.push_back(broken_ ? 1.0f : 0.0f);
    out.push_back(left_);
}

void CrystalRegrowEntity::render(RenderContext& ctx) {
    const Color green{140, 255, 210, 255};
    if (!sheet_) return;  // a texture or nothing (CLAUDE.md)
    if (!broken_ || ctx.editor) {
        cristaux::draw(ctx, *sheet_, cristaux::kRowRegrow, box, box.x * 0.017f, Color::white());
        ctx.lights.add(box.center(), std::max(box.w, box.h) * 0.6f, green.withAlphaF(0.35f));
        return;
    }
    // Broken: its sprout grows back from the floor; its last second, it blinks.
    const float grown = 1.0f - left_ / std::max(0.01f, regrow_);
    const float h = std::max(4.0f, std::round(box.h * grown / 4.0f) * 4.0f);
    const bool warn = left_ <= kWarn && left_ > 0.0f;
    const float blink = warn ? (std::fmod(ctx.time * 8.0f, 1.0f) < 0.5f ? 1.0f : 0.45f) : 0.55f;
    const Rect sprout{box.x, box.bottom() - h, box.w, h};
    const Color tint{255, 255, 255, static_cast<uint8_t>(255.0f * blink)};
    cristaux::draw(ctx, *sheet_, cristaux::kRowRegrow + 1, sprout, box.x * 0.017f, tint);
    ctx.lights.add({box.center().x, sprout.y}, box.w * (0.8f + 0.6f * grown), green.withAlphaF(0.15f + (warn ? 0.4f : 0.1f)));
}

// ------------------------------------------------------------------------- chiming crystal

bool CrystalChimeEntity::rings(const std::string& power) {
    return CrystalBlockEntity::counts(power) || power == "wave" || power == "boomerang";
}

void CrystalChimeEntity::init(GameWorld& w) {
    group_ = obj_.propStr("group", "a");
    if (group_.empty()) group_ = "a";
    order_ = std::clamp(obj_.prop<int>("order", 1), 1, 9);
    sheet_ = w.resources().texture(cristaux::kSheet);
}

std::vector<CrystalChimeEntity*> CrystalChimeEntity::members(GameWorld& w) {
    std::vector<CrystalChimeEntity*> out;
    for (const auto& e : w.entities())
        if (auto* c = dynamic_cast<CrystalChimeEntity*>(e.get()); c && c->group_ == group_) out.push_back(c);
    return out;
}

void CrystalChimeEntity::fixedUpdate(GameWorld&, float dt) {
    guard_ = std::max(0.0f, guard_ - dt);
    ring_ = std::max(0.0f, ring_ - dt * 1.5f);
}

bool CrystalChimeEntity::onPowerHit(GameWorld& w, const std::string& power, const Rect& area) {
    if (!rings(power) || !area.intersects(box.expanded(2))) return false;
    if (guard_ > 0.0f) return true;  // the same blow, still touching it
    guard_ = CrystalBlockEntity::kGuard;
    ring_ = 1.0f;
    // Its note: higher with its order (a fifth of a tone a step).
    const float pitch = 0.8f + 0.12f * static_cast<float>(order_);
    w.playSound("sounds/prism.wav", box.center(), 0.6f, pitch);
    w.particles().emit("star_motes", box.center(), 0.5f);
    if (solved_ || lit_) return true;
    std::vector<CrystalChimeEntity*> all = members(w);
    int litCount = 0;
    for (auto* c : all) litCount += c->lit_ ? 1 : 0;
    if (order_ != litCount + 1) {  // out of turn: the whole group goes out
        for (auto* c : all) c->lit_ = false;
        w.playSound("sounds/shield_block.wav", box.center(), 0.6f, 0.7f);
        if (w.teamNotice("chant:" + group_))
            w.hint("Des cristaux chantants : frappe-les dans l'ordre de leurs encoches, du plus grave au plus aigu.", 4.0f);
        return true;
    }
    lit_ = true;
    if (litCount + 1 < static_cast<int>(all.size())) return true;
    // The last of them: the group is solved for good; each one opens its targets.
    for (auto* c : all) {
        c->solved_ = true;
        Json params = Json::object();
        params["by"] = c->id();
        for (const std::string& t : splitIds(c->obj_.propStr("targets")))
            if (LevelEntity* e = w.entity(t)) e->handleAction(w, "open", params);
    }
    w.playSound("sounds/eclipse_ring.wav", box.center(), 0.8f);
    w.emit(id(), "solve");
    return true;
}

bool CrystalChimeEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action == "reset" && !solved_) {
        for (auto* c : members(w)) c->lit_ = false;
        return true;
    }
    return false;
}

void CrystalChimeEntity::digest(std::vector<float>& out) const {
    out.push_back(lit_ ? 1.0f : 0.0f);
    out.push_back(solved_ ? 1.0f : 0.0f);
    out.push_back(guard_);
}

void CrystalChimeEntity::render(RenderContext& ctx) {
    const bool on = lit_ || solved_;
    if (!sheet_) return;  // a texture or nothing (CLAUDE.md)
    cristaux::draw(ctx, *sheet_, cristaux::kRowChime + (on ? 1 : 0), box, box.x * 0.019f, Color::white());
    // Its notches: as many cut gems as its order, at its foot (they say when to strike it), from the sheet; in columns
    // side by side when one column would not fit inside it (never past its frame).
    const float d = 6.0f, gap = 1.0f, pad = 4.0f;
    const int perColumn = std::max(1, static_cast<int>((box.h - 2.0f * pad + gap) / (d + gap)));
    const int columns = (order_ + perColumn - 1) / perColumn;
    const float x0 = box.center().x - (static_cast<float>(columns) * (d + gap) - gap) * 0.5f;
    for (int i = 0; i < order_; ++i) {
        const int col = i / perColumn, row = i % perColumn;
        const Rect dst{x0 + static_cast<float>(col) * (d + gap), box.bottom() - pad - d - static_cast<float>(row) * (d + gap), d, d};
        cristaux::drawPiece(ctx, *sheet_, cristaux::kRowNotches, {on ? 8.0f : 0.0f, 0.0f, 8.0f, 8.0f}, dst,
                            box.x * 0.019f + static_cast<float>(i), Color::white());
    }
    const Color glow = on ? Color{255, 220, 140, 255} : Color{150, 160, 255, 255};
    ctx.lights.add(box.center(), std::max(box.w, box.h) * (0.6f + 0.4f * ring_), glow.withAlphaF(0.25f + 0.5f * ring_ + (solved_ ? 0.2f : 0.0f)));
}

}  // namespace cosmic
