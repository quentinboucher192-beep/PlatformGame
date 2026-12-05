// Horlogerie (simulation 23): what the clockwork objects share — their clock, their sheet, carrying the bodies.

#include <algorithm>
#include <cmath>

#include "engine/resources/ResourceManager.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/entities/ClockworkCommon.h"
#include "game/levels/ObjectTypes.h"

namespace cosmic {

std::vector<std::string> clockIds(const std::string& list) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : list) {
        if (c == ',' || c == ' ' || c == ';') {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

std::string clockIdOf(const std::string& entry) {
    const size_t at = entry.find('@');
    return at == std::string::npos ? entry : entry.substr(0, at);
}

bool hourInWindow(const std::string& window, int hour) {
    // « 3-5, 9, 11-1 »: single hours and ranges (a range may wrap past twelve).
    size_t i = 0;
    auto number = [&](int& v) {
        while (i < window.size() && (window[i] == ' ' || window[i] == 'h')) ++i;
        if (i >= window.size() || window[i] < '0' || window[i] > '9') return false;
        v = 0;
        while (i < window.size() && window[i] >= '0' && window[i] <= '9') v = v * 10 + (window[i++] - '0');
        while (i < window.size() && (window[i] == ' ' || window[i] == 'h')) ++i;
        return true;
    };
    auto norm = [](int h) { return ((h - 1) % 12 + 12) % 12 + 1; };
    while (i < window.size()) {
        int a = 0;
        if (!number(a)) {
            ++i;
            continue;
        }
        int b = a;
        if (i < window.size() && window[i] == '-') {
            ++i;
            if (!number(b)) b = a;
        }
        a = norm(a);
        b = norm(b);
        for (int k = 0, h = a; k < 12; ++k, h = h % 12 + 1) {
            if (h == hour) return true;
            if (h == b) break;
        }
        while (i < window.size() && (window[i] == ',' || window[i] == ';')) ++i;
    }
    return false;
}

void ClockworkEntity::init(GameWorld& w) {
    std::string def = "cadran";
    if (const ObjectTypeInfo* t = ObjectTypes::find(type()))
        if (const PropDef* p = t->prop("world"); p && p->def.is_string()) def = p->def.get<std::string>();
    world_ = clockWorldIndex(obj_.propStr("world", def));
    sheetName_ = "sprites/objects/clockwork/" + type() + ".png";
    sheet_ = w.resources().texture(sheetName_);
}

void ClockworkEntity::preview(GameWorld& /*w*/, float t) { clock_ = t; }

void ClockworkEntity::drawCell(RenderContext& ctx, int col, Vec2 cell, const Rect& dst, Color tint, float angleDeg, const Vec2* pivot,
                               bool flip) const {
    if (!sheet_) return;
    clockwork::drawPart(ctx, *sheet_, world_, clockwork::sheetRow(type()), {col * cell.x, 0.0f, cell.x, cell.y}, dst, tint, angleDeg, pivot, flip);
}

bool SurfacePads::owns(uint32_t collider) const {
    if (collider == 0) return false;
    for (uint32_t p : pad)
        if (p == collider) return true;
    return false;
}

void SurfacePads::disableAll(GameWorld& w) {
    for (size_t s = 0; s < pad.size(); ++s) {
        if (pad[s]) w.physics().setEnabled(pad[s], false);
        on[s] = false;
    }
}

namespace clockwork {

void drawPart(RenderContext& ctx, const Texture& sheet, int world, float row, Rect src, const Rect& dst, Color tint, float angleDeg,
              const Vec2* pivot, bool flip) {
    src.y += static_cast<float>(std::clamp(world, 0, kClockWorlds - 1)) * row;
    if (src.bottom() > static_cast<float>(sheet.height()) + 0.01f || src.right() > static_cast<float>(sheet.width()) + 0.01f) return;
    ctx.r.drawWorldTexture(sheet, &src, dst, tint, BlendMode::Alpha, flip, angleDeg, pivot);
}

void carryRiders(GameWorld& w, std::vector<ClockBody>& bodies, uint32_t collider, Vec2 d, bool pushSides) {
    const Collider* c = w.physics().get(collider);
    if (!c || (d.x == 0.0f && d.y == 0.0f)) return;
    for (ClockBody& b : bodies) {
        Rect& box = *b.box;
        if (b.ground == collider && !b.climbing) {
            w.physics().move(box, {d.x, 0.0f}, b.opt);
            box.y += d.y;  // vertical carry is exact (as the moving platforms)
            *b.prevBox = b.prevBox->translated(d);
        } else if (c->enabled && d.y < 0.0f && box.intersects(c->box) && box.bottom() <= c->box.y - d.y + 3.0f) {
            box.y = c->box.y - box.h;  // rising into its feet: lifted onto it
        } else if (pushSides && c->enabled && c->kind == ColliderKind::Solid && d.x != 0.0f && box.intersects(c->box)) {
            const float push = d.x > 0.0f ? c->box.right() - box.x : c->box.x - box.right();
            w.physics().move(box, {push, 0.0f}, b.opt);  // stops at a wall: never through it
        }
    }
    for (auto& en : w.enemies()) {
        if (!w.zoneAwake(en->zone) || en->clockScale <= 0.0f) continue;
        const Rect feet{en->box.x, en->box.bottom() - 1.0f, en->box.w, 3.0f};
        if (feet.intersects(Rect{c->box.x - d.x, c->box.y - d.y - 1.0f, c->box.w, 3.0f})) en->box = en->box.translated(d);
    }
}

void rideSurface(GameWorld& w, std::vector<ClockBody>& bodies, SurfacePads& pads, const std::function<bool(float, float&, float&)>& surfaceAt,
                 const std::function<Vec2(Vec2)>& moveOf, float slideFrom, float dropFrom, float dt) {
    std::array<bool, kClockSlots> seen{};
    for (const ClockBody& b : bodies) seen[static_cast<size_t>(std::clamp(b.slot, 0, kClockSlots - 1))] = true;
    for (size_t s = 0; s < seen.size(); ++s)
        if (!seen[s] && pads.on[s]) {  // a body gone (down, an echo over): its pad goes with it
            w.physics().setEnabled(pads.pad[s], false);
            pads.on[s] = false;
        }
    for (ClockBody& b : bodies) {
        const size_t s = static_cast<size_t>(std::clamp(b.slot, 0, kClockSlots - 1));
        Rect& box = *b.box;
        uint32_t& pad = pads.pad[s];
        auto place = [&](float x, float y) {
            const float half = box.w * 0.5f + 6.0f;
            const Rect r{x - half, y, half * 2.0f, 4.0f};
            if (!pad) pad = w.physics().add(r, ColliderKind::OneWay, ColliderTag::Moving, nullptr, true);
            w.physics().setDynamicBox(pad, r, {});
            w.physics().setEnabled(pad, true);
            pads.padY[s] = y;
            pads.on[s] = true;
        };
        auto release = [&]() {
            if (pad) w.physics().setEnabled(pad, false);
            pads.on[s] = false;
        };
        float y = 0.0f, slope = 0.0f;
        const bool riding = !b.climbing && b.ground != 0 && pads.owns(b.ground) && b.vel->y >= 0.0f;
        if (riding) {
            const Vec2 feet{box.center().x, box.bottom()};
            Vec2 d = moveOf(feet);
            if (surfaceAt(feet.x, y, slope) && std::abs(slope) > slideFrom) {
                // Too steep to stand: she slides down it (faster the steeper it is).
                const float k = std::clamp((std::abs(slope) - slideFrom) / std::max(1.0f, dropFrom - slideFrom), 0.0f, 1.0f);
                d.x += signf(slope) * (90.0f + 220.0f * k) * dt;
            }
            const float x0 = box.x;
            if (pad) w.physics().setEnabled(pad, false);  // her own pad never stops her
            w.physics().move(box, {d.x, 0.0f}, b.opt);
            const float cx = box.center().x;
            if (surfaceAt(cx, y, slope) && std::abs(slope) < dropFrom) {
                const float lift = y - box.bottom();
                if (lift > 0.0f) {
                    // Down with the surface, stopped by the level's ground (she then stands on it: let go).
                    const float y0 = box.y;
                    const MoveResult r = w.physics().move(box, {0.0f, lift}, b.opt);
                    *b.prevBox = b.prevBox->translated({box.x - x0, box.y - y0});
                    if (!r.hitBottom) {
                        place(cx, y);
                        continue;
                    }
                } else {
                    const Rect nb = box.translated({0.0f, lift});
                    if (!w.physics().overlapsSolid(nb, b.opt)) {
                        box = nb;
                        *b.prevBox = b.prevBox->translated({box.x - x0, lift});
                        place(cx, y);
                        continue;
                    }
                }
            }
            release();
            continue;
        }
        const float fx = box.center().x, fy = box.bottom();
        if (!b.climbing && surfaceAt(fx, y, slope) && std::abs(slope) < dropFrom) {
            if (fy <= y + 0.5f) {
                place(fx, y);  // above it: it catches her as she comes down (one-way)
                continue;
            }
            if (pads.on[s] && b.vel->y >= 0.0f && fy - y <= 10.0f && fy <= pads.padY[s] + 12.0f) {
                // It rose past her feet within the step: lifted onto it (never into a solid).
                const Rect nb = box.translated({0.0f, y - fy});
                if (!w.physics().overlapsSolid(nb, b.opt)) {
                    box = nb;
                    *b.prevBox = b.prevBox->translated({0.0f, y - fy});
                    place(fx, y);
                    continue;
                }
            }
        }
        release();
    }
}

void actOn(GameWorld& w, const std::vector<std::string>& targets, const std::string& action, const std::string& source) {
    Json params = Json::object();
    if (!source.empty() && (action == "close" || action == "disable")) params["from"] = source;  // 2.80: a passage waits for the team
    for (const std::string& t : targets)
        if (LevelEntity* e = w.entity(clockIdOf(t))) e->handleAction(w, action, params);
}

void drawDial(RenderContext& ctx, Vec2 c, float r, Color rim, Color lit, float k, float handDeg) {
    ctx.r.fillWorldCircle(c, r, Color{18, 14, 10, 220});
    ctx.r.drawWorldCircle(c, r, rim, 2.0f);
    for (int i = 0; i < 12; ++i) {
        const float a = degToRad(i * 30.0f);
        const Vec2 dir{dmath::sin(a), -dmath::cos(a)};
        const bool on = static_cast<float>(i) < k * 12.0f;
        ctx.r.drawWorldLine(c + dir * (r * 0.72f), c + dir * (r * 0.92f), on ? lit : rim.withAlphaF(0.6f), 1.0f);
    }
    const float a = degToRad(handDeg);
    ctx.r.drawWorldLine(c, c + Vec2{dmath::sin(a), -dmath::cos(a)} * (r * 0.8f), lit, 2.0f);
    ctx.r.fillWorldCircle(c, std::max(1.5f, r * 0.12f), rim);
}

}  // namespace clockwork

}  // namespace cosmic
