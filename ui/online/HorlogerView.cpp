#include "ui/online/HorlogerView.h"

#include <algorithm>
#include <cmath>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/GameWorld.h"
#include "game/player/Player.h"
#include "game/raid/Horloger.h"
#include "game/raid/RaidRun.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/RaidMarkArt.h"
#include "ui/widgets/UIContext.h"

namespace cosmic::horlogerview {

using namespace raidui;

namespace {
const Color kViolet{180, 108, 255, 255};
const Color kRed{255, 96, 96, 255};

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

/// Two bars over a mechanism (its repair, its health), measured to its width; 2.129: textured (ui/screens/RaidMarkArt.h).
void bars(UIContext& ui, const Rect& sr, float repair, float health, bool damaged) {
    Renderer& r = ui.r();
    ResourceManager& res = ui.app().resources();
    const float w = std::clamp(sr.w, ui.s(40), ui.s(200)), h = ui.s(6);  // over the mechanism, never across the screen
    const Rect a{sr.center().x - w * 0.5f, sr.y - ui.s(16), w, h};
    const Rect b{a.x, a.bottom() + ui.s(3), w, h};
    markart::bar(r, res, a, 0.0f, repair, repair >= 1.0f ? kGreen : kGold);
    if (health >= 0.0f) markart::bar(r, res, b, 0.0f, health, damaged ? kRed : kGreen);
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
    markart::pill(ui.r(), ui.app().resources(), box, fill, ink.withAlpha(140));  // 2.129: a textured capsule
    ui.label(shown, box.center(), size, ink, Align::Center, FontFace::Bold, VAlign::Middle);
    return box;
}

namespace {
/// Les Archives Figées: a register's sketch (its book read now): the room as the book shows it, each mechanism where it
/// stands with its rank and the hour of the clock it wants, its door opening after the third; the mechanism whose hour
/// the room's clock shows now lit (the book follows the real clock). Placed over the book, off the HUD and the pills.
void drawSketch(UIContext& ui, ResourceManager& res, const raid::RaidRun::SequenceView& v, const Rect& book, float clock) {
    Renderer& r = ui.r();
    const raid::SequenceRules& s = *v.rules;
    const float pw = std::min(ui.s(250), ui.screenW() - ui.s(16)), ph = ui.s(150);
    Rect box{};
    bool placed = false;
    for (const float y : {book.y - ui.s(16) - ph, book.bottom() + ui.s(12), book.y - ui.s(60) - ph}) {
        box = {std::clamp(book.center().x - pw * 0.5f, ui.s(8), std::max(ui.s(8), ui.screenW() - ui.s(8) - pw)),
               std::clamp(y, ui.s(8), std::max(ui.s(8), ui.screenH() - ui.s(8) - ph)), pw, ph};
        bool free = true;
        for (const Rect& o : gAvoid) free = free && !o.intersects(box.expanded(ui.s(2)));
        for (const Rect& o : gDrawn) free = free && !o.intersects(box.expanded(ui.s(2)));
        if (free) {
            placed = true;
            break;
        }
    }
    if (!placed) return;
    gDrawn.push_back(box);
    markart::panel(r, res, box, ui.s(8));
    // Its title (measured to the panel), then the page: the room.
    const float pad = ui.s(10);
    const std::string title = "Le registre se souvient";
    const float tf = ui.fitFont(title, FontFace::Bold, 13, box.w - pad * 2.0f, 0.7f);
    ui.label(ui.elide(title, FontFace::Bold, tf, box.w - pad * 2.0f), {box.center().x, box.y + pad + ui.s(7)}, tf, kGold, Align::Center, FontFace::Bold,
             VAlign::Middle);
    const Rect page{box.x + pad, box.y + pad + ui.s(18), box.w - pad * 2.0f, box.h - pad * 2.0f - ui.s(18)};
    clip(res, r, "animations/bibliothecaire_fx.json", "page_figee", page, 0.0f, 6.0f, Color{244, 232, 200, 70});  // the page: a frozen one
    // The room's levers where they stand (x across the page, the ledge higher), the door at the page's right edge.
    const Rect& room = s.room;
    auto at = [&](const Rect& wr) {
        const float fx = std::clamp((wr.center().x - room.x) / std::max(1.0f, room.w), 0.0f, 1.0f);
        const float fy = std::clamp((wr.bottom() - room.y) / std::max(1.0f, room.h), 0.0f, 1.0f);
        return Vec2{page.x + ui.s(22) + fx * (page.w - ui.s(56)), page.y + ui.s(30) + fy * (page.h - ui.s(36))};
    };
    const bool shut = !(v.hour >= v.hours[2] && v.hour <= std::min(12, v.hours[2] + 2));  // the book's door: open after the third hour
    if (v.door.w > 0.0f) {
        // At the page's edge on its side (one wing's room is the other's mirrored), clear of the levers' dials.
        const Vec2 d = at(v.door);
        const bool onLeft = v.door.center().x < room.center().x;
        const Rect dr{onLeft ? page.x + ui.s(4) : page.right() - ui.s(12), std::max(page.y + ui.s(2), d.y - ui.s(30)), ui.s(8), ui.s(30)};
        // Its leaf (a bar of raid_mark_strips standing upright): whole while shut, only its lintel once open.
        const float dh = shut ? dr.h : ui.s(6);
        markart::strip(r, res, "bar_fill", {dr.center().x, dr.y}, {dr.center().x, dr.y + dh}, dr.w,
                       shut ? Color{150, 120, 90, 230} : Color{124, 240, 168, 230}, 0.0f, 1.0f);
    }
    const float g = ui.s(24);
    for (int i = 0; i < 3; ++i) {
        const int lever = v.order[i];
        if (lever < 0 || lever >= static_cast<int>(s.levers.size())) continue;
        if (v.levers[lever].w <= 0.0f) continue;
        const Vec2 p = at(v.levers[lever]);
        const bool now = v.hour == v.hours[i];
        const Color tint = now ? kGold : Color{200, 210, 240, 255};
        markart::sprite(r, res, "raid_mark_seals", now ? "lever_on" : "lever_off", {p.x - g * 0.4f, p.y - g * 0.8f, g * 0.8f, g * 0.8f}, clock, 1.0f);
        markart::dial(r, res, {p.x - g * 0.5f, p.y - g * 0.8f - g - ui.s(2), g, g}, 0.0f, static_cast<float>(v.hours[i]) / 12.0f * 6.2831853f, tint,
                      now ? 1.0f : 0.2f);
        // Its rank, in a disk beside its dial.
        const Vec2 c{p.x + g * 0.62f + ui.s(4), p.y - g * 0.8f - g * 0.5f - ui.s(2)};
        markart::pill(r, res, {c.x - ui.s(8), c.y - ui.s(8), ui.s(16), ui.s(16)}, now ? Color{120, 84, 20, 240} : Color{30, 34, 60, 240}, tint);
        ui.label(std::to_string(i + 1), c, 12, tint, Align::Center, FontFace::Bold, VAlign::Middle);
    }
}
}  // namespace

void drawRegisters(UIContext& ui, ResourceManager& res, const raid::RaidRun& run, const GameWorld& w, const WorldView& view, float clock) {
    (void)w;  // the run's view says where its levers and its door stand
    Renderer& r = ui.r();
    const raid::ZoneRules& rules = run.rules();
    for (size_t k = 0; k < rules.sequences.size(); ++k) {
        const raid::RaidRun::SequenceView v = run.sequence(k);
        if (!v.rules) continue;
        const raid::SequenceRules& s = *v.rules;
        const Rect room = view.toScreen(s.room);
        if (!onScreen(ui, room)) continue;
        // The book on its lectern: open (two of the Archives' frozen pages, assets/animations/bibliothecaire_fx.json), lit while
        // someone reads it, its pages turning then.
        // Open on its lectern's slope (tools/levelgen/raid_archives.py: the panel, half the book's place wide and high, stands a
        // third of the way into it): under its top edge, so below the name of whoever reads it there.
        const float cx = s.book.x + s.book.w / 3.0f, top = s.book.bottom() - s.book.w * 0.5f;
        const Rect pages = view.toScreen(Rect{cx - s.book.w * 0.3f, top + 1.0f, s.book.w * 0.6f, s.book.w * 0.16f});
        r.drawGlow(pages.center(), pages.w * (v.reading ? 0.9f : 0.5f), Color{244, 232, 200, static_cast<uint8_t>(v.reading ? 120 : 50)});
        const Rect left{pages.x, pages.y, pages.w * 0.5f, pages.h}, right{pages.center().x, pages.y, pages.w * 0.5f, pages.h};
        clip(res, r, "animations/bibliothecaire_fx.json", "page_figee", left, v.reading ? clock : 0.0f, 6.0f, Color{255, 246, 226, 255});
        clip(res, r, "animations/bibliothecaire_fx.json", "page_figee", right, v.reading ? clock + 0.4f : 0.0f, 6.0f, Color{255, 246, 226, 255});
        const bool shown = (v.reading != 0 || v.shared) && !v.open;
        const bool jammed = v.sinceWrong < 180;  // 1.5 s at 120 Hz: the levers flash red
        for (int i = 0; i < 3; ++i) {
            const int lever = v.order[i];
            if (lever < 0 || lever >= static_cast<int>(s.levers.size())) continue;
            if (v.levers[lever].w <= 0.0f) continue;
            const Rect lr = view.toScreen(v.levers[lever]);
            const bool done = v.open || i < v.step;
            if (jammed) r.drawGlow(lr.center(), lr.w * 1.6f, Color{255, 96, 96, 120});
            if (done) r.drawGlow(lr.center(), lr.w * 1.2f, Color{124, 240, 168, 110});
            if (!shown) continue;
            const bool now = i == v.step && v.hour == v.hours[i];
            if (now) r.drawGlow(lr.center(), lr.w * 2.2f, Color{255, 210, 122, 170});
            // Over it: the hour it wants (a dial), its rank beside it.
            const float d = std::max(ui.s(18), std::min(ui.s(30), lr.w * 1.6f));
            const Rect dial{lr.center().x - d * 0.5f, lr.y - ui.s(6) - d, d, d};
            const Color tint = done ? kGreen : now ? kGold : Color{200, 210, 240, 255};
            markart::dial(r, res, dial, 0.0f, static_cast<float>(v.hours[i]) / 12.0f * 6.2831853f, tint, now ? 1.0f : 0.25f);
            const Vec2 c{dial.right() + ui.s(9), dial.center().y};
            markart::pill(r, res, {c.x - ui.s(8), c.y - ui.s(8), ui.s(16), ui.s(16)}, Color{30, 34, 60, 235}, tint);
            ui.label(std::to_string(i + 1), c, 12, tint, Align::Center, FontFace::Bold, VAlign::Middle);
        }
        if (v.reading) drawSketch(ui, res, v, view.toScreen(s.book), clock);
        if (v.open) continue;
        if (v.door.w <= 0.0f) continue;
        const Rect dr = view.toScreen(v.door);
        const std::string text = v.shared ? std::string("Transcrit par un autre groupe : chaque levier à son heure")
                                 : v.reading ? "Mécanisme " + std::to_string(v.step + 1) + " sur 3 : chaque levier à son heure"
                                             : std::string("Porte du registre : lisez le livre du pupitre");
        pillOver(ui, dr, text, Color{16, 22, 46, 225}, v.shared ? kGreen : kGold);
    }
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
            // The broken base (2.129: of brass, textured), then its gears back in place one after the other with the repair,
            // turning once it is whole.
            markart::socle(r, res, {mech.x, mech.bottom() - mech.h * 0.25f, mech.w, mech.h * 0.25f});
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
        // 2.129: the portal of the sheet raid_mark_seals: a vortex turning once open, a ring of dim runes while shut.
        const float side = rad * 2.0f * 48.0f / 46.0f;
        const Rect disc{c.x - side * 0.5f, c.y - side * 0.5f, side, side};
        if (open) {
            r.drawGlow(c, rad * 1.1f, Color{200, 140, 255, 110});
            markart::sprite(r, res, "raid_mark_seals", "portal", disc, clock, 10.0f, Color{214, 170, 255, 230}, BlendMode::Alpha, std::fmod(clock * 40.0f, 360.0f));
            markart::sprite(r, res, "raid_mark_seals", "portal", disc, clock, 10.0f, Color{200, 140, 255, 90}, BlendMode::Additive, std::fmod(clock * 40.0f, 360.0f));
        } else {
            markart::sprite(r, res, "raid_mark_seals", "portal_shut", disc, clock, 1.0f, Color{255, 255, 255, 200});
            pillOver(ui, sr, "Portail fermé · réparation " + std::to_string(run.repair()) + " %", Color{24, 16, 40, 225}, kViolet);
        }
    }
    drawRegisters(ui, res, run, w, view, clock);
    // ------------------------------------------------------------------ le Cadran: the rooms that change rule
    // Under the top of each room in sight: its rule now, the next one and when (gold; red the last 3 s: it is announced before
    // it applies, as its dial turns to it). None once the world is repaired (RaidRun::ruleRooms: every room at the right hour).
    for (const raid::RaidRun::RuleView& v : run.ruleRooms()) {
        const Rect sr = view.toScreen(v.rect);
        if (!onScreen(ui, sr)) continue;
        const int in = std::max(1, static_cast<int>(std::ceil(v.nextIn)));
        const std::string now = v.now.empty() ? std::string("Heure juste") : v.now;
        const std::string next = v.next.empty() ? std::string("Heure juste") : v.next;
        const std::string text = "Règle : " + now + " · ensuite " + next + " dans " + std::to_string(in) + " s";
        const Color ink = v.nextIn <= 3.0f ? kRed : kGold;
        // Its places, the first free one (never under the HUD nor over another pill: a room full of players and their
        // bubbles still shows its rule): over its dial, under the top of the room, across its middle.
        std::vector<Rect> places;
        for (const raid::RuleRoom& room : rules.instability)
            if (room.id == v.id)
                for (const LevelObject& o : w.level().objects)
                    if (o.id == room.clock) places.push_back(view.toScreen(o.rect));
        // The part of the room on the screen (a pill centred on a room wider than the screen would be pushed to its edge).
        const float vx0 = std::max(sr.x, 0.0f), vx1 = std::min(sr.right(), ui.screenW());
        places.push_back({vx0, sr.y + ui.s(38), vx1 - vx0, ui.s(2)});
        places.push_back({vx0, sr.center().y, vx1 - vx0, ui.s(2)});
        for (const Rect& at : places)
            if (onScreen(ui, at) && pillOver(ui, at, text, Color{24, 18, 10, 225}, ink).w > 0.0f) break;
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
                    r.drawGlow(sr.center(), sr.w * 0.8f, Color{255, 210, 122, 60});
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
                    // 2.129: its spring, a seal filling over the key (no ring of lines).
                    markart::Seal seal;
                    seal.center = {sr.center().x, sr.y - ui.s(8)};
                    seal.radius = ui.s(8);
                    seal.tint = v.done ? kGreen : kGold;
                    seal.progress = v.done ? 1.0f : std::clamp(static_cast<float>(left) / static_cast<float>(spring), 0.0f, 1.0f);
                    seal.light = 0.6f;
                    markart::seal(r, res, seal, clock);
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
                    // 2.129: a pressure plate glowing along its floor (raid_mark_strips « plate »), no flat band.
                    const float ph = std::max(ui.s(4), std::min(sr.h * 0.25f, ui.s(10)));
                    markart::plate(r, res, {sr.x, sr.bottom() - ph * 2.0f, sr.w, ph * 2.0f}, v.done ? Color{124, 240, 168, 220} : Color{255, 170, 60, 220},
                                   clock);
                }
                const Rect lever = view.toScreen(m.target);
                if (onScreen(ui, lever)) {
                    // 2.129: its lever, a sprite (thrown to the right once done).
                    const float g = std::max(lever.w, lever.h);
                    markart::sprite(r, res, "raid_mark_seals", v.done ? "lever_on" : "lever_off", {lever.center().x - g * 0.5f, lever.bottom() - g, g, g},
                                    clock, 1.0f);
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
                markart::socle(r, res, {sr.x, sr.bottom() - sr.h * 0.2f, sr.w, sr.h * 0.2f});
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
    ResourceManager& res = ui.app().resources();
    markart::panel(rr, res, r, ui.s(8) * k);  // 2.129: a textured panel (raid_mark_seals « panel »)
    const float pad = ui.s(10) * k, x = r.x + pad, w = r.w - pad * 2;
    const float rw = std::min(textW(ui, b.value, 13 * k, FontFace::Bold), w * 0.3f);
    const float top = r.y + pad + ui.s(5) * k;
    fit(ui, b.value, {r.right() - pad, top}, 13 * k, rw, b.whole ? kGreen : kGold, FontFace::Bold, Align::Right);
    fit(ui, b.title, {x, top}, 13 * k, std::max(0.0f, w - rw - ui.s(10) * k), kText, FontFace::Bold);
    const Rect bar{x, r.y + pad + ui.s(14) * k, w, ui.s(9) * k};
    const float all = std::clamp(b.repair, 0.0f, 1.0f), own = std::clamp(b.own, 0.0f, all);
    markart::bar(rr, res, bar, 0.0f, all - own, kGold);  // the others' share, then this group's (textured bars)
    if (own > 0.0f) markart::bar(rr, res, bar, all - own, all, Color{124, 240, 168, 230}, false);
    const float lineY = (bar.bottom() + r.bottom()) * 0.5f;
    fit(ui, b.sub, {x, lineY}, 12 * k, w, kDim);
}

std::vector<raidhud::Line> missionLines(const raid::RaidRun& run, const GameWorld& w, const Vec2* me) {
    std::vector<raidhud::Line> out;
    const raid::Missions* ms = run.missions();
    const raid::ZoneRules& rules = run.rules();
    if (!ms || rules.missions.empty()) return out;
    const uint32_t mask = run.mask();
    // 2.142.2: only what is left to do; the missions of the player's floor first (the world's floors), then the others.
    const int myFloor = me && w.floored() ? w.floorAt(*me) : -1;
    std::vector<raidhud::Line> near, far;
    for (size_t k = 0; k < rules.missions.size(); ++k) {
        const raid::MissionRules& m = rules.missions[k];
        const raid::Missions::View v = ms->view(m, k, w, mask);
        if (v.done) continue;
        const std::string name = shortLabel(m.label);
        std::vector<raidhud::Line>& to = myFloor >= 0 && w.floorAt(m.target.center()) == myFloor ? near : far;
        // Its name and its count each translated, the line kept as it is.
        if (!v.available)
            to.push_back({"!",
                          i18n::keep(i18n::tr(name) + " — " +
                                     i18n::tr(raid::Branch::ambushesLeftText({raid::Missions::ambushesLeft(m, mask), static_cast<int>(m.ambushIndex.size())}))),
                          kViolet});
        else
            to.push_back({std::to_string(static_cast<int>(v.progress * 100.0f)) + " %", i18n::keep(i18n::tr(name) + " · " + i18n::tr(v.count)),
                          Color{255, 176, 74, 255}});
    }
    // Les Archives Figées: their registers (not missions: the way on along their wing).
    for (size_t k = 0; k < rules.sequences.size(); ++k) {
        const raid::RaidRun::SequenceView v = run.sequence(k);
        if (!v.rules || v.open) continue;
        if (v.shared) far.push_back({std::to_string(v.step) + " / 3", "Registre : transcrit par un autre groupe, chaque levier à son heure", kGreen});
        else far.push_back({std::to_string(v.step) + " / 3", "Registre : lire son livre, puis chaque levier à son heure", Color{255, 176, 74, 255}});
    }
    if (near.empty() && far.empty()) return out;
    out.push_back({"", "RÉPARATION · " + std::to_string(run.repair()) + " % · les missions de ce monde", kSky});
    for (raidhud::Line& l : near) out.push_back(std::move(l));
    for (raidhud::Line& l : far) out.push_back(std::move(l));
    return out;
}

}  // namespace cosmic::horlogerview
