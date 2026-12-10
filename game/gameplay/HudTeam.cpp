// 2.62: the HUD of a team (docs/COOP.md): the team panel in place of one player's vitals and
// powers, the names over the players, the souls and their revival. Every text is measured and
// placed after the previous one, fitted (smaller font) or shortened when the room is short:
// nothing overlaps.

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/gameplay/GameWorld.h"
#include "game/gameplay/Hud.h"
#include "game/powers/Powers.h"
#include "saves/Settings.h"
#include "ui/screens/RaidMarkArt.h"
#include "ui/widgets/Glyphs.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {
constexpr const char* kHudIcons = "ui/icons_hud.png";
enum HudIcon { HeartFull = 0, HeartEmpty = 1 };

TextStyle teamStyle(UIContext& ui, float size, Color c, FontFace f, Align a, VAlign v) {
    TextStyle s;
    s.size = ui.s(size);
    s.color = c;
    s.face = f;
    s.align = a;
    s.valign = v;
    s.shadow = true;
    s.shadowOffset = ui.s(1.5f);
    return s;
}

/// « 1,2 s » (French decimal comma).
std::string seconds1(float s) {
    char b[32];
    std::snprintf(b, sizeof b, "%.1f s", static_cast<double>(std::max(0.0f, s)));
    std::string out = b;
    for (char& c : out)
        if (c == '.') c = ',';
    return out;
}

/// Text fitted into `room` pixels: a smaller font first, then shortened with « … ».
struct Fitted {
    std::string text;
    float size = 0.0f;  // unscaled
};
Fitted fitText(UIContext& ui, const std::string& t, FontFace face, float size, float room) {
    Fitted f;
    f.size = ui.fitFont(t, face, size, room, 0.7f);
    f.text = ui.elide(t, face, f.size, room);
    return f;
}
}  // namespace

bool Hud::soloSeatIn(const GameWorld& w) const { return team_.soloSeat >= 0 && team_.soloSeat < w.teamSize() && w.coop(); }

std::string Hud::teamName(int i) const {
    if (i >= 0 && i < static_cast<int>(team_.names.size()) && !team_.names[static_cast<size_t>(i)].empty())
        return team_.names[static_cast<size_t>(i)];
    return "Joueur " + std::to_string(i + 1);
}

Color Hud::teamColor(int i) const {
    static const Color kDefault[3] = {{62, 230, 214, 255}, {255, 122, 184, 255}, {255, 210, 122, 255}};
    if (i >= 0 && i < static_cast<int>(team_.colors.size())) return team_.colors[static_cast<size_t>(i)];
    return kDefault[std::clamp(i, 0, 2)];
}

float Hud::teamPanelHeight(float unit, int players, int notices) {
    return unit * (static_cast<float>(players) * 82.0f + 34.0f + static_cast<float>(notices) * 46.0f);
}

void Hud::drawTeamPanel(UIContext& ui, GameWorld& w, const GameplaySettings& settings) {
    using Presence = GameWorld::Presence;
    Renderer& r = ui.r();
    const float pad = ui.s(12);
    const float W = std::min(ui.s(430), ui.screenW() * 0.36f);
    // One PC: at the top left, in place of the solo vitals and powers. Online and on the local network (this computer's
    // player has the solo HUD itself): the others, at the right under the timer (never over the HUD's other blocks).
    const bool others = soloSeatIn(w);
    float x = ui.s(20), y = ui.s(18);
    if (others) {
        x = ui.screenW() - ui.s(20) - W;
        if (hudVisible(settings, HudElement::Timer)) {
            const Rect t = area(ui, w, HudElement::Timer, place(ui, w, settings, HudElement::Timer));
            if (t.right() > x && t.x < x + W) y = std::max(y, t.bottom() + ui.s(10));
        }
    }
    const float headH = ui.s(26);
    const Color gold{255, 210, 122, 255}, violet{201, 179, 255, 255}, dim{143, 155, 189, 255}, text{232, 238, 252, 255};
    Rect drawn{x, y, W, 0.0f};

    for (int i = 0; i < w.teamSize(); ++i) {
        if (others && i == team_.soloSeat) continue;  // this computer's player: the solo HUD
        const GameWorld::TeamMember& m = w.member(i);
        if (m.presence == Presence::Vacant) continue;
        const Player& p = w.playerAt(i);
        const Color c = teamColor(i);
        // Its state, in words, and the colour of the row's frame.
        std::string state;
        Color stateColor = c, frame{34, 48, 90, 255};
        switch (m.presence) {
            case Presence::Playing:
                if (p.state() == PlayerState::Dead) state = "tombe…";
                else if (p.respawning()) state = "réapparaît";
                else if (p.cursed()) state = "maudit · " + seconds1(p.curseTime());
                else state = "en jeu";
                break;
            case Presence::Aside:  // rules of cooperation 5: a tablet waits for its choice, the others play on
                stateColor = violet;
                frame = violet;
                state = "choisit un pouvoir";
                break;
            case Presence::Down:
                stateColor = gold;
                frame = gold;
                if (!w.canRevive()) state = "à terre";
                else if (m.revive > 0.0f) state = "relevé dans " + seconds1(GameWorld::kReviveSeconds - m.revive);
                else state = "à terre · son âme attend";
                break;
            case Presence::Standby:
                stateColor = violet;
                frame = Color{166, 107, 255, 255};
                state = "déconnecté · " + std::to_string((GameWorld::kStandbyLimitTicks - m.standbyTicks + 119) / 120) + " s";
                break;
            case Presence::Gone:
                stateColor = dim;
                state = "parti";
                break;
            case Presence::Vacant:
                stateColor = dim;
                state = "place libre";
                break;
        }
        // Its hearts, energy and powers: the solo HUD's own pieces (the same icons, bar and boxes), at the scale that
        // fits the row, side by side (measured: never past the row).
        const float x0 = x + pad, right = x + W - pad, inner = right - x0;
        const Vec2 v1 = vitalsSize(ui, p, 1.0f), p1 = powersSize(ui, p, 1.0f, false);
        const float gap = p1.x > 0.0f ? ui.s(10) : 0.0f;
        const float k = std::clamp((inner - gap) / std::max(1.0f, v1.x + p1.x), 0.2f, 0.62f);
        const Vec2 vs = vitalsSize(ui, p, k), ps = powersSize(ui, p, k, false);
        const float bodyH = std::max(vs.y, ps.y);
        const float rowH = headH + bodyH + ui.s(8);
        const Rect row{x, y, W, rowH};
        r.fillRoundedRect(row, ui.s(10), {7, 11, 26, 215});
        r.drawRoundedRect(row, ui.s(10), frame.withAlpha(200), ui.s(1.5f));
        // Line 1: its colour, its name (one PC: « J1 · Lyra »), its state at the right (never over the name).
        const float line1 = y + ui.s(14);
        r.fillCircle({x0 + ui.s(6), line1}, ui.s(6), c);
        const float nameX = x0 + ui.s(18);
        const float room = right - nameX;
        Fitted st = fitText(ui, state, FontFace::Bold, 15, room * 0.55f);
        const float stateW = ui.text().measure(st.text, FontFace::Bold, ui.s(st.size)).x;
        const std::string name = team_.seatTags ? "J" + std::to_string(i + 1) + " · " + teamName(i) : teamName(i);
        Fitted nm = fitText(ui, name, FontFace::Bold, 18, std::max(ui.s(20), room - stateW - ui.s(12)));
        ui.text().draw(nm.text, {nameX, line1}, teamStyle(ui, nm.size, text, FontFace::Bold, Align::Left, VAlign::Middle));
        ui.text().draw(st.text, {right, line1}, teamStyle(ui, st.size, stateColor, FontFace::Bold, Align::Right, VAlign::Middle));
        // Line 2: the solo pieces (dimmed while it is not in play: down, away, gone).
        const bool shown = m.presence == Presence::Playing || m.presence == Presence::Standby || m.presence == Presence::Aside;
        {
            DrawGroup dimmed(r, shown ? 1.0f : 0.45f);
            const float by = y + headH;
            const float sh = i < static_cast<int>(teamHealth_.size()) ? teamHealth_[static_cast<size_t>(i)] : static_cast<float>(p.health);
            const float se = i < static_cast<int>(teamEnergy_.size()) ? teamEnergy_[static_cast<size_t>(i)] : p.energy;
            drawVitalsOf(ui, p, shown ? sh : 0.0f, shown ? se : 0.0f, {x0, by + (bodyH - vs.y) * 0.5f}, k);
            if (ps.x > 0.0f) drawPowersOf(ui, p, {x0 + vs.x + gap, by + (bodyH - ps.y) * 0.5f + ui.s(4) * k}, k, false);
        }
        drawn.h = row.bottom() - drawn.y;
        y = row.bottom() + ui.s(6);
    }

    // The team's revivals, then what waits (standby, gone, the network).
    auto line = [&](const std::string& t, Color c) {
        const float room = W - pad * 2.0f;
        const float fs = ui.fitFont(t, FontFace::Bold, 15, room, 0.8f);
        // Two lines at most: wrapped by the UI, measured to move on.
        const Vec2 used = ui.labelWrapped(t, {x + pad, y + ui.s(6)}, room, fs, c);
        const Rect box{x, y, W, used.y + ui.s(12)};
        r.drawRoundedRect(box, ui.s(8), c.withAlpha(120), ui.s(1.2f));
        drawn.h = box.bottom() - drawn.y;
        y = box.bottom() + ui.s(6);
    };
    const int used = w.revivesUsed();
    if (w.revivesUnlimited())  // 2.75 (raids): no limit while a teammate is in play; the whole group down: eliminated
        line("Réanimations illimitées (" + std::to_string(w.revivalsDone()) +
                 " faites) · tout le groupe à terre : groupe éliminé, mode spectateur",
             gold);
    else
        line("Réanimations de l'équipe : " + std::to_string(used) + (used > 1 ? " utilisées" : " utilisée") + " sur " +
                 std::to_string(GameWorld::kTeamRevives),
             gold);
    for (int i = 0; i < w.teamSize(); ++i) {
        const GameWorld::TeamMember& m = w.member(i);
        if (m.presence == Presence::Standby)
            line(teamName(i) + " est déconnecté : intouchable, il revient près de l'équipe s'il se reconnecte dans " +
                     std::to_string((GameWorld::kStandbyLimitTicks - m.standbyTicks + 119) / 120) + " s.",
                 violet);
        else if (m.presence == Presence::Gone)
            line(teamName(i) + " est parti : l'équipe continue, la tentative sera classée incomplète.", dim);
    }
    if (!team_.waitingFor.empty()) line(team_.waitingFor, text);
    for (const auto& note : team_.deviceNotes) line(note, gold);  // 2.65: no pause for these
    teamPanel_ = drawn;
}

std::optional<Rect> Hud::placeWorldLabel(Rect box, const std::vector<Rect>& taken, const std::vector<Rect>& panels, float screenW, float screenH, float gap,
                                         float top) {
    auto up = [&] {
        for (int guard = 0; guard < 8; ++guard) {
            bool hit = false;
            for (const Rect& o : taken)
                if (o.intersects(box)) {
                    box.y = o.y - box.h - gap;
                    hit = true;
                }
            if (!hit) break;
        }
    };
    up();
    if (box.y < top || box.bottom() > screenH) return std::nullopt;  // out of the screen: not drawn
    if (panels.empty()) return box;
    // Off the HUD: slid beside the panel it meets (toward the side with room, by less than its own width: still over its
    // player), never under one; else not shown.
    for (const Rect& p : panels) {
        if (!p.intersects(box)) continue;
        const float toRight = p.right() + gap - box.x, toLeft = box.right() - (p.x - gap);
        const bool right = p.right() + gap + box.w <= screenW && (toRight <= toLeft || p.x - gap - box.w < 0.0f);
        const float shift = right ? toRight : toLeft;
        if (shift > box.w) return std::nullopt;
        box.x = right ? p.right() + gap : p.x - gap - box.w;
    }
    if (box.x < 0.0f || box.right() > screenW) return std::nullopt;
    for (const Rect& o : panels)
        if (o.intersects(box)) return std::nullopt;
    for (const Rect& o : taken)
        if (o.intersects(box)) return std::nullopt;
    return box;
}

void Hud::drawTeamLabels(UIContext& ui, GameWorld& w, const WorldView& view) {
    using Presence = GameWorld::Presence;
    Renderer& r = ui.r();
    std::vector<Rect> taken;
    if (!teamPanel_.empty()) taken.push_back(teamPanel_);
    // A label centred on `anchor` (its bottom), moved up until it covers no other one.
    auto put = [&](const std::string& t, Vec2 anchor, Color c, float size, bool framed) {
        const float room = ui.s(340);
        Fitted f = fitText(ui, t, FontFace::Bold, size, room);
        const Vec2 sz = ui.text().measure(f.text, FontFace::Bold, ui.s(f.size));
        const float padX = framed ? ui.s(8) : ui.s(3), padY = framed ? ui.s(4) : ui.s(1);
        Rect box{anchor.x - sz.x * 0.5f - padX, anchor.y - sz.y - padY * 2.0f, sz.x + padX * 2.0f, sz.y + padY * 2.0f};
        box.x = std::clamp(box.x, ui.s(4), std::max(ui.s(4), ui.screenW() - box.w - ui.s(4)));
        // The raids' HUD: never under one of its panels nor over a title (beside it, a little, else not shown).
        std::vector<Rect> panels;
        if (raidView_) {
            panels = hintAvoid_;
            panels.insert(panels.end(), titleRects_.begin(), titleRects_.end());
        }
        const std::optional<Rect> placed = placeWorldLabel(box, taken, panels, ui.screenW(), ui.screenH(), ui.s(2), ui.s(2));
        if (!placed) return;
        box = *placed;
        taken.push_back(box);
        // Lot D: its bubble is the capsule of the raids' labels (raid_mark_strips `pill`, `pill_rim`), never a plain shape.
        if (framed) markart::pill(r, w.resources(), box, {7, 11, 26, 215}, c.withAlpha(200));
        ui.text().draw(f.text, {box.center().x, box.center().y}, teamStyle(ui, f.size, c, FontFace::Bold, Align::Center, VAlign::Middle));
    };
    // The nearest ally in play to `at` (who is reviving a soul).
    auto rescuer = [&](Vec2 at) {
        int best = -1;
        float bd = 0.0f;
        for (int j = 0; j < w.teamSize(); ++j) {
            if (w.member(j).presence != Presence::Playing || !w.playerAt(j).alive()) continue;
            const Vec2 d = w.playerAt(j).feet() - at;
            const float d2 = d.x * d.x + d.y * d.y;
            if (best < 0 || d2 < bd) {
                best = j;
                bd = d2;
            }
        }
        return best;
    };
    for (int i = 0; i < w.teamSize(); ++i) {
        const GameWorld::TeamMember& m = w.member(i);
        const Player& p = w.playerAt(i);
        const Color c = teamColor(i);
        if ((m.presence == Presence::Playing || m.presence == Presence::Aside) && p.state() != PlayerState::Hidden) {
            // 2.79: only over a player in view — a name pushed to the border for a player out of it piled up there,
            // under the panels of the HUD (the raids' arrows show where the others are).
            const Vec2 head = view.toScreen({p.center().x, p.box.y - 4.0f});
            if (head.x < 0.0f || head.x > ui.screenW() || head.y < 0.0f || head.y > ui.screenH() + ui.s(40)) continue;
            // Who is who, at a glance: one PC, « J1 · Lyra » over each (all opaque, outlined in their colour); online,
            // « Vous » over this computer's player (opaque) and their name over the others (see-through, outlined).
            const bool me = !team_.seatTags && team_.soloSeat == i;
            const std::string tag = team_.seatTags ? "J" + std::to_string(i + 1) + " · " + teamName(i) : me ? std::string("Vous") : teamName(i);
            if (m.presence == Presence::Aside) {
                // Rules of cooperation 5: set aside by a tablet (frozen, untouchable): the others see it choose.
                put(tag + " · choisit un pouvoir", head, Color{201, 179, 255, 255}, 14, true);
                continue;
            }
            put(tag, head, me ? Color{255, 255, 255, 255} : c, 14, team_.seatTags || me);
        } else if (m.presence == Presence::Down) {
            const Vec2 at = view.toScreen(m.soul + Vec2{0.0f, -34.0f});
            // 2.77: its soul out of view: an arrow of its colour on the border toward it, its name beside.
            const Vec2 s = view.toScreen(m.soul + Vec2{0.0f, -14.0f});
            const float inset = ui.s(34);
            if (!raidView_ && (s.x < 0.0f || s.y < 0.0f || s.x > ui.screenW() || s.y > ui.screenH())) {
                const Vec2 mid{ui.screenW() * 0.5f, ui.screenH() * 0.5f};
                const Vec2 d = s - mid;
                const float kx = std::abs(d.x) > 0.01f ? (mid.x - inset) / std::abs(d.x) : 1e9f;
                const float ky = std::abs(d.y) > 0.01f ? (mid.y - inset) / std::abs(d.y) : 1e9f;
                Vec2 tip = mid + d * std::min(kx, ky);
                const Vec2 dir = d.normalized(), side{-dir.y, dir.x};
                const float len = ui.s(22), half = ui.s(12);
                // Never over the team panel nor another label: slid along its border past what it meets.
                for (int guard = 0; guard < 6; ++guard) {
                    bool hit = false;
                    for (const Rect& o : taken)
                        if (o.intersects({tip.x - len, tip.y - len, len * 2.0f, len * 2.0f})) {
                            if (std::abs(dir.y) > std::abs(dir.x)) tip.x = o.right() + len + ui.s(4);
                            else tip.y = o.bottom() + len + ui.s(4);
                            hit = true;
                        }
                    if (!hit) break;
                }
                tip.x = std::clamp(tip.x, inset, std::max(inset, ui.screenW() - inset));
                tip.y = std::clamp(tip.y, inset, std::max(inset, ui.screenH() - inset));
                const Vec2 a = tip + dir * (len * 0.5f), b = tip - dir * (len * 0.5f) + side * half, c2 = tip - dir * (len * 0.5f) - side * half;
                const float pulse = 0.5f + 0.5f * std::sin(time_ * 5.0f);
                r.fillTriangle(a, b, c2, Color{c.r, c.g, c.b, static_cast<uint8_t>(170 + 85 * pulse)});
                r.drawLine(a, b, Color{7, 11, 26, 230}, ui.s(1.5f));
                r.drawLine(b, c2, Color{7, 11, 26, 230}, ui.s(1.5f));
                r.drawLine(c2, a, Color{7, 11, 26, 230}, ui.s(1.5f));
                taken.push_back({tip.x - len, tip.y - len, len * 2.0f, len * 2.0f});
                // Its name inside the screen, below or above the arrow (moved off any other label).
                const Vec2 label = tip - dir * (len + ui.s(6)) + Vec2{0.0f, dir.y > 0.5f ? 0.0f : ui.s(30)};
                const std::string soulName = "Âme de " + teamName(i);
                put(soulName, label, c, 13, true);
                continue;
            }
            const bool held = w.coopVersion() >= 3;  // 2.77: a revival is held (« Interagir »)
            const int me = team_.promptPlayer;
            const bool near = held && me >= 0 && me < w.teamSize() && me != i && w.member(me).presence == Presence::Playing &&
                              std::abs(w.playerAt(me).feet().x - m.soul.x) <= GameWorld::kReviveReachX &&
                              std::abs(w.playerAt(me).feet().y - m.soul.y) <= GameWorld::kReviveReachY;
            std::string t;
            if (!w.canRevive()) {
                t = teamName(i) + " à terre : plus de réanimation";
            } else if (near && m.reviver != me) {
                // This player beside the soul: « Maintenir [its own key] : réanimer » (keyboard or gamepad).
                const float h = ui.s(26);
                const std::string before = "Maintenir", after = ": réanimer " + teamName(i);
                const float size = ui.s(15);  // teamStyle(ui, 15, …)
                const float w1 = ui.text().measure(before, FontFace::Bold, size).x, w2 = ui.text().measure(after, FontFace::Bold, size).x;
                const float key = Glyphs::measureAction(ui, Action::Interact, h);
                const float gap = ui.s(6), total = w1 + gap + key + gap + w2;
                Rect box{at.x - total * 0.5f - ui.s(10), at.y - h - ui.s(10), total + ui.s(20), h + ui.s(10)};
                box.x = std::clamp(box.x, ui.s(4), std::max(ui.s(4), ui.screenW() - box.w - ui.s(4)));
                for (int guard = 0; guard < 8; ++guard) {
                    bool hit = false;
                    for (const Rect& o : taken)
                        if (o.intersects(box)) {
                            box.y = o.y - box.h - ui.s(2);
                            hit = true;
                        }
                    if (!hit) break;
                }
                if (box.y >= ui.s(2) && box.right() <= ui.screenW() && box.bottom() <= ui.screenH()) {
                    taken.push_back(box);
                    markart::pill(r, w.resources(), box, {7, 11, 26, 225}, Color{255, 210, 122, 220});
                    const float cy = box.center().y;
                    float x = box.x + ui.s(10);
                    ui.text().draw(before, {x, cy}, teamStyle(ui, 15, Color{255, 210, 122, 255}, FontFace::Bold, Align::Left, VAlign::Middle));
                    x += w1 + gap;
                    x += Glyphs::drawAction(ui, Action::Interact, {x, cy}, h) + gap;
                    ui.text().draw(after, {x, cy}, teamStyle(ui, 15, Color{255, 210, 122, 255}, FontFace::Bold, Align::Left, VAlign::Middle));
                }
                continue;
            } else if (m.revive > 0.0f) {
                const int who = held && m.reviver >= 0 ? m.reviver : rescuer(m.soul);
                t = (who >= 0 ? teamName(who) + " relève " : "Réanimation de ") + teamName(i) + " : " +
                    seconds1(GameWorld::kReviveSeconds - m.revive);
            } else {
                t = held ? teamName(i) + " à terre : maintenez Interagir 2 s près de son âme" : teamName(i) + " à terre : restez 2 s près de son âme";
            }
            put(t, at, Color{255, 210, 122, 255}, 15, true);
        } else if (m.presence == Presence::Standby) {
            put(teamName(i) + " en veille", view.toScreen({p.center().x, p.box.y - 4.0f}), Color{201, 179, 255, 255}, 14, true);
        }
    }
    teamLabels_ = taken;  // 2.79: what is written over the world keeps out of them
}

}  // namespace cosmic
