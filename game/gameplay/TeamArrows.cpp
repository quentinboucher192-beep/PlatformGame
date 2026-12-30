#include "game/gameplay/TeamArrows.h"

#include <algorithm>
#include <cmath>

#include "engine/rendering/HudArt.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/GameWorld.h"
#include "ui/widgets/UIContext.h"

namespace cosmic::TeamArrows {

std::string label(const std::string& name, bool down, float pixels) {
    std::string t = down ? name + " à terre" : name;
    if (pixels >= 0.0f) t += " · " + std::to_string(static_cast<int>(std::lround(pixels / 16.0f))) + " m";
    return t;
}

std::vector<Mate> gather(GameWorld& w, const WorldView& view, const Rect& screen, int self, const std::vector<std::string>& names,
                         const std::vector<Color>& colors, const Rect* reach) {
    using Presence = GameWorld::Presence;
    std::vector<Mate> out;
    if (!w.coop()) return out;
    // Where the distances are measured from: this computer's player (its soul when down), else the view's centre.
    Vec2 from = view.toWorld({screen.center().x, screen.center().y});
    if (self >= 0 && self < w.teamSize()) {
        const GameWorld::TeamMember& me = w.member(self);
        if (me.presence == Presence::Down) from = me.soul;
        else if (me.presence == Presence::Playing || me.presence == Presence::Aside) from = w.playerAt(self).center();
    }
    for (int i = 0; i < w.teamSize(); ++i) {
        const GameWorld::TeamMember& m = w.member(i);
        Mate mate;
        mate.seat = i;
        Vec2 at;
        if (m.presence == Presence::Down) {
            const Rect soul{m.soul.x - 8.0f, m.soul.y - 28.0f, 16.0f, 28.0f};
            mate.box = view.toScreen(soul);
            mate.down = true;
            at = m.soul;
        } else if (i != self && (m.presence == Presence::Playing || m.presence == Presence::Aside) &&
                   w.playerAt(i).state() != PlayerState::Hidden) {
            mate.box = view.toScreen(w.playerAt(i).box);
            at = w.playerAt(i).center();
        } else {
            continue;
        }
        if (mate.box.intersects(screen)) continue;  // seen: no arrow
        if (reach && !mate.down && !mate.box.intersects(*reach)) continue;  // 2.192: too far (a soul is always shown)
        mate.color = i < static_cast<int>(colors.size()) ? colors[static_cast<size_t>(i)] : Color::white();
        const std::string name =
            i < static_cast<int>(names.size()) && !names[static_cast<size_t>(i)].empty() ? names[static_cast<size_t>(i)] : "Joueur " + std::to_string(i + 1);
        mate.label = label(name, mate.down, (at - from).length());
        out.push_back(std::move(mate));
    }
    return out;
}

void draw(UIContext& ui, ResourceManager& res, EnemyArrows::Layout l, const std::vector<Mate>& mates, float time, std::vector<Rect>* areas) {
    HudArt art(ui.r(), res);
    if (mates.empty()) return;
    auto tex = res.texture(kTexture);
    if (!tex) return;
    const float cell = static_cast<float>(tex->height());
    auto src = [&](Cell c) { return Rect{cell * static_cast<float>(c), 0.0f, cell, cell}; };
    const float fs = 15.0f;  // the label's font (unscaled), smaller down to 70 % for a long name, then shortened
    const float room = ui.s(240);
    const float padX = ui.s(8), padY = ui.s(3);
    for (const Mate& m : mates) {
        if (m.box.intersects(l.screen)) continue;
        // The label measured first: its room beside the arrow (the inner side) is what the layout keeps free.
        const float size = ui.fitFont(m.label, FontFace::Bold, fs, room, 0.7f);
        const std::string text = ui.elide(m.label, FontFace::Bold, size, room);
        const Vec2 sz = ui.text().measure(text, FontFace::Bold, ui.s(size));
        EnemyArrows::Layout one = l;
        one.badgeAlways = true;
        one.badgeSize = {sz.x + padX * 2.0f, std::max(sz.y, ui.s(size)) + padY * 2.0f};
        std::vector<EnemyArrows::Arrow> placed = EnemyArrows::layout(one, {m.box});
        bool withLabel = !placed.empty();
        if (!withLabel) {
            one.badgeAlways = false;  // no room for its label anywhere: the arrow alone
            placed = EnemyArrows::layout(one, {m.box});
        }
        if (placed.empty()) continue;
        const EnemyArrows::Arrow& a = placed.front();
        const float pulse = m.down ? 0.5f + 0.5f * std::sin(time * 5.0f) : 1.0f;
        const Color tint{m.color.r, m.color.g, m.color.b, static_cast<uint8_t>(m.down ? 170 + 85 * pulse : 255)};
        const Rect s0 = src(m.down ? Soul : Ally);
        const Rect box = m.down ? Rect::fromCenter(a.box.center(), {a.box.w * (0.94f + 0.08f * pulse), a.box.h * (0.94f + 0.08f * pulse)}) : a.box;
        ui.r().drawTexture(*tex, &s0, box, tint, BlendMode::Alpha, false, false, a.angle * 57.29578f);
        if (m.down) {
            const Rect s2 = src(Cross);  // upright, untinted, over the well (the cell's centre)
            ui.r().drawTexture(*tex, &s2, box, Color::white(), BlendMode::Alpha, false, false, 0.0f);
        }
        if (withLabel) {
            const Color ink = m.down ? Color{255, 214, 214, 255} : m.color;
            art.panel(a.badge, a.badge.h * 0.5f, Color{7, 11, 26, 220});
            art.rim(a.badge, a.badge.h * 0.5f, m.color.withAlpha(m.down ? static_cast<uint8_t>(120 + 100 * pulse) : 200), std::max(1.0f, ui.s(1.5f)));
            ui.label(text, a.badge.center(), size, ink, Align::Center, FontFace::Bold, VAlign::Middle);
        }
        l.keepOut.push_back(a.area);  // the next teammate's arrow never covers it
        if (areas) areas->push_back(a.area);
    }
}

}  // namespace cosmic::TeamArrows
