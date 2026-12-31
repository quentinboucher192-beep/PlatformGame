#include "ui/online/ClanWidgets.h"

#include <algorithm>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/rendering/Renderer.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

void drawClanEmblem(UIContext& ui, const Rect& r, const clans::Emblem& e) {
    HudArt art(ui.r(), ui.app().resources());
    const float side = std::min(r.w, r.h);
    const Rect tile{r.x + (r.w - side) * 0.5f, r.y + (r.h - side) * 0.5f, side, side};
    const float radius = side * 0.23f;
    // The background: the second colour, darkened; its border: the second colour.
    const Color bg = Color::lerp(Color{8, 11, 24, 255}, e.secondary, 0.28f);
    art.panel(tile, radius, bg);
    art.rim(tile, radius, e.secondary, std::max(1.0f, side * 0.035f));
    const Vec2 c = tile.center();
    const float R = side * 0.31f;
    // A soft glow of the first colour behind the shape.
    ui.r().drawGlow(c, R * 1.5f, e.primary.withAlphaF(0.22f));
    const Color light = Color::lerp(e.primary, Color::white(), 0.35f);
    // The shapes are frames of ui/hud_parts.png drawn from clans::shapeOutline at radius 30 of their 64 px frame.
    const float shapeSide = R * 64.0f / 30.0f;
    if (e.shape == "star") {
        art.sprite("etoile", c, shapeSide, e.primary);
        art.dot(c, R * 0.18f, light);
        return;
    }
    if (e.shape == "orb") {
        art.dot(c, R, e.primary);
        art.dot({c.x - R * 0.3f, c.y - R * 0.3f}, R * 0.32f, light.withAlphaF(0.75f));
        return;
    }
    if (e.shape == "crescent") {
        // A disc cut by a disc of the background colour.
        art.dot(c, R, e.primary);
        art.dot({c.x + R * 0.42f, c.y - R * 0.18f}, R * 0.82f, bg);
        return;
    }
    const char* frame = e.shape == "shield" ? "blason_shield" : e.shape == "diamond" ? "blason_diamond" : e.shape == "hexagon" ? "blason_hexagon" : nullptr;
    if (!frame) {  // a disc
        art.disc(c, R, e.primary);
        art.disc({c.x, c.y - R * 0.04f}, R * 0.5f, light.withAlphaF(0.55f));
        return;
    }
    art.sprite(frame, c, shapeSide, e.primary);
    // A lighter inner copy, smaller: some depth on the flat shapes.
    art.sprite(frame, {c.x, c.y - R * 0.04f}, shapeSide * 0.5f, light.withAlphaF(0.55f));
}

Color clanRoleColor(UIContext& ui, const std::string& role) {
    if (role == "leader") return Color{255, 210, 122, 255};
    if (role == "officer") return Color{201, 179, 255, 255};
    return ui.theme().textDim;
}

}  // namespace cosmic
