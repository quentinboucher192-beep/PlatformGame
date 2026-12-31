// Les passages cachés: the clue of a camouflaged passage (Camouflage.h).

#include "game/outremonde/Camouflage.h"

#include <algorithm>

#include "engine/rendering/ParticleSystem.h"
#include "game/gameplay/Entity.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/MechanicArt.h"
#include "game/player/Player.h"

namespace cosmic::camo {

namespace {
constexpr float kNear = 360.0f;  // px: farther than this from every player, nothing is shown
}

bool bakedAsRock(const std::string& type) {
    for (const char* t : {"crevice", "soft_earth", "om_battant", "cracked_wall", "om_grille", "om_poussiere"})
        if (type == t) return true;
    return false;
}

bool camouflable(const std::string& type) { return bakedAsRock(type) || type == "om_gouttiere"; }

Hint hintFor(GameWorld& w, const LevelEntity& e) {
    Hint h;
    h.seed = mechart::seedOf(e.id());
    h.wait = 1.5f + static_cast<float>(h.seed % 50U) * 0.1f;  // they do not all breathe at once
    const Rect& b = e.box;
    // Its sides, the ones across first (a passage is mostly gone through sideways).
    const Rect strips[4] = {{b.x - 8.0f, b.y + 2.0f, 6.0f, std::max(1.0f, b.h - 4.0f)},
                            {b.right() + 2.0f, b.y + 2.0f, 6.0f, std::max(1.0f, b.h - 4.0f)},
                            {b.x + 2.0f, b.y - 8.0f, std::max(1.0f, b.w - 4.0f), 6.0f},
                            {b.x + 2.0f, b.bottom() + 2.0f, std::max(1.0f, b.w - 4.0f), 6.0f}};
    const Vec2 out[4] = {{-1.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, -1.0f}, {0.0f, 1.0f}};
    for (int s = 0; s < 4; ++s) {
        bool shut = false, wet = false;
        for (const auto& o : w.level().objects) {
            if (o.id == e.id() || !o.rect.intersects(strips[s])) continue;
            if (o.type == "solid" && o.prop<bool>("collision", true)) shut = true;
            if (o.type == "liquid" && o.rect.contains(strips[s].center())) wet = true;
            // Another passage of a form, camouflaged or not, closes that side too (a passage behind a passage).
            if (o.prop<bool>("camoufle", false)) shut = true;
        }
        if (shut) continue;
        const Rect& r = strips[s];
        h.at[h.sides] = s == 0 ? Vec2{b.x, r.center().y} : s == 1 ? Vec2{b.right(), r.center().y} : s == 2 ? Vec2{r.center().x, b.y} : Vec2{r.center().x, b.bottom()};
        h.dir[h.sides] = out[s];
        h.wet[h.sides] = wet;
        ++h.sides;
    }
    return h;
}

void tick(GameWorld& w, const LevelEntity& e, Hint& h, float dt) {
    if (h.sides == 0 || (h.wait -= dt) > 0.0f) return;
    ++h.count;
    const uint32_t k = h.seed * 2654435761U + h.count * 40503U;
    h.wait = 5.0f + static_cast<float>(k % 41U) * 0.1f;  // 5 to 9 s
    bool seen = false;
    w.forEachPlayer([&](Player& p) { seen = seen || distance(p.box.center(), e.box.center()) < kNear; });
    if (!seen) return;
    const int s = static_cast<int>((k >> 8) % static_cast<uint32_t>(h.sides));
    // Somewhere along that side, a few px out of the rock; a draught that blows outward and a little up (dust) — or
    // bubbles that rise (under water).
    const Vec2 along = h.dir[s].x != 0.0f ? Vec2{0.0f, 1.0f} : Vec2{1.0f, 0.0f};
    const float span = h.dir[s].x != 0.0f ? e.box.h : e.box.w;
    const float off = (static_cast<float>((k >> 12) % 100U) / 100.0f - 0.5f) * std::max(0.0f, span - 8.0f);
    const Vec2 at = h.at[s] + along * off + h.dir[s] * 2.0f;
    if (h.wet[s])
        w.particles().emit("swim_bubbles", at, 0.6f);
    else
        w.particles().emit("secret_draught", at, 1.0f, Vec2{h.dir[s].x, h.dir[s].y - 0.35f});
}

}  // namespace cosmic::camo
