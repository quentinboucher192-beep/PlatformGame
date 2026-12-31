#include "ui/screens/OutremondeFormes.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <map>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/resources/ResourceManager.h"
#include "game/player/Player.h"
#include "ui/widgets/Glyphs.h"

namespace cosmic {

using outremonde::Forme;
using outremonde::formeInfo;
using outremonde::kFormes;

namespace {

constexpr Color kTeal{57, 240, 216, 255};
constexpr Color kGold{242, 195, 107, 255};

TextStyle style(UIContext& ui, float size, Color c, FontFace face = FontFace::Body, Align a = Align::Left, VAlign va = VAlign::Top) {
    TextStyle st;
    st.face = face;
    st.size = ui.s(size);
    st.color = c;
    st.align = a;
    st.valign = va;
    return st;
}

// On the papyrus: its ink, and the inks of what a form opens and what it costs.
constexpr Color kInk{38, 28, 70, 255};
constexpr Color kInkSoft{84, 68, 104, 255};
constexpr Color kInkGreen{18, 92, 58, 255};
constexpr Color kInkRed{150, 30, 62, 255};

/// The scroll of the forms (tools/assetgen/environment/outremonde_parchemin_art.py), read once.
struct Scroll {
    // Not owned: the resources of the Application that plays and the HUD that draws hold it. A static that owned it
    // would free it after its renderer (two Applications in one process: the tests).
    std::weak_ptr<Texture> held;
    const Texture* tex = nullptr;  // the one of the HUD that is drawing (FormesHud::draw sets it; it holds it)
    std::map<std::string, Rect> frames;
    bool ok() const { return tex && frames.size() >= 14; }
    const Rect& at(const char* name) const {
        static const Rect none;
        auto it = frames.find(name);
        return it == frames.end() ? none : it->second;
    }
};
Scroll& scroll() {
    static Scroll s;
    return s;
}

float scrollZoom(UIContext& ui) { return std::max(1.0f, std::round(ui.s(2.0f))); }

/// `src` repeated over `dst` at `zoom` screen pixels a texel (the last of a row or a column cut where `dst` ends).
void tiled(Renderer& r, const Texture& tex, const Rect& src, const Rect& dst, float zoom) {
    if (src.w <= 0.0f || src.h <= 0.0f || zoom <= 0.0f) return;
    for (float y = 0.0f; y < dst.h - 0.01f; y += src.h * zoom) {
        const float h = std::min(src.h * zoom, dst.h - y);
        for (float x = 0.0f; x < dst.w - 0.01f; x += src.w * zoom) {
            const float w = std::min(src.w * zoom, dst.w - x);
            const Rect part{src.x, src.y, w / zoom, h / zoom};
            r.drawTexture(tex, &part, {dst.x + x, dst.y + y, w, h});
        }
    }
}

/// A piece of the scroll centred on `c`, `size` wide and high.
void piece(Renderer& r, const Scroll& sc, const char* name, Vec2 c, float size, Color tint = Color::white()) {
    const Rect& src = sc.at(name);
    r.drawTexture(*sc.tex, &src, {std::round(c.x - size * 0.5f), std::round(c.y - size * 0.5f), size, size}, tint);
}

constexpr float kPointerShow = 2.5f;  // as a film's (BossStoryScene)

constexpr int kMouseWait = 120;       // steps: a second

}  // namespace

float FormesHud::petit(const UIContext& ui) { return std::max(13.0f, 11.5f / ui.s(1.0f)); }
float FormesHud::courant(const UIContext& ui) { return std::max(16.0f, 11.5f / ui.s(1.0f)); }
const Texture* FormesHud::scrollTexture() { return scroll().held.lock().get(); }

void FormesHud::setSheets(const outremonde::FormeSheets& s) {
    sheets_ = s;
    scrollTex_ = scroll().held.lock();
}

outremonde::FormeSheets FormesHud::loadSheets(ResourceManager& res) {
    outremonde::FormeSheets sheets{};
    {  // At each visit: the texture is the resources' of the Application that plays (never one of a closed window).
        Scroll& sc = scroll();
        sc.held = res.texture("sprites/objects/outremonde_parchemin.png");
        sc.tex = nullptr;
        sc.frames.clear();
        if (auto j = res.json("sprites/objects/outremonde_parchemin.json"); j && j->contains("frames") && (*j)["frames"].is_object())
            for (auto& [k, v] : (*j)["frames"].items())
                if (v.is_array() && v.size() == 4) sc.frames[k] = {v[0].get<float>(), v[1].get<float>(), v[2].get<float>(), v[3].get<float>()};
    }
    for (int i = 1; i < kFormes; ++i) {
        const outremonde::FormeInfo& info = formeInfo(static_cast<Forme>(i));
        if (info.ready) sheets[static_cast<size_t>(i)] = res.animation(std::string("animations/nova_") + info.id + ".json");
    }
    return sheets;
}

InputFrame FormesHud::frame(InputFrame f, const PlayerInput& in, const Player& p) {
    const uint32_t bit = 1u << InputFrame::kFormBit;
    // After a form taken with the mouse while the key was held: the key counts again once it has been let go.
    const bool keyHeld = in.held[static_cast<int>(Action::Form)];
    if (!keyHeld) mute_ = false;
    if (!mute_) f = f.withForm(in);
    const outremonde::FormeState& fs = p.formes();
    const bool open = fs.wheel;
    aim_ = outremonde::wheelPoint(in.move.x, in.move.y);
    // A direction pointed: the pointer left on a disc says nothing more until the mouse moves again (draw()).
    if (!open) keysAimed_ = false;
    else if (aim_ != Forme::Nova) keysAimed_ = true;
    // The direction of a form in this frame; Nova: none, and Form pressed again when another form is still pointed.
    const auto point = [&](Forme to) {
        const Vec2 d = formeInfo(to).dir;
        f.moveX = InputFrame::quantize(d.x);
        f.moveY = InputFrame::quantize(d.y);
        if (to == Forme::Nova && open && fs.point != 0) f.pressed |= bit;
    };
    const auto drop = [&] {
        phase_ = Phase::None;
        sticky_ = opened_ = false;
        mute_ = keyHeld;
    };
    if (tap_) {  // asked where the wheel cannot open: the simulation shows its refusal
        tap_ = false;
        if (!open) f.pressed |= bit;
    }
    if (phase_ == Phase::Point) {
        if (open && fs.point == static_cast<uint8_t>(pick_)) {
            // The simulation points it (seen in its own state): Form let go on it.
            point(pick_);
            f.held &= ~bit;
            f.pressed &= ~bit;
            f.released |= bit;
            drop();
        } else if (++wait_ > kMouseWait || (!open && !p.formeWheelAllowed())) {
            drop();  // a blow closed the wheel meanwhile: nothing changes
        } else {
            f.held |= bit;
            if (!open) f.pressed |= bit;
            point(pick_);
        }
        return f;
    }
    if (sticky_) {
        if (open) opened_ = true;
        if (!open && (opened_ || !p.formeWheelAllowed())) {
            // A blow closed it, or it cannot open here: the mouse lets go, the refusal shows.
            drop();
            f.pressed |= bit;
            return f;
        }
        f.held |= bit;
        if (!open) f.pressed |= bit;
    }
    // The form under the pointer is the one pointed (Form let go, or a click, takes it) — unless a direction is
    // held or was the last to point: the keyboard and the gamepad win over a pointer left on a disc (a direction
    // let go a step before the key would give the hand back to it).
    if (open && hover_ >= 0 && aim_ == Forme::Nova && !keysAimed_ && fs.owns(static_cast<Forme>(hover_))) point(static_cast<Forme>(hover_));
    return f;
}

void FormesHud::close(Forme on) {
    pick_ = on;
    phase_ = Phase::Point;
    wait_ = 0;
}

void FormesHud::askBadge(const Player& p) {
    if (phase_ != Phase::None) return;
    if (p.formes().wheel) {
        close(p.formes().current());  // clicked again: closed as it was
    } else if (sticky_) {
        sticky_ = opened_ = false;  // asked a moment ago, not open yet: dropped
    } else if (p.formeWheelAllowed()) {
        sticky_ = true;
        opened_ = false;
    } else {
        tap_ = true;  // nothing is armed: the simulation shows its refusal
    }
}

void FormesHud::askForme(const Player& p, Forme f) {
    if (phase_ == Phase::None && p.formes().wheel && f != Forme::Count && p.formes().owns(f)) close(f);
}

void FormesHud::askOutside(const Player& p) {
    if (phase_ == Phase::None && sticky_ && p.formes().wheel) close(p.formes().current());
}

void FormesHud::interrupt(const Player& p) {
    hover_ = -1;
    tap_ = false;
    if (p.formes().wheel) {
        close(p.formes().current());
        sticky_ = opened_ = false;
    } else {
        reset();
    }
}

std::string FormesHud::keysOf(const InputManager& in, bool byMouse) {
    if (byMouse) return "Cliquer une forme : la prendre · cliquer ailleurs : fermer la roue";
    return std::format("Direction : choisir · relâcher {} : prendre la forme · sans direction : Nova", Glyphs::keyAndButton(in, Action::Form));
}

std::string FormesHud::nameOf(Forme f, bool owned) { return owned ? formeInfo(f).name : "Forme inconnue"; }
std::string FormesHud::opensOf(Forme f, bool owned) {
    return owned ? std::string(formeInfo(f).opens) : std::string("À gagner sur un gardien de l'Outremonde.");
}
std::string FormesHud::limitOf(Forme f, bool owned) {
    const char* l = formeInfo(f).limit;
    return owned && l[0] ? std::string(l) : std::string();
}

FormesHud::Layout FormesHud::layout(UIContext& ui, Forme shown, bool owned, const std::string& keysText) {
    Layout l;
    const float W = ui.screenW(), H = ui.screenH();
    // The discs on a circle, the texts under it, one after the other (each measured).
    l.cell = std::min(ui.s(40), H * 0.055f);
    const float ring = l.cell * 3.4f;
    // The scroll: two rollers (16 texels high) across the panel, the sheet between them 10 texels in from each end
    // (the rollers' knobs stick out), its torn edges 10 more.
    l.zoom = scrollZoom(ui);
    const float padX = l.zoom * 20.0f + ui.s(6), roll = l.zoom * 16.0f;
    const float textW = std::min(W - ui.s(16) - padX * 2.0f, std::max(ring * 2.0f + l.cell * 2.6f, ui.s(520)));
    const std::string title = "FORMES DE NOVA";
    l.titleFont = ui.fitFont(title, FontFace::Bold, std::max(20.0f, 11.5f / ui.s(1.0f)), textW);
    const float titleH = ui.text().measure(title, FontFace::Bold, ui.s(l.titleFont)).y;
    const std::string name = nameOf(shown, owned);
    l.nameFont = ui.fitFont(name, FontFace::Bold, 24.0f, textW);
    // The room of the longest text of each line, whatever form is shown: the discs never move with the form
    // under the pointer (what is drawn is what the mouse is tested against).
    const float small = ui.s(petit(ui)), body = ui.s(courant(ui));
    float nameH = 0.0f, opensH = 0.0f, limitH = 0.0f, keysH = ui.text().measureWrapped(keysText, FontFace::Body, small, textW).y;
    for (int i = 0; i < kFormes; ++i)
        for (const bool own : {true, false}) {
            const Forme f = static_cast<Forme>(i);
            const std::string n = nameOf(f, own);
            nameH = std::max(nameH, ui.text().measure(n, FontFace::Bold, ui.s(ui.fitFont(n, FontFace::Bold, 24.0f, textW))).y);
            opensH = std::max(opensH, ui.text().measureWrapped(opensOf(f, own), FontFace::Body, body, textW).y);
            if (const std::string lim = limitOf(f, own); !lim.empty())
                limitH = std::max(limitH, ui.text().measureWrapped(lim, FontFace::Body, body, textW).y);
        }
    for (const bool byMouse : {true, false})
        keysH = std::max(keysH, ui.text().measureWrapped(keysOf(ui.input(), byMouse), FontFace::Body, small, textW).y);
    const float gap = ui.s(8), pad = roll + ui.s(8);
    const float wheelH = (ring + l.cell) * 2.0f;
    const float total = pad + titleH + gap + wheelH + gap + nameH + gap + opensH + (limitH > 0.0f ? gap + limitH : 0.0f) + gap + keysH + pad;
    const float panelW = textW + padX * 2.0f;
    l.panel = {(W - panelW) * 0.5f, std::max(ui.s(4), (H - total) * 0.5f), panelW, total};
    l.sheet = {l.panel.x + l.zoom * 10.0f, l.panel.y + roll * 0.5f, l.panel.w - l.zoom * 20.0f, l.panel.h - roll};
    float y = l.panel.y + pad;
    const float x = l.panel.x + padX;
    l.title = {x, y, textW, titleH};
    y += titleH + gap;
    l.centre = {W * 0.5f, y + wheelH * 0.5f};
    y += wheelH + gap;
    l.name = {x, y, textW, nameH};
    y += nameH + gap;
    l.opens = {x, y, textW, opensH};
    y += opensH;
    if (limitH > 0.0f) {
        y += gap;
        l.limit = {x, y, textW, limitH};
        y += limitH;
    }
    y += gap;
    l.keys = {x, y, textW, keysH};
    l.at[0] = l.centre;
    for (int i = 1; i < kFormes; ++i) l.at[static_cast<size_t>(i)] = l.centre + formeInfo(static_cast<Forme>(i)).dir * ring;
    return l;
}

void FormesHud::drawForme(UIContext& ui, Forme f, Vec2 c, float radius, bool owned, bool lit, float alpha) {
    HudArt art(ui.r(), ui.app().resources());
    Renderer& r = ui.r();
    const auto a8 = [&](float v) { return static_cast<uint8_t>(std::clamp(v * alpha, 0.0f, 255.0f)); };
    const AnimationSetPtr& set = sheets_[static_cast<size_t>(f)];
    const AnimationClip* clip = owned && set && set->texture ? set->clip("idle") : nullptr;
    if (const Scroll& sc = scroll(); sc.ok()) {
        // A medallion inked on the papyrus (its disc: 12.6 texels of its 32); a form still to win: a seal of wax.
        const float size = radius * 2.0f * 32.0f / 25.2f;
        piece(r, sc, clip ? (lit ? "sceau_lit" : "sceau") : "sceau_clos", c, size, Color{255, 255, 255, a8(255)});
        if (!clip && lit) art.ring(c, radius + ui.s(2), ui.s(2.0f), kTeal.withAlpha(a8(230)));
    } else {  // the scroll's file missing: plain discs
        art.dot(c, radius, Color{16, 14, 40, a8(lit ? 250.0f : 225.0f)});
        art.ring(c, radius, ui.s(lit ? 2.6f : 1.4f), lit ? kTeal.withAlpha(a8(255)) : Color{90, 86, 120, a8(200)});
    }
    if (!clip) return;
    // Its own sheet, standing, alive: the frame of its rest clip that the wheel's time gives.
    int frame = 0;
    if (const float total = clip->totalDuration(); total > 0.0f) {
        float t = std::fmod(time_, total);
        while (frame + 1 < clip->frameCount() && t >= clip->durations[static_cast<size_t>(frame)]) t -= clip->durations[static_cast<size_t>(frame++)];
    }
    const Rect src = set->frameRect(*clip, frame);
    // Whole pixels of the sheet: the largest whole zoom whose figure fits the disc.
    // (The figure fills the lower part of its frame: a frame as tall as the disc keeps the figure inside it.)
    const float zoom = std::max(1.0f, std::floor(radius * 2.0f / static_cast<float>(std::max(set->frameWidth, set->frameHeight))));
    const float w = static_cast<float>(set->frameWidth) * zoom, h = static_cast<float>(set->frameHeight) * zoom;
    // The figure stands in the lower half of its frame (pivot at its feet): centred on what it fills.
    const Rect dst{std::round(c.x - w * 0.5f), std::round(c.y + radius * 0.62f - h), w, h};
    r.drawTexture(*set->texture, &src, dst, Color{255, 255, 255, a8(255)});
}

void FormesHud::draw(UIContext& ui, const Player& p, const std::vector<Rect>& taken, bool allowed, bool badgeShown) {
    HudArt art(ui.r(), ui.app().resources());
    time_ += ui.dt();
    scroll().tex = scrollTex_.get();  // this HUD's parchment, for what it draws below
    badge_ = {};
    panel_ = {};
    wheelShown_ = false;
    hover_ = -1;
    const outremonde::FormeState& fs = p.formes();
    if (!fs.any()) {
        reset();
        pointer_ = 0.0f;
        return;
    }
    if (!allowed) interrupt(p);
    {  // The pointer shows a moment after the mouse moved (where it was when the visit opened is not a move).
        const InputManager& in = ui.input();
        if (!pointerSeen_) {
            pointerSeen_ = true;
            lastMouse_ = in.mousePos();
        }
        if (in.mouseMovedThisFrame() || in.mousePos() != lastMouse_ || in.mousePressed(1)) {
            lastMouse_ = in.mousePos();
            pointer_ = kPointerShow;
            mouseMoved();  // its pointer counts again
        } else {
            pointer_ = std::max(0.0f, pointer_ - ui.dt());
        }
    }
    const float W = ui.screenW(), H = ui.screenH();
    const Forme cur = fs.current();

    // ------------------------------------------------------------------ the badge: « Forme : Mini », how to change it
    if (badgeShown) {
        const std::string title = std::format("Forme : {}", formeInfo(cur).name);
        const std::string hint = Glyphs::keyAndButton(ui.input(), Action::Form) + " + direction";
        const float disc = ui.s(20), pad = ui.s(8), gap = ui.s(8);
        // Both lines at their size (never under the floor of the small texts): the label is as wide as the longer.
        const float titleFont = courant(ui), hintFont = petit(ui);
        const Vec2 ts = ui.text().measure(title, FontFace::Bold, ui.s(titleFont)), hs = ui.text().measure(hint, FontFace::Body, ui.s(hintFont));
        const float textW = std::max(ts.x, hs.x);
        const float w = pad + disc * 2.0f + gap + textW + pad, h = std::max(disc * 2.0f, ts.y + ui.s(2) + hs.y) + pad * 2.0f;
        // Its place: the first of these that nothing of the HUD touches (bottom left, as the mock-up; then up the left edge).
        const float m = ui.s(20);
        Rect box{m, H - m - h, w, h};
        for (int tries = 0; tries < 24; ++tries) {
            bool hit = false;
            for (const Rect& t : taken)
                if (t.w > 0.0f && t.h > 0.0f && t.expanded(ui.s(6)).intersects(box)) {
                    hit = true;
                    box.y = t.y - ui.s(6) - h - 1.0f;  // just over what is in the way
                }
            if (!hit || box.y < m) break;
        }
        if (box.y >= m) {
            bool hovered = false;
            const bool clicked = allowed && ui.mouseClick("om_forme_badge", box, &hovered);
            const float shake = fs.refused > 0.0f ? std::sin(fs.refused * 60.0f) * ui.s(3) : 0.0f;
            Rect drawn = box.translated({shake, 0.0f});
            const Scroll& sc = scroll();
            if (sc.ok()) {  // a label of the same papyrus: its two burnt ends, the strip between them
                const float k = drawn.h / 28.0f, end = 4.0f * k;
                const Color tint = fs.refused > 0.0f ? Color{255, 150, 165, 255} : (hovered ? Color::white() : Color{226, 220, 232, 255});
                ui.r().drawTexture(*sc.tex, &sc.at("etiq_g"), {drawn.x, drawn.y, end, drawn.h}, tint);
                for (float x = drawn.x + end; x < drawn.right() - end - 0.01f; x += 16.0f * k) {  // the strip, repeated
                    const float w = std::min(16.0f * k, drawn.right() - end - x);
                    const Rect part{sc.at("etiq_m").x, sc.at("etiq_m").y, w / k, 28.0f};
                    ui.r().drawTexture(*sc.tex, &part, {x, drawn.y, w, drawn.h}, tint);
                }
                ui.r().drawTexture(*sc.tex, &sc.at("etiq_d"), {drawn.right() - end, drawn.y, end, drawn.h}, tint);
            } else {
                art.panel(drawn, ui.s(8), Color{196, 180, 164, 240});
                art.rim(drawn, ui.s(8), fs.refused > 0.0f ? Color{255, 93, 115, 255} : kInk, ui.s(1.4f));
            }
            drawForme(ui, cur, {drawn.x + pad + disc, drawn.center().y}, disc, true, false, 1.0f);
            const float tx = drawn.x + pad + disc * 2.0f + gap;
            const float ty = drawn.center().y - (ts.y + ui.s(2) + hs.y) * 0.5f;
            ui.text().draw(title, {tx, ty}, style(ui, titleFont, kInk, FontFace::Bold));
            ui.text().draw(hint, {tx, ty + ts.y + ui.s(2)}, style(ui, hintFont, kInkSoft));
            badge_ = box;
            if (clicked) askBadge(p);
        }
    }

    // ------------------------------------------------------------------ the wheel, while the simulation holds it open
    if (!fs.wheel) return;
    wheelShown_ = true;
    Forme shown = static_cast<Forme>(fs.point);
    // A direction held towards a form she has not won: the wheel says so (the simulation points nothing).
    if (aim_ != Forme::Nova && !fs.owns(aim_)) shown = aim_;
    const std::string keys = keysOf(ui.input(), sticky_);
    // The mouse over a disc shows it (the frames point it); a click takes it. The discs stand at the same places
    // whatever form is shown (layout()).
    Layout l = layout(ui, shown, fs.owns(shown), keys);
    int hoveredForme = -1;
    if (allowed && ui.usingPointer())
        for (int i = 0; i < kFormes; ++i)
            if (distance(ui.input().mousePos(), l.at[static_cast<size_t>(i)]) <= l.cell) hoveredForme = i;
    // (A direction held wins over the pointer: what is shown is what the frames point.)
    if (hoveredForme >= 0 && aim_ == Forme::Nova && !keysAimed_ && static_cast<Forme>(hoveredForme) != shown) {
        shown = static_cast<Forme>(hoveredForme);
        l = layout(ui, shown, fs.owns(shown), keys);
    }
    hover_ = hoveredForme;
    panel_ = l.panel;
    const bool shownOwned = fs.owns(shown);
    art.flat({0, 0, W, H}, 0.0f, Color{6, 6, 18, 120});
    const Scroll& sc = scroll();
    if (sc.ok()) {
        // The papyrus unrolled between its two rollers, the rose of the forms inked on it.
        Renderer& r = ui.r();
        const float z = l.zoom, edge = 10.0f * z, roll = 16.0f * z, cap = 18.0f * z;
        tiled(r, *sc.tex, sc.at("fibre"), {l.sheet.x + edge, l.sheet.y, l.sheet.w - edge * 2.0f, l.sheet.h}, z);
        tiled(r, *sc.tex, sc.at("bord_g"), {l.sheet.x, l.sheet.y, edge, l.sheet.h}, z);
        tiled(r, *sc.tex, sc.at("bord_d"), {l.sheet.right() - edge, l.sheet.y, edge, l.sheet.h}, z);
        for (const float y : {l.panel.y, l.panel.bottom() - roll}) {
            art.flat({l.sheet.x + edge * 0.5f, y == l.panel.y ? y + roll : y - 3.0f * z, l.sheet.w - edge, 3.0f * z}, 0.0f, Color{20, 12, 34, 70});  // its shadow on the sheet
            tiled(r, *sc.tex, sc.at("rouleau_m"), {l.panel.x + cap, y, l.panel.w - cap * 2.0f, roll}, z);
            r.drawTexture(*sc.tex, &sc.at("rouleau_g"), {l.panel.x, y, cap, roll});
            r.drawTexture(*sc.tex, &sc.at("rouleau_d"), {l.panel.right() - cap, y, cap, roll});
        }
        const float ring = distance(l.at[1], l.centre);
        piece(r, sc, "rose", l.centre, ring * 2.0f * 112.0f / 80.0f);  // its medallions: 40 texels from its centre
    } else {
        art.panel(l.panel, ui.s(12), Color{196, 180, 164, 245});
        art.rim(l.panel, ui.s(12), kInk, ui.s(1.4f));
    }
    ui.text().draw("FORMES DE NOVA", {l.title.center().x, l.title.y}, style(ui, l.titleFont, kInk, FontFace::Bold, Align::Center));
    for (int i = 0; i < kFormes; ++i) {
        const Forme f = static_cast<Forme>(i);
        const bool lit = f == shown;
        drawForme(ui, f, l.at[static_cast<size_t>(i)], l.cell, fs.owns(f), lit, 1.0f);
        if (f != cur) continue;  // the form she is in: its mark of gold leaf (17.2 texels of its 40 around the disc's 12.6)
        if (sc.ok()) piece(ui.r(), sc, "sceau_ici", l.at[static_cast<size_t>(i)], (l.cell + ui.s(5)) * 2.0f * 40.0f / 34.4f);
        else art.ring(l.at[static_cast<size_t>(i)], l.cell + ui.s(4), ui.s(1.6f), kGold);
    }
    ui.text().draw(nameOf(shown, shownOwned), {l.name.center().x, l.name.y}, style(ui, l.nameFont, kInk, FontFace::Bold, Align::Center));
    ui.labelWrapped(opensOf(shown, shownOwned), l.opens.pos(), l.opens.w, courant(ui), shownOwned ? kInkGreen : kInkSoft);
    if (const std::string lim = limitOf(shown, shownOwned); !lim.empty()) ui.labelWrapped(lim, l.limit.pos(), l.limit.w, courant(ui), kInkRed);
    ui.labelWrapped(keys, l.keys.pos(), l.keys.w, petit(ui), kInkSoft);
    if (!allowed || !ui.input().mousePressed(1)) return;
    const Vec2 m = ui.input().mousePos();
    if (hoveredForme >= 0) askForme(p, static_cast<Forme>(hoveredForme));
    else if (!(badge_.w > 0.0f && badge_.contains(m))) askOutside(p);  // anywhere else, the scroll included (the badge closes it itself, at the click's end)
}

}  // namespace cosmic
