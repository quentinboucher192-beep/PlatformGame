#include "ui/online/HorlogerView.h"

#include <algorithm>
#include <cmath>

#include "engine/core/I18n.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/GameWorld.h"
#include "game/player/Player.h"
#include "game/raid/Horloger.h"
#include "game/raid/RaidRun.h"
#include "ui/online/RaidWidgets.h"
#include "ui/widgets/UIContext.h"

namespace cosmic::horlogerview {

using namespace raidui;

namespace {
const Color kViolet{180, 108, 255, 255};
const Color kRed{255, 96, 96, 255};
constexpr float kTau = 6.2831853f;

bool onScreen(const UIContext& ui, const Rect& r) { return r.right() > 0.0f && r.x < ui.screenW() && r.bottom() > 0.0f && r.y < ui.screenH(); }

/// A clip of a story's animation (assets/animations/stories/horloger_*.json) drawn into `dst`, at `fps`.
void clip(ResourceManager& res, Renderer& r, const std::string& anim, const std::string& name, const Rect& dst, float clock, float fps,
          Color tint = Color::white()) {
    const AnimationSetPtr a = res.animation(anim);
    if (!a || !a->texture) return;
    const AnimationClip* c = a->clip(name);
    if (!c) return;
    const int n = std::max(1, c->frameCount());
    const Rect src = a->frameRect(*c, static_cast<int>(clock * fps) % n);
    r.drawTexture(*a->texture, &src, dst, tint);
}

std::string shortLabel(const std::string& label) { return label.substr(0, label.find(" (")); }

/// Two bars over a mechanism (its repair, its health), measured to its width.
void bars(UIContext& ui, const Rect& sr, float repair, float health, bool damaged) {
    Renderer& r = ui.r();
    const float w = std::clamp(sr.w, ui.s(40), ui.s(200)), h = ui.s(6);  // over the mechanism, never across the screen
    const Rect a{sr.center().x - w * 0.5f, sr.y - ui.s(16), w, h};
    const Rect b{a.x, a.bottom() + ui.s(3), w, h};
    r.fillRoundedRect(a, h * 0.5f, Color{14, 16, 30, 220});
    r.fillRoundedRect({a.x, a.y, a.w * std::clamp(repair, 0.0f, 1.0f), a.h}, h * 0.5f, repair >= 1.0f ? kGreen : kGold);
    if (health >= 0.0f) {
        r.fillRoundedRect(b, h * 0.5f, Color{14, 16, 30, 220});
        r.fillRoundedRect({b.x, b.y, b.w * std::clamp(health, 0.0f, 1.0f), b.h}, h * 0.5f, damaged ? kRed : kGreen);
    }
}
}  // namespace

namespace {
std::vector<Rect> gAvoid;  // the HUD's panels (the scene's, last frame): a pill never goes under one
std::vector<Rect> gDrawn;  // the pills drawn this frame: never one over another
}  // namespace

void avoid(const std::vector<Rect>& hud) { gAvoid = hud; }
const std::vector<Rect>& drawn() { return gDrawn; }

Rect pillOver(UIContext& ui, const Rect& over, const std::string& text, Color fill, Color ink) {
    if (text.empty()) return {};
    const float maxW = std::min(ui.screenW() - ui.s(16), ui.s(360));
    const float size = ui.fitFont(text, FontFace::Bold, 13, maxW - ui.s(16), 0.75f);
    const std::string shown = ui.elide(text, FontFace::Bold, size, maxW - ui.s(16));
    const float tw = textW(ui, shown, size, FontFace::Bold);
    // Over its point; else under it; else a step higher (a pill already there): never under the HUD nor over another pill,
    // and not drawn at all when no place is free (the HUD says the same).
    const float h = ui.s(22);
    Rect box{};
    bool placed = false;
    for (const float y : {over.y - ui.s(30), over.bottom() + ui.s(8), over.y - ui.s(30) - (h + ui.s(4)), over.y - ui.s(30) - 2.0f * (h + ui.s(4))}) {
        box = {over.center().x - (tw + ui.s(16)) * 0.5f, y, tw + ui.s(16), h};
        box.x = std::clamp(box.x, ui.s(8), std::max(ui.s(8), ui.screenW() - ui.s(8) - box.w));
        box.y = std::clamp(box.y, ui.s(8), std::max(ui.s(8), ui.screenH() - ui.s(8) - box.h));
        bool free = true;
        for (const Rect& o : gAvoid) free = free && !o.intersects(box.expanded(ui.s(2)));
        for (const Rect& o : gDrawn) free = free && !o.intersects(box.expanded(ui.s(2)));
        if (free) {
            placed = true;
            break;
        }
    }
    if (!placed) return {};
    gDrawn.push_back(box);
    ui.r().fillRoundedRect(box, ui.s(9), fill);
    ui.label(shown, box.center(), size, ink, Align::Center, FontFace::Bold, VAlign::Middle);
    return box;
}

void drawWorld(UIContext& ui, ResourceManager& res, const raid::RaidRun& run, const GameWorld& w, const WorldView& view, float clock) {
    gDrawn.clear();
    const raid::ZoneRules& rules = run.rules();
    const raid::Missions* ms = run.missions();
    Renderer& r = ui.r();
    const uint32_t mask = run.mask();
    const float repair = static_cast<float>(run.repair()) / 100.0f;
    // ------------------------------------------------------------------ the central mechanism and the balconies
    if (rules.well.present) {
        const Rect mech = view.toScreen(rules.well.mechanism);
        if (onScreen(ui, mech)) {
            // The broken base, then its gears back in place one after the other with the repair, turning once it is whole.
            r.fillRoundedRect({mech.x, mech.bottom() - mech.h * 0.25f, mech.w, mech.h * 0.25f}, ui.s(4), Color{60, 46, 30, 230});
            const char* turn = run.repaired() ? "tourne" : repair > 0.0f ? "lent" : "arret";
            const float g = std::min(mech.w, mech.h);
            clip(res, r, "animations/stories/horloger_engrenage_grand.json", turn, {mech.center().x - g * 0.5f, mech.y, g, g}, clock, 8.0f,
                 repair >= 0.34f ? Color::white() : Color{255, 255, 255, 90});
            clip(res, r, "animations/stories/horloger_engrenage_moyen.json", turn, {mech.x, mech.y + g * 0.35f, g * 0.6f, g * 0.6f}, clock, 8.0f,
                 repair >= 0.67f ? Color::white() : Color{255, 255, 255, 60});
            clip(res, r, "animations/stories/horloger_engrenage_petit.json", turn, {mech.right() - g * 0.45f, mech.y + g * 0.5f, g * 0.45f, g * 0.45f}, clock,
                 8.0f, run.repaired() ? Color::white() : Color{255, 255, 255, 40});
            pillOver(ui, mech, "Réparation " + std::to_string(run.repair()) + " %", Color{16, 22, 46, 230}, run.repaired() ? kGreen : kGold);
        }
        // The balconies: the repair seen from every floor (a small gear and its share, over each balcony in sight).
        for (const Rect& b : rules.well.balconies) {
            const Rect sb = view.toScreen(b);
            if (!onScreen(ui, sb) || sb.intersects(mech)) continue;
            const float g = std::max(ui.s(12), std::min(sb.w, sb.h) * 0.8f);
            clip(res, r, "animations/stories/horloger_engrenage_petit.json", run.repaired() ? "tourne" : "arret",
                 {sb.center().x - g * 0.5f, sb.bottom() - g, g, g}, clock, 8.0f);
            pillOver(ui, {sb.x, sb.y - g * 0.5f, sb.w, sb.h}, std::to_string(run.repair()) + " %", Color{16, 22, 46, 220}, run.repaired() ? kGreen : kGold);
        }
    }
    // ------------------------------------------------------------------ the portal
    for (const raid::Passage& p : rules.passages) {
        if (p.lock != "repair") continue;
        const Rect sr = view.toScreen(p.rect);
        if (!onScreen(ui, sr)) continue;
        const bool open = run.passageOpen(p);
        const Vec2 c = sr.center();
        const float rad = std::max(sr.w, sr.h) * 0.6f;
        if (open) {
            r.fillCircle(c, rad, Color{200, 140, 255, 90}, BlendMode::Additive);
            for (int k = 0; k < 3; ++k) {
                const float a0 = clock * (1.5f + 0.4f * static_cast<float>(k)) + static_cast<float>(k) * 2.1f;
                r.drawArc(c, rad * (0.55f + 0.18f * static_cast<float>(k)), ui.s(3), a0, a0 + 2.2f, Color{230, 200, 255, 220});
            }
        } else {
            r.drawRing(c, rad, ui.s(2), Color{150, 120, 200, 140});
            pillOver(ui, sr, "Portail fermé · réparation " + std::to_string(run.repair()) + " %", Color{24, 16, 40, 225}, kViolet);
        }
    }
    if (!ms) return;
    // ------------------------------------------------------------------ the missions
    for (size_t k = 0; k < rules.missions.size() && k < ms->states().size(); ++k) {
        const raid::MissionRules& m = rules.missions[k];
        const raid::MissionState& s = ms->states()[k];
        const raid::Missions::View v = ms->view(m, k, w, mask);
        const bool avail = v.available;
        const Color ink = v.done ? kGreen : avail ? kGold : kViolet;
        switch (m.kind) {
            case raid::MissionKind::Carry: {
                for (const raid::MissionPiece& p : s.pieces) {
                    if (p.delivered) continue;
                    Rect box = raid::Missions::pieceBox(p.at).expanded(4.0f);
                    if (p.carrier >= 0 && p.carrier < w.teamSize()) {
                        // On its carrier's back (its name stays readable over its head).
                        const Player& pl = w.playerAt(p.carrier);
                        const Rect pb = pl.box;
                        const float back = pl.facing >= 0.0f ? -1.0f : 1.0f;
                        box = {pb.center().x + back * (pb.w * 0.5f + 6.0f) - 8.0f, pb.y + 2.0f, 16.0f, 16.0f};
                    }
                    const Rect sr = view.toScreen(box);
                    if (!onScreen(ui, sr)) continue;
                    r.fillCircle(sr.center(), sr.w * 0.7f, Color{255, 210, 122, 50}, BlendMode::Additive);
                    clip(res, r, "animations/stories/horloger_laiton.json", m.piece == "ressort" ? "ressort" : "rouage", sr, clock, 6.0f,
                         avail ? Color::white() : Color{160, 160, 180, 255});
                }
                if (!s.pieces.empty() && !v.done) {
                    // One pill, over the first piece still lying there.
                    for (const raid::MissionPiece& p : s.pieces)
                        if (!p.delivered && p.carrier < 0) {
                            const Rect sr = view.toScreen(raid::Missions::pieceBox(p.at));
                            if (onScreen(ui, sr))
                                pillOver(ui, sr, avail ? "Pièces : " + v.count + " · Interagir pour porter" : std::string("Embuscade à vaincre d'abord"),
                                         Color{16, 22, 46, 225}, ink);
                            break;
                        }
                }
                break;
            }
            case raid::MissionKind::Wind: {
                const int spring = std::max(1, raid::Missions::springSteps(m, 8));
                for (size_t key = 0; key < m.keys.size(); ++key) {
                    const Rect sr = view.toScreen(m.keys[key]);
                    if (!onScreen(ui, sr)) continue;
                    const int left = key < s.wind.size() ? s.wind[key] : 0;
                    clip(res, r, "animations/stories/horloger_spiral.json", "tord", sr, left > 0 && !v.done ? clock : 0.0f, 10.0f,
                         left > 0 || v.done ? Color::white() : Color{150, 150, 170, 255});
                    const Vec2 c{sr.center().x, sr.y - ui.s(8)};
                    r.drawRing(c, ui.s(7), ui.s(3), Color{30, 26, 40, 220});
                    const float f = v.done ? 1.0f : std::clamp(static_cast<float>(left) / static_cast<float>(spring), 0.0f, 1.0f);
                    if (f > 0.0f) r.drawArc(c, ui.s(7), ui.s(3), -kTau * 0.25f, -kTau * 0.25f + kTau * f, v.done ? kGreen : kGold);
                }
                if (!m.keys.empty() && !v.done) {
                    const Rect sr = view.toScreen(m.keys.front());
                    if (onScreen(ui, sr))
                        pillOver(ui, {sr.x, sr.y - ui.s(14), sr.w, sr.h}, avail ? "Clés : " + v.count : std::string("Embuscade à vaincre d'abord"),
                                 Color{16, 22, 46, 225}, ink);
                }
                break;
            }
            case raid::MissionKind::Hold: {
                for (const raid::MissionPlate& pl : m.plates) {
                    const Rect sr = view.toScreen(pl.rect);
                    if (!onScreen(ui, sr)) continue;
                    const float ph = std::max(ui.s(4), std::min(sr.h * 0.25f, ui.s(10)));
                    r.fillRect({sr.x, sr.bottom() - ph, sr.w, ph}, v.done ? Color{124, 240, 168, 160} : Color{255, 170, 60, 160});
                }
                const Rect lever = view.toScreen(m.target);
                if (onScreen(ui, lever)) {
                    r.fillRect({lever.center().x - ui.s(2), lever.y + lever.h * 0.3f, ui.s(4), lever.h * 0.7f}, Color{90, 80, 70, 255});
                    const Vec2 a{lever.center().x, lever.y + lever.h * 0.35f};
                    r.drawLine(a, a + Vec2{v.done ? lever.w * 0.4f : -lever.w * 0.4f, -lever.h * 0.3f}, v.done ? kGreen : kGold, ui.s(3));
                    if (!v.done)
                        pillOver(ui, {lever.x, lever.y - ui.s(4), lever.w, lever.h},
                                 avail ? "Plaques : " + v.count + " · levier : Interagir" : std::string("Embuscade à vaincre d'abord"), Color{16, 22, 46, 225}, ink);
                }
                break;
            }
            case raid::MissionKind::Defend: {
                if (rules.well.present && m.target.x == rules.well.mechanism.x && m.target.y == rules.well.mechanism.y) {
                    // The great wheel of the well: drawn with the mechanism (above); its bars over it.
                    const Rect sr = view.toScreen(m.target);
                    if (onScreen(ui, sr) && !v.done && v.started)
                        bars(ui, {sr.x, sr.y - ui.s(26), sr.w, sr.h}, v.progress, static_cast<float>(v.hpPercent) / 100.0f, v.damaged);
                    if (onScreen(ui, sr) && !v.done && !v.started)
                        pillOver(ui, {sr.x, sr.y - ui.s(28), sr.w, sr.h},
                                 avail ? std::string("Grande roue : Interagir pour lancer sa réparation") : std::string("Embuscade à vaincre d'abord"),
                                 Color{16, 22, 46, 225}, ink);
                    break;
                }
                const Rect sr = view.toScreen(m.target);
                if (!onScreen(ui, sr)) break;
                const char* turn = v.done ? "tourne" : v.started ? (v.damaged ? "folle" : "lent") : "arret";
                const float g = std::min(sr.w, sr.h);
                r.fillRoundedRect({sr.x, sr.bottom() - sr.h * 0.2f, sr.w, sr.h * 0.2f}, ui.s(3), Color{60, 46, 30, 230});
                clip(res, r, "animations/stories/horloger_engrenage_moyen.json", turn, {sr.center().x - g * 0.5f, sr.y, g, g}, clock, 8.0f);
                if (v.done) break;
                if (v.started) bars(ui, sr, v.progress, static_cast<float>(v.hpPercent) / 100.0f, v.damaged);
                else
                    pillOver(ui, sr, avail ? std::string("Pressoir : Interagir pour lancer sa réparation") : std::string("Embuscade à vaincre d'abord"),
                             Color{16, 22, 46, 225}, ink);
                break;
            }
        }
    }
}

RepairBar repairBar(const raid::RaidRun& run) {
    RepairBar b;
    const raid::Branch& br = run.branch();
    b.repair = static_cast<float>(run.repair()) / 100.0f;
    b.own = std::max(0.0f, b.repair - static_cast<float>(br.repair(run.validated())) / 100.0f);
    b.whole = run.repaired();
    std::string world = br.name;
    if (const raid::ZoneInfo* z = br.zone(br.startZone)) world = z->name;
    b.title = "RÉPARATION · " + world;
    b.value = std::to_string(run.repair()) + " %";
    int done = 0, total = 0;
    for (const raid::ObjectiveInfo* o : br.missions()) {
        ++total;
        done += raid::Branch::done(run.mask(), o->index) ? 1 : 0;
    }
    const raid::BossState boss = raid::bossStateOf(br, run.mask());
    // Each part translated on its own (the boss's name, its state), the line kept as it is.
    b.sub = i18n::keep(i18n::tr("Missions " + std::to_string(done) + " / " + std::to_string(total)) + " · " + i18n::tr(br.gigaboss) + " : " +
                       i18n::tr(raid::bossStateText(boss)) + (b.whole ? " · " + i18n::tr("portail ouvert") : std::string()));
    return b;
}

void drawRepairBar(UIContext& ui, const Rect& r, float k, const RepairBar& b) {
    Renderer& rr = ui.r();
    rr.fillRoundedRect(r, ui.s(8) * k, Color{11, 10, 20, 214});
    const float pad = ui.s(10) * k, x = r.x + pad, w = r.w - pad * 2;
    const float rw = std::min(textW(ui, b.value, 13 * k, FontFace::Bold), w * 0.3f);
    const float top = r.y + pad + ui.s(5) * k;
    fit(ui, b.value, {r.right() - pad, top}, 13 * k, rw, b.whole ? kGreen : kGold, FontFace::Bold, Align::Right);
    fit(ui, b.title, {x, top}, 13 * k, std::max(0.0f, w - rw - ui.s(10) * k), kText, FontFace::Bold);
    const Rect bar{x, r.y + pad + ui.s(14) * k, w, ui.s(9) * k};
    const float rad = bar.h * 0.5f;
    rr.fillRoundedRect(bar, rad, Color{50, 36, 60, 255});
    const float all = std::clamp(b.repair, 0.0f, 1.0f), own = std::clamp(b.own, 0.0f, all);
    if (all - own > 0.0f) rr.fillRoundedRect({bar.x, bar.y, bar.w * (all - own), bar.h}, rad, kGold);
    if (own > 0.0f) rr.fillRect({bar.x + bar.w * (all - own), bar.y, bar.w * own, bar.h}, Color{124, 240, 168, 220});
    const float lineY = (bar.bottom() + r.bottom()) * 0.5f;
    fit(ui, b.sub, {x, lineY}, 12 * k, w, kDim);
}

std::vector<raidhud::Line> missionLines(const raid::RaidRun& run, const GameWorld& w) {
    std::vector<raidhud::Line> out;
    const raid::Missions* ms = run.missions();
    const raid::ZoneRules& rules = run.rules();
    if (!ms || rules.missions.empty()) return out;
    const uint32_t mask = run.mask();
    out.push_back({"", "RÉPARATION · " + std::to_string(run.repair()) + " % · les missions de ce monde", kSky});
    for (size_t k = 0; k < rules.missions.size(); ++k) {
        const raid::MissionRules& m = rules.missions[k];
        const raid::Missions::View v = ms->view(m, k, w, mask);
        const std::string name = shortLabel(m.label);
        // Its name and its count each translated, the line kept as it is.
        if (v.done) out.push_back({"OK", name, kGreen});
        else if (!v.available)
            out.push_back({"!",
                           i18n::keep(i18n::tr(name) + " — " +
                                      i18n::tr(raid::Branch::ambushesLeftText({raid::Missions::ambushesLeft(m, mask), static_cast<int>(m.ambushIndex.size())}))),
                           kViolet});
        else
            out.push_back({std::to_string(static_cast<int>(v.progress * 100.0f)) + " %", i18n::keep(i18n::tr(name) + " · " + i18n::tr(v.count)),
                           Color{255, 176, 74, 255}});
    }
    return out;
}

}  // namespace cosmic::horlogerview
