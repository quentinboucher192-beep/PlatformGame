#include "ui/screens/CoopLobbyParts.h"

#include <algorithm>
#include <optional>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/I18n.h"
#include "engine/rendering/Renderer.h"
#include "ui/online/RaidWidgets.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/widgets/UIContext.h"

namespace cosmic::coopui {

namespace {

const Color kSoft{185, 191, 230, 255};

/// Width of `t` at `size` (scaled), translated as drawn unless a player's words.
float width(UIContext& ui, const std::string& t, FontFace face, float size, bool verbatim) {
    std::optional<i18n::Verbatim> words;
    if (verbatim) words.emplace();
    return ui.text().measure(t, face, ui.s(size)).x;
}

/// Draws `t` from `pos` (left, middle) at `size` in `room`: smaller (down to 75 %), then shortened.
void line(UIContext& ui, const std::string& t, Vec2 pos, float size, float room, Color c, FontFace face, bool verbatim) {
    if (room <= 1.0f || t.empty()) return;
    std::optional<i18n::Verbatim> words;
    if (verbatim) words.emplace();
    const float fs = ui.fitFont(t, face, size, room, 0.75f);
    ui.label(ui.elide(t, face, fs, room), pos, fs, c, Align::Left, face, VAlign::Middle);
}

}  // namespace

bool segmented(UIContext& ui, const std::string& name, const Rect& r, const std::vector<std::string>& labels, int& active, bool enabled) {
    if (labels.empty()) return false;
    const int n = static_cast<int>(labels.size());
    const float gap = ui.s(6);
    const float w = (r.w - gap * static_cast<float>(n - 1)) / static_cast<float>(n);
    bool changed = false;
    for (int i = 0; i < n; ++i) {
        UIContext::ButtonStyle st;
        st.small = true;
        st.selected = i == active;
        st.enabled = enabled;
        st.fontSize = ui.fitFont(labels[static_cast<size_t>(i)], FontFace::Bold, 16, w - ui.s(20), 0.6f);
        const Rect b{r.x + static_cast<float>(i) * (w + gap), r.y, w, r.h};
        if (cframe::button(ui, name + std::to_string(i), b, ui.elide(labels[static_cast<size_t>(i)], FontFace::Bold, st.fontSize, w - ui.s(20)), st) &&
            i != active) {
            active = i;
            changed = true;
        }
    }
    return changed;
}

// ------------------------------------------------------------------ a room's line

std::string roomPlaces(const RoomLine& l) {
    if (l.started) return "en cours";
    return std::to_string(l.players) + "/" + std::to_string(l.maxPlayers) + " joueurs";
}

std::string roomDetail(const RoomLine& l) {
    std::string d;
    auto add = [&d](const std::string& part) {
        if (!part.empty()) d += (d.empty() ? "" : " · ") + part;
    };
    if (l.community) add(l.version > 0 ? "Communauté v" + std::to_string(l.version) : std::string("Communauté"));
    if (l.showMode) add(coopModeLabel(l.extreme));
    if (l.started) add("partie commencée : revenir");
    add(l.why);
    return d;
}

RoomLineLayout layoutRoomLine(UIContext& ui, const Rect& row, const RoomLine& l) {
    RoomLineLayout out;
    const float x = row.x + ui.s(14), right = row.right() - ui.s(12);
    const float y1 = row.y + row.h * 0.3f, y2 = row.y + row.h * 0.72f;
    // The places at the right of the first line, then the host in what is left.
    const std::string places = roomPlaces(l);
    const float pw = std::min(width(ui, places, FontFace::Bold, 14, false) + ui.s(18), (right - x) * 0.4f);
    out.places = {right - pw, y1 - ui.s(11), pw, ui.s(22)};
    out.host = {x, y1 - ui.s(11), std::max(0.0f, out.places.x - ui.s(10) - x), ui.s(22)};
    out.hostSize = std::max(13.5f, ui.fitFont(l.host, FontFace::Bold, 18, out.host.w, 0.75f));
    // The second line: the level's title, then its detail; the detail keeps at most 60 % when both are long.
    const std::string detail = roomDetail(l);
    const float room = right - x;
    const float sep = detail.empty() ? 0.0f : width(ui, " · ", FontFace::Body, 15, false);
    float dw = detail.empty() ? 0.0f : width(ui, detail, FontFace::Body, 15, false);
    float tw = width(ui, l.title, FontFace::Body, 15, l.titleTheirs);
    if (tw + sep + dw > room) {
        dw = std::min(dw, std::max(room * 0.6f, room - sep - tw));
        tw = std::max(0.0f, room - sep - dw);
    }
    out.title = {x, y2 - ui.s(10), tw, ui.s(20)};
    out.detail = {x + tw + sep, y2 - ui.s(10), detail.empty() ? 0.0f : std::max(0.0f, std::min(dw, right - (x + tw + sep))), ui.s(20)};
    return out;
}

bool drawRoomLine(UIContext& ui, const std::string& name, const Rect& row, const RoomLine& l) {
    HudArt art(ui.r(), ui.app().resources());
    bool hovered = false, clicked = false;
    if (l.enabled) clicked = ui.hotspot(name, row, &hovered);
    const bool lit = l.enabled && (hovered || ui.focused(name));
    art.panel(row, ui.s(8), !l.enabled ? Color{18, 20, 34, 210} : lit ? Color{36, 56, 96, 240} : Color{16, 24, 46, 220});
    if (lit) art.rim(row, ui.s(8), ui.theme().accent, std::max(1.0f, ui.s(1.5f)));
    const RoomLineLayout L = layoutRoomLine(ui, row, l);
    line(ui, l.host.empty() ? std::string("Un joueur") : l.host, {L.host.x, L.host.center().y}, L.hostSize, L.host.w, l.enabled ? ui.theme().text : ui.theme().textDim,
         FontFace::Bold, !l.host.empty());
    {
        const std::string places = roomPlaces(l);
        art.panel(L.places, ui.s(8), l.started ? Color{70, 52, 20, 255} : Color{31, 60, 94, 255});
        const float fs = ui.fitFont(places, FontFace::Bold, 14, L.places.w - ui.s(10), 0.75f);
        ui.label(ui.elide(places, FontFace::Bold, fs, L.places.w - ui.s(10)), L.places.center(), fs, Color{238, 240, 255, 255}, Align::Center, FontFace::Bold,
                 VAlign::Middle);
    }
    line(ui, l.title, {L.title.x, L.title.center().y}, 15, L.title.w, kSoft, FontFace::Body, l.titleTheirs);
    const std::string detail = roomDetail(l);
    if (!detail.empty() && L.detail.w > ui.s(8)) {
        const float sepX = L.title.right();
        ui.label(" · ", {sepX, L.detail.center().y}, 15, kSoft, Align::Left, FontFace::Body, VAlign::Middle);
        line(ui, detail, {L.detail.x, L.detail.center().y}, 15, L.detail.w, l.why.empty() ? kSoft : ui.theme().warm, FontFace::Body, false);
    }
    return clicked && l.enabled;
}

bool onlineId(const std::string& s) {
    if (s.size() != 36) return false;
    for (char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || c == '-')) return false;
    return true;
}

RoomLine invitationLine(const Json& v) {
    RoomLine line;
    line.host = jstr(v.value("host", Json::object()), "username");
    line.title = jstr(v, "title");
    line.community = onlineId(jstr(v, "level"));
    line.titleTheirs = line.community;  // a community level's title: its author's words
    line.players = jget<int>(v, "players", 0);
    line.maxPlayers = jget<int>(v, "max_players", 3);
    line.started = jget<bool>(v, "started", false);
    return line;
}

std::vector<std::string> waitingInvites(const Json& lobby) {
    std::vector<std::string> out;
    if (!lobby.is_object()) return out;
    const Json seats = jfield(lobby, "seats", Json::array());
    for (const auto& j : jfield(lobby, "invited", Json::array())) {
        if (!j.is_string() || !onlineId(j.get<std::string>())) continue;
        const std::string id = j.get<std::string>();
        bool seated = false;
        if (seats.is_array())
            for (const auto& s : seats) seated = seated || jstr(s, "account") == id;
        if (!seated && std::find(out.begin(), out.end(), id) == out.end()) out.push_back(id);
    }
    return out;
}

bool mayChangeRoomLevel(bool online, bool connected, const Json& lobby, int seat, bool admin) {
    if (!online || !connected || !lobby.is_object() || jget<bool>(lobby, "started", false)) return false;
    return seat == 0 || (seat > 0 && admin);
}

Json roomLevelPatch(const coopnet::RoomLevel& l) {
    Json level = {{"source", l.community() ? "community" : "campaign"}, {"id", l.id}, {"hash", l.hash}, {"title", l.title}};
    if (l.community()) level["version"] = l.version;
    return Json{{"level", level}};
}

// ------------------------------------------------------------------ an administrator's invitation to a test

TestCardLayout layoutTestCard(UIContext& ui, const Rect& card, const TestCard& c) {
    TestCardLayout out;
    const float in = ui.s(14), x = card.x + in, w = card.w - in * 2.0f;
    const float sw = std::min(w * 0.4f, width(ui, c.state, FontFace::Bold, 14, false) + ui.s(4));
    out.state = {card.right() - in - sw, card.y + in, sw, ui.s(22)};
    out.title = {x, card.y + in, std::max(0.0f, out.state.x - ui.s(12) - x), ui.s(22)};
    const float bh = ui.s(40), by = card.bottom() - ui.s(12) - bh;
    out.what = {x, out.title.bottom() + ui.s(6), w, std::max(0.0f, by - ui.s(8) - (out.title.bottom() + ui.s(6)))};
    if (c.accepted) {
        out.accept = {x, by, w, bh};
        out.decline = {};
    } else {
        const float gap = ui.s(10), bw = (w - gap) * 0.5f;
        out.accept = {x, by, bw, bh};
        out.decline = {x + bw + gap, by, bw, bh};
    }
    return out;
}

TestAnswer drawTestCard(UIContext& ui, const std::string& name, const Rect& card, const TestCard& c) {
    HudArt art(ui.r(), ui.app().resources());
    art.panel(card, ui.s(10), Color{22, 28, 60, 255});
    art.rim(card, ui.s(10), raidui::kGold.withAlpha(160), std::max(1.0f, ui.s(1.0f)));
    const TestCardLayout L = layoutTestCard(ui, card, c);
    // « Test d'Asterion · <administrator> » (0305: or « Test de L'Horloger »; the name never translated), the time left at the right.
    {
        const std::string& head = c.head;
        const float hw = std::min(width(ui, head, FontFace::Bold, 17, false), L.title.w);
        line(ui, head, {L.title.x, L.title.center().y}, 17, hw, raidui::kGold, FontFace::Bold, false);
        const float sep = width(ui, " · ", FontFace::Bold, 17, false);
        const float room = L.title.right() - (L.title.x + hw + sep);
        if (room > ui.s(20)) {
            ui.label(" · ", {L.title.x + hw, L.title.center().y}, 17, raidui::kGold, Align::Left, FontFace::Bold, VAlign::Middle);
            line(ui, c.admin.empty() ? std::string("Un administrateur") : c.admin, {L.title.x + hw + sep, L.title.center().y}, 17, room, ui.theme().text,
                 FontFace::Bold, !c.admin.empty());
        }
    }
    line(ui, c.state, {L.state.x, L.state.center().y}, 14, L.state.w, c.open ? raidui::kGold : Color{255, 106, 106, 255}, FontFace::Bold, false);
    {
        const int lines = std::max(1, static_cast<int>(L.what.h / ui.s(20)));
        const auto wrapped = raidui::wrap(ui, c.what, FontFace::Body, 14, L.what.w, std::min(lines, 2));
        raidui::drawLines(ui, wrapped, {L.what.x, L.what.y}, 14, ui.s(20), kSoft);
    }
    TestAnswer a = TestAnswer::None;
    UIContext::ButtonStyle ok;
    ok.primary = true;
    ok.small = true;
    ok.enabled = !c.busy && c.open;
    const std::string okT = c.accepted ? "Revenir dans le test" : "Accepter et rejoindre";
    ok.fontSize = ui.fitFont(okT, FontFace::Bold, 18, L.accept.w - ui.s(20), 0.6f);
    if (cframe::button(ui, name + "/accept", L.accept, ui.elide(okT, FontFace::Bold, ok.fontSize, L.accept.w - ui.s(20)), ok)) a = TestAnswer::Accept;
    if (!c.accepted) {
        UIContext::ButtonStyle no;
        no.small = true;
        no.enabled = !c.busy && c.open;
        no.fontSize = ui.fitFont("Refuser", FontFace::Bold, 18, L.decline.w - ui.s(20), 0.6f);
        if (cframe::button(ui, name + "/decline", L.decline, "Refuser", no)) a = TestAnswer::Decline;
    }
    return a;
}

// ------------------------------------------------------------------ « Inviter un ami »

FriendRow friendRow(UIContext& ui, const Rect& row, bool invited) {
    FriendRow out;
    if (!invited) {
        out.item = row;
        return out;
    }
    const float cw = std::min(std::max(ui.s(190), width(ui, "Annuler l'invitation", FontFace::Bold, 16, false) + ui.s(36)), row.w * 0.45f);
    out.cancel = {row.right() - cw, row.y + ui.s(8), cw, std::max(ui.s(24), row.h - ui.s(16))};
    out.item = {row.x, row.y, std::max(0.0f, out.cancel.x - ui.s(10) - row.x), row.h};
    return out;
}

// ------------------------------------------------------------------ the level picker

void drawPlanetHeading(UIContext& ui, const Rect& r, const std::string& planet) {
    HudArt art(ui.r(), ui.app().resources());
    const float fs = ui.fitFont(planet, FontFace::Bold, 17, r.w * 0.6f, 0.75f);
    const std::string shown = ui.elide(planet, FontFace::Bold, fs, r.w * 0.6f);
    ui.label(shown, {r.x + ui.s(4), r.center().y}, fs, raidui::kSky, Align::Left, FontFace::Bold, VAlign::Middle);
    const float tw = ui.text().measure(shown, FontFace::Bold, ui.s(fs)).x;
    const float lx = r.x + ui.s(4) + tw + ui.s(12);
    if (lx < r.right() - ui.s(10)) art.flat({lx, r.center().y, r.right() - lx, std::max(1.0f, ui.s(1.0f))}, 0.0f, Color{57, 67, 122, 255});
}

Rect levelRowTag(UIContext& ui, const Rect& r, const std::string& tag) {
    if (tag.empty()) return {};
    const float w = ui.text().measure(tag, FontFace::Bold, ui.s(13)).x + ui.s(18);
    const float h = ui.s(24);
    return {r.right() - ui.s(12) - w, r.y + r.h * 0.3f - h * 0.5f, w, h};
}

bool drawLevelRow(UIContext& ui, const std::string& name, const Rect& r, const CoopPickRow& row, bool selected, bool theirs, const std::string& tag) {
    HudArt art(ui.r(), ui.app().resources());
    bool hovered = false, clicked = false;
    if (!row.locked) clicked = ui.hotspot(name, r, &hovered);
    const bool lit = !row.locked && (hovered || ui.focused(name));
    Color bg = row.locked ? Color{14, 16, 30, 210} : selected ? Color{30, 70, 90, 235} : Color{16, 24, 46, 220};
    if (lit) bg = Color{36, 56, 96, 240};
    art.panel(r, ui.s(8), bg);
    if (selected || lit) art.rim(r, ui.s(8), ui.theme().accent.withAlphaF(selected ? 0.85f : 0.6f), std::max(1.0f, ui.s(1.5f)));
    if (row.extreme) art.panel({r.x + ui.s(4), r.y + ui.s(8), ui.s(4), r.h - ui.s(16)}, ui.s(2), Color{255, 93, 143, 255});
    float x = r.x + ui.s(18);
    // A locked level: a small padlock before its name.
    if (row.locked) {
        const float lw = ui.s(14), lh = ui.s(11);
        const Rect body{x, r.y + r.h * 0.3f - lh * 0.5f + ui.s(3), lw, lh};
        art.rim({body.x + ui.s(3), body.y - ui.s(7), lw - ui.s(6), ui.s(10)}, ui.s(4), ui.theme().textDim, std::max(1.0f, ui.s(1.5f)));
        art.panel(body, ui.s(2), ui.theme().textDim);
        x += lw + ui.s(10);
    }
    const float room = r.right() - ui.s(12) - x;
    // 2.145: the tag at the right of the first line, the name shortened before it.
    const Rect tagRect = levelRowTag(ui, r, tag);
    if (!tagRect.empty()) {
        art.panel(tagRect, ui.s(8), ui.theme().accent.withAlpha(60));
        art.rim(tagRect, ui.s(8), ui.theme().accent, std::max(1.0f, ui.s(1.0f)));
        ui.label(tag, tagRect.center(), 13, ui.theme().text, Align::Center, FontFace::Bold, VAlign::Middle);
    }
    const float nameRoom = tagRect.empty() ? room : tagRect.x - ui.s(10) - x;
    line(ui, row.title, {x, r.y + r.h * 0.3f}, 20, nameRoom, row.locked ? ui.theme().textDim : ui.theme().text, FontFace::Bold, theirs);
    // The second line: « par <author> · » (a community level), then its version, mode, lock.
    float sx = x;
    if (!row.author.empty()) {
        const std::string by = "par";
        const float bw = width(ui, by + " ", FontFace::Body, 15, false);
        if (bw < room) {
            ui.label(by, {sx, r.y + r.h * 0.72f}, 15, kSoft, Align::Left, FontFace::Body, VAlign::Middle);
            sx += bw;
            const float aw = std::min(width(ui, row.author, FontFace::Body, 15, true), (r.right() - ui.s(12) - sx) * 0.5f);
            line(ui, row.author, {sx, r.y + r.h * 0.72f}, 15, aw, kSoft, FontFace::Body, true);
            sx += aw;
            const float sep = width(ui, " · ", FontFace::Body, 15, false);
            ui.label(" · ", {sx, r.y + r.h * 0.72f}, 15, kSoft, Align::Left, FontFace::Body, VAlign::Middle);
            sx += sep;
        }
    }
    line(ui, row.sub, {sx, r.y + r.h * 0.72f}, 15, r.right() - ui.s(12) - sx, row.locked ? ui.theme().warm : kSoft, FontFace::Body, false);
    return clicked && !row.locked;
}

}  // namespace cosmic::coopui
