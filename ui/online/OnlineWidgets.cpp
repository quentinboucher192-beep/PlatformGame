#include "ui/online/OnlineWidgets.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "game/online/Clans.h"
#include "game/GameServices.h"
#include "game/online/OnlineSession.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/Thumbnail.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

OnlineUi::OnlineUi(GameServices& g) : g_(g) {
    countries_.load(Paths::dataDir() / "online" / "country_codes.json", Paths::dataDir() / "online" / "flags.json");
    countryMap_.load(Paths::assetsDir() / "online" / "earth_countries.png");
    if (auto j = FileUtil::loadJson(Paths::dataDir() / "online" / "avatars.json")) avatarNames_ = (*j).value("avatars", Json::array());
}

std::string OnlineUi::countryName(const std::string& code) const {
    if (const CountryInfo* c = countries_.find(code)) return c->nameFr;
    return code;
}

void OnlineUi::drawFlag(const std::string& code, const Rect& dst, float alpha) const {
    auto tex = g_.app.resources().texture("online/flags.png", false);
    if (!tex) return;
    const CountryInfo* c = countries_.find(code);
    int cell = c ? c->flagCell : 0;
    int cols = countries_.flagColumns();
    Rect src{static_cast<float>((cell % cols) * countries_.flagCellW()), static_cast<float>((cell / cols) * countries_.flagCellH()),
             static_cast<float>(countries_.flagCellW()), static_cast<float>(countries_.flagCellH())};
    g_.app.renderer().drawTexture(*tex, &src, dst, Color::white().withAlphaF(alpha));
}

std::string OnlineUi::avatarName(int i) const {
    if (i >= 0 && i < static_cast<int>(avatarNames_.size())) return jstr(avatarNames_[static_cast<size_t>(i)], "name_fr");
    return {};
}

void OnlineUi::drawAvatar(const std::string& avatar, const std::string& playerId, const Rect& dst) {
    drawAvatarImage(avatar, playerId, dst);
    if (!avatarsOpenProfile || playerId.empty()) return;
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    bool hovered = false;
    char key[96];
    std::snprintf(key, sizeof key, "avatar/%s/%d/%d", playerId.c_str(), static_cast<int>(dst.x), static_cast<int>(dst.y));
    if (ui.mouseClick(key, dst, &hovered)) g_.app.pushScene(makePlayerProfile(g_, playerId));
    if (hovered) art.rim(dst.expanded(ui.s(2)), dst.w * 0.5f, ui.theme().accent, std::max(1.0f, ui.s(2)));
}

void OnlineUi::drawAvatarImage(const std::string& avatar, const std::string& playerId, const Rect& dst) {
    if (avatar == "custom" && !playerId.empty() && g_.settings.online.bandwidth > 0) {
        auto it = customAvatars_.find(playerId);
        if (it != customAvatars_.end() && it->second) {
            g_.app.renderer().drawTexture(*it->second, nullptr, dst);
            return;
        }
        if (!requested_.count(playerId)) {
            requested_.insert(playerId);
            std::weak_ptr<int> alive = life_;
            g_.online.getBinary("/api/v1/players/" + playerId + "/avatar", [this, alive, playerId](const HttpResponse& r) {
                if (!alive.lock() || r.networkFailure() || r.status != 200 || r.body.size() > 64 * 1024) return;
                std::vector<uint8_t> png(r.body.begin(), r.body.end());
                customAvatars_[playerId] = textureFromPng(g_, png);
            });
        }
    }
    int index = 0;
    if (avatar.size() == 9 && avatar.rfind("avatar_", 0) == 0) index = std::clamp(std::atoi(avatar.c_str() + 7) - 1, 0, 15);
    auto tex = g_.app.resources().texture("online/avatars.png", false);
    if (!tex) return;
    Rect src{static_cast<float>((index % 4) * 128), static_cast<float>((index / 4) * 128), 128, 128};
    g_.app.renderer().drawTexture(*tex, &src, dst);
}

Color OnlineUi::statusColor(RecordStatus s) {
    switch (s) {
        case RecordStatus::Local: return {140, 160, 185, 255};
        case RecordStatus::Pending: return {255, 179, 71, 255};
        case RecordStatus::Verified: return {120, 230, 140, 255};
        case RecordStatus::Rejected: return {255, 77, 109, 255};
    }
    return {140, 160, 185, 255};
}

float OnlineUi::statusChipWidth(RecordStatus s, float height) const {
    return g_.ui.text().measure(recordStatusLabel(s), FontFace::Bold, height * 0.62f).x + height;
}

void OnlineUi::drawStatusChip(RecordStatus s, Vec2 pos, float height) const {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    std::string text = recordStatusLabel(s);
    float w = statusChipWidth(s, height);
    Rect r{pos.x, pos.y, w, height};
    Color c = statusColor(s);
    art.panel(r, height * 0.5f, c.withAlphaF(0.18f));
    art.rim(r, height * 0.5f, c.withAlphaF(0.85f), std::max(1.0f, ui.s(1.2f)));
    ui.label(text, r.center(), height * 0.62f / ui.scale(), c, Align::Center, FontFace::Bold, VAlign::Middle);
}

OnlineUi::ConnectionText OnlineUi::fitConnectionText(UIContext& ui, const std::string& label, float textRoom) {
    ConnectionText t;
    if (label.empty() || textRoom <= 0.0f) return t;
    t.size = ui.fitFont(label, FontFace::Body, 17, textRoom, 0.75f);
    t.text = ui.elide(label, FontFace::Body, t.size, textRoom);
    return t;
}

float OnlineUi::defaultConnectionTextRoom(UIContext& ui) { return ui.s(240) - ui.s(12) - ui.s(12); }

void OnlineUi::drawConnection(Vec2 pos, float room) const {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    OnlineState st = g_.online.state();
    Color c = st == OnlineState::Online ? Color{120, 230, 140, 255}
              : st == OnlineState::Connecting ? Color{255, 179, 71, 255}
              : st == OnlineState::Offline ? Color{255, 77, 109, 255}
                                           : Color{140, 160, 185, 255};
    float pulse = st == OnlineState::Connecting ? 0.5f + 0.5f * std::sin(ui.time() * 6.0f) : 1.0f;
    ui.r().drawGlow(pos, ui.s(12), c.withAlphaF(0.5f * pulse));
    art.dot(pos, ui.s(5), c.withAlphaF(pulse));
    // 2.72: « En ligne - 25ms » once a round trip was measured (never a guess), else unchanged.
    std::string label = connectionLabel(st, g_.online.latencyMs());
    if (st == OnlineState::Online && g_.online.syncing()) label += " · synchronisation…";
    const float textRoom = room > 0.0f ? room - ui.s(12) : defaultConnectionTextRoom(ui);
    const ConnectionText t = fitConnectionText(ui, label, textRoom);
    if (!t.text.empty()) ui.label(t.text, {pos.x + ui.s(12), pos.y}, t.size, ui.theme().text, Align::Left, FontFace::Body, VAlign::Middle);
}

std::string OnlineUi::displayName(const std::string& name, int rank, bool me) const {
    if (me || g_.settings.online.showPseudonyms) return name;
    return rank > 0 ? "Joueur n°" + std::to_string(rank) : "Joueur";
}

std::string OnlineUi::displayName(const Json& player, int rank, bool me) const {
    if (me || g_.settings.online.showPseudonyms) return clans::taggedName(player);
    return displayName(jstr(player, "username"), rank, me);
}

void OnlineUi::clanTagLink(const std::string& key, const Json& player, const std::string& shown, Vec2 left, float size, FontFace face, float room) {
    const std::string tag = player.is_object() ? jstr(player, "clan_tag") : std::string();
    if (tag.empty()) return;
    const std::string bracket = clans::bracket(tag);
    if (shown.compare(0, bracket.size(), bracket) != 0) return;
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    float w;
    {
        i18n::Verbatim words;  // a tag is never translated
        w = std::min(ui.text().measure(bracket, face, ui.s(size)).x, room);
    }
    if (w < ui.s(8)) return;
    const float h = ui.s(size) * 1.25f;
    const Rect r{left.x, left.y - h * 0.5f, w, h};
    bool hovered = false;
    if (ui.mouseClick("clantag/" + key, r, &hovered)) g_.app.pushScene(makeClanByTag(g_, tag));
    if (hovered) art.flat({r.x, left.y + ui.s(size) * 0.55f, r.w, std::max(1.0f, ui.s(1.5f))}, 0.0f, Color{255, 210, 122, 255});
}

bool OnlineUi::countryPicker(const std::string& id, const Rect& area, std::string& filter, std::string& code) {
    UIContext& ui = g_.ui;
    ui.pushId(id);
    ui.textField("filter", {area.x, area.y, area.w, ui.s(36)}, filter, "Rechercher un pays…", 40);
    std::string f;
    for (char c : filter) f.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    std::vector<const CountryInfo*> shown;
    for (const auto& c : countries_.all()) {
        std::string n;
        for (char ch : c.nameFr) n.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
        std::string cc;
        for (char ch : c.code) cc.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
        if (f.empty() || n.find(f) != std::string::npos || cc == f) shown.push_back(&c);
    }
    Rect view{area.x, area.y + ui.s(44), area.w, area.h - ui.s(44)};
    float rowH = ui.s(36);
    ui.beginScroll("list", view, shown.size() * (rowH + ui.s(4)));
    float y = view.y - ui.scrollOffset();
    bool picked = false;
    for (const CountryInfo* c : shown) {
        Rect row{view.x, y, view.w - ui.s(12), rowH};
        if (row.bottom() >= view.y && row.y <= view.bottom()) {
            if (ui.listItem(c->code, row, "", c->code == code)) {
                code = c->code;
                picked = true;
            }
            drawFlag(c->code, {row.x + ui.s(12), row.center().y - ui.s(9), ui.s(24), ui.s(18)});
            ui.label(c->nameFr, {row.x + ui.s(46), row.center().y}, 17, ui.theme().text, Align::Left, FontFace::Body, VAlign::Middle);
        } else {
            ui.listItem(c->code, row, "", false);
        }
        y += rowH + ui.s(4);
    }
    ui.endScroll();
    ui.popId();
    return picked;
}

bool OnlineUi::avatarPicker(const std::string& id, const Rect& area, std::string& avatar) {
    UIContext& ui = g_.ui;
    ui.pushId(id);
    int cols = 8;
    float cell = std::min(area.w / cols, area.h / 2.0f);
    bool picked = false;
    for (int i = 0; i < 16; ++i) {
        char name[16];
        std::snprintf(name, sizeof(name), "avatar_%02d", i + 1);
        Rect r{area.x + (i % cols) * cell, area.y + (i / cols) * cell, cell - ui.s(6), cell - ui.s(6)};
        UIContext::ButtonStyle st;
        st.selected = avatar == name;
        st.small = true;
        if (ui.button(name, r, "", st)) {
            avatar = name;
            picked = true;
        }
        drawAvatar(name, "", r.expanded(-ui.s(4)));
    }
    ui.popId();
    return picked;
}

float OnlineUi::countPillWidth(UIContext& ui, int count, float height, float fontSize) {
    std::string t = count > 99 ? "99+" : std::to_string(std::max(0, count));
    return std::max(ui.s(height), ui.text().measure(t, FontFace::Bold, ui.s(fontSize)).x + ui.s(height * 0.5f));
}

float OnlineUi::countPill(UIContext& ui, float right, float cy, int count, Color fill, Color text, float height, float fontSize) {
    HudArt art(ui.r(), ui.app().resources());
    std::string t = count > 99 ? "99+" : std::to_string(std::max(0, count));
    float w = countPillWidth(ui, count, height, fontSize);
    Rect b{right - w, cy - ui.s(height) * 0.5f, w, ui.s(height)};
    art.panel(b, b.h * 0.5f, fill);
    ui.label(t, b.center(), fontSize, text, Align::Center, FontFace::Bold, VAlign::Middle);
    return b.x;
}

std::string OnlineUi::ageText(double seconds) {
    if (seconds < 90) return "à l'instant";
    if (seconds < 3600) return "il y a " + std::to_string(static_cast<int>(seconds / 60)) + " min";
    if (seconds < 86400) return "il y a " + std::to_string(static_cast<int>(seconds / 3600)) + " h";
    return "il y a " + std::to_string(static_cast<int>(seconds / 86400)) + " j";
}

std::string OnlineUi::ageOf(const std::string& iso) {
    auto t = parseIsoUtc(iso);
    if (!t) return {};
    double secs = std::chrono::duration<double>(std::chrono::system_clock::now() - *t).count();
    return ageText(std::max(0.0, secs));
}

Color presenceDotColor(const std::string& presence) {
    if (presence == "online") return {72, 220, 120, 255};
    if (presence == "away") return {255, 176, 60, 255};
    if (presence == "hidden") return {150, 156, 176, 255};
    return {120, 128, 150, 255};
}

std::string presenceLabel(const std::string& presence, bool capital) {
    if (presence == "online") return capital ? "En ligne" : "en ligne";
    if (presence == "away") return capital ? "Absent" : "absent";
    if (presence == "hidden") return capital ? "Présence masquée" : "présence masquée";
    return capital ? "Hors ligne" : "hors ligne";
}

void drawPresenceDot(UIContext& ui, Vec2 centre, float radius, const std::string& presence, float ring) {
    HudArt art(ui.r(), ui.app().resources());
    art.dot(centre, radius + ring, Color{10, 14, 30, 255});
    if (presence != "hidden") {
        art.dot(centre, radius, presenceDotColor(presence));
        return;
    }
    // A grey disc crossed out: the player chose not to show whether they are there.
    art.dot(centre, radius, Color{70, 78, 100, 255});
    const float a = radius * 0.5f, th = std::max(1.5f, radius * 0.34f);
    const Color cross{226, 230, 242, 255};
    art.line({centre.x - a, centre.y - a}, {centre.x + a, centre.y + a}, th, cross);
    art.line({centre.x - a, centre.y + a}, {centre.x + a, centre.y - a}, th, cross);
}

}  // namespace cosmic
