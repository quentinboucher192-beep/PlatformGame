#include "game/gameplay/BossBadge.h"

#include <cmath>

#include "engine/rendering/HudArt.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/enemies/EnemyDefinition.h"

namespace cosmic {

namespace BossBadge {

const std::vector<std::string>& icons() {
    static const std::vector<std::string> v = {"portrait", "crown", "skull", "flame", "snowflake", "eye", "star"};
    return v;
}

const std::vector<std::string>& iconLabels() {
    static const std::vector<std::string> v = {"Portrait du boss", "Couronne", "Tête de mort", "Flamme", "Flocon", "Œil", "Étoile"};
    return v;
}

Color color(const EnemyDefinition& d) {
    Color gold{255, 217, 138, 255};
    if (d.barColor.empty()) return gold;
    Color c = Color::fromHex(d.barColor, gold);
    c.a = 255;
    return c;
}

namespace {

/// The badge's frames (ui/hud_parts.png, tools/assetgen/hud_parts.py): its unit, the radius, is 25.86 px of a 64 px frame.
constexpr float kUnit = 30.0f / 1.16f;

/// The frame `clip` of the badge drawn at the size of a badge of radius `s` centred on `c`.
void frame(HudArt& art, const char* clip, Vec2 c, float s, Color col) { art.sprite(clip, c, s * 64.0f / kUnit, col); }

void symbol(HudArt& art, const std::string& icon, Vec2 c, float s, Color col) {
    if (icon == "skull") frame(art, "sym_skull", c, s, col);
    else if (icon == "flame") {
        frame(art, "sym_flame", c, s, col);
        frame(art, "sym_flame_coeur", c, s, Color::lerp(col, Color::white(), 0.6f));
    } else if (icon == "snowflake") frame(art, "sym_snowflake", c, s, col);
    else if (icon == "eye") frame(art, "sym_eye", c, s, col);
    else if (icon == "star") frame(art, "sym_star", c, s, col);
    else frame(art, "sym_crown", c, s, col);
}
}  // namespace

void draw(Renderer& r, ResourceManager& res, const EnemyDefinition& d, Vec2 c, float radius, bool defeated, float time, bool portrait) {
    Color col = defeated ? Color{140, 150, 175, 255} : color(d);
    HudArt art(r, res);
    frame(art, "badge_hex", c, radius, col);
    frame(art, "badge_fond", c, radius, {22, 12, 14, 250});
    if (portrait || d.barIcon == "portrait" || d.barIcon.empty()) {
        r.pushClip(Rect::fromCenter(c, {radius * 1.55f, radius * 1.7f}));
        const bool drawn =
            drawPortrait(r, res, d, Rect::fromCenter(c, {radius * 1.7f, radius * 1.7f}), defeated ? Color{120, 125, 140, 255} : Color::white());
        r.popClip();
        if (!drawn) symbol(art, "crown", c, radius, col);
    } else {
        symbol(art, d.barIcon, c, radius, col);
    }
    (void)time;
    if (defeated) art.line({c.x - radius, c.y + radius * 0.6f}, {c.x + radius, c.y - radius * 0.6f}, radius * 0.16f, Color{255, 77, 109, 230});
}

bool drawPortrait(Renderer& r, ResourceManager& res, const EnemyDefinition& d, const Rect& box, Color tint) {
    if (!d.assetRoot.empty()) res.pushMount(d.assetRoot);  // a creature made online: its files in its own folder
    AnimationSetPtr anim = res.animation(d.animation);
    if (!d.assetRoot.empty()) res.popMount();
    const AnimationClip* clip = anim ? anim->clip("idle") : nullptr;
    if (anim && !clip && !anim->clips.empty()) clip = &anim->clips.begin()->second;
    if (!anim || !anim->texture || !clip) return false;
    Rect src = anim->frameRect(*clip, 0);
    // 2.189: its visible pixels, not the empty frame around them (a lich, a far-off silhouette: a speck otherwise).
    if (const Rect seen = res.visibleBox(*anim, src); !seen.empty()) src = {src.x + seen.x, src.y + seen.y, seen.w, seen.h};
    const float k = std::min(box.w / src.w, box.h / src.h);
    r.drawTexture(*anim->texture, &src, Rect::fromCenter(box.center(), {src.w * k, src.h * k}), tint);
    return true;
}

}  // namespace BossBadge

}  // namespace cosmic
