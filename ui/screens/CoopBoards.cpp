// 2.121 (docs/COOP.md § 13): the Duo and Trio boards of a level for the cooperation, and the TIME board's own
// screen (the levels that are not EXTRÊME). Every number comes from the server, which verified each team's
// replay; a team is ranked once each of its players confirmed the attempt with their own account.

#include "ui/screens/CoopBoards.h"

#include <algorithm>
#include <cstdio>
#include <optional>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "game/coop/CoopLink.h"
#include "game/levels/LevelData.h"
#include "game/online/AdminView.h"
#include "game/online/Replay.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/LineIcons.h"

namespace cosmic {

namespace coopboard {

Ref of(const CoopSetup& setup, const LevelData& level, const std::string& levelHash, int teamSize) {
    Ref r;
    r.extreme = level.extreme && level.oneLife();
    r.size = teamSize >= 3 ? 3 : 2;
    r.title = level.name;
    if (!setup.communityId.empty()) {
        r.kind = "community";
        r.levelId = setup.communityId;
        r.version = setup.communityVersion;
    } else {
        r.kind = "official";
        r.levelId = setup.levelId;
        r.levelHash = levelHash;
    }
    return r;
}

std::string query(const Ref& r) {
    std::string q = (r.extreme ? "/api/v1/coop/board?size=" : "/api/v1/coop/times/board?size=") + std::to_string(r.size) + "&kind=" + r.kind +
                    "&level_id=" + r.levelId;
    if (r.kind == "community" && r.version > 0) q += "&version=" + std::to_string(r.version);
    if (r.kind == "official" && !r.levelHash.empty()) q += "&level_hash=" + r.levelHash;
    return q;
}

std::string label(int size) { return size >= 3 ? "Classement Trio" : "Classement Duo"; }

std::string teamNames(const Json& entry) {
    std::string names;
    for (const auto& p : entry.value("players", Json::array())) names += (names.empty() ? "" : " · ") + jstr(p, "username");
    return names;
}

std::string bestLine(const Ref& r, const Json& data) {
    const Json ranking = data.is_object() ? data.value("ranking", Json::array()) : Json::array();
    if (!ranking.is_array() || ranking.empty()) return label(r.size) + " : aucune équipe classée pour l'instant.";
    const Json& best = ranking[0];
    std::string value;
    if (r.extreme) {
        char sc[32];
        std::snprintf(sc, sizeof sc, "%.1f", jget<double>(best, "score", 0.0));
        value = sc;
        for (char& c : value)
            if (c == '.') c = ',';
        value += " %";
    } else {
        value = formatRunTime(jget<int64_t>(best, "time_ms", 0));
    }
    std::string line = label(r.size) + " : 1re équipe " + teamNames(best) + " · " + value;
    // The player's own team, when it is ranked further down (time boards).
    const Json me = data.value("me", Json());
    if (!r.extreme && me.is_object() && jget<int>(me, "rank", 0) > 1)
        line += " · votre équipe : n° " + std::to_string(jget<int>(me, "rank", 0)) + " en " + formatRunTime(jget<int64_t>(me, "time_ms", 0));
    return line;
}

}  // namespace coopboard

namespace {

std::string dateFr(const std::string& iso) {
    if (iso.size() < 10) return {};
    return iso.substr(8, 2) + "/" + iso.substr(5, 2) + "/" + iso.substr(0, 4);
}

}  // namespace

/// The replay of a team's time, downloaded then played (as the race's attempts).
void coopboard::watchTime(GameServices& g, const Json& e, int size, std::weak_ptr<int> life, std::function<void(const std::string&)> status) {
    const std::string runId = jstr(e, "run_id");
    if (runId.empty()) return;
    const std::string title = coopboard::label(size) + " – " + coopboard::teamNames(e) + " – " + formatRunTime(jget<int64_t>(e, "time_ms", 0));
    status("Téléchargement du replay…");
    g.online.getBinary(
        "/api/v1/coop/times/" + runId + "/replay",
        [&g, title, life, status](const HttpResponse& r) {
            if (life.expired()) return;
            if (r.status != 200 || r.body.empty()) {
                status(r.networkFailure() ? "Connexion impossible : replay indisponible pour l'instant." : "Replay indisponible (" + std::to_string(r.status) + ").");
                return;
            }
            std::string err;
            auto rep = ReplayData::decode(std::vector<uint8_t>(r.body.begin(), r.body.end()), &err);
            if (!rep) {
                status("Replay illisible : " + err);
                return;
            }
            status("");
            g.app.pushScene(makeLocalReplayViewer(g, std::move(*rep), title, adminview::replayNote(r.header("x-admin-view"), r.header("x-admin-replay-status"))));
        },
        16u << 20);
}

namespace {

class CoopTimeBoardScene : public Scene {
public:
    CoopTimeBoardScene(GameServices& g, coopboard::Ref ref) : g_(g), ref_(std::move(ref)) { ref_.extreme = false; }

    bool isOverlay() const override { return true; }

    void onEnter() override {
        g_.ui.setFocus("cooptime/close");
        load();
    }
    void onResume() override { load(); }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        const bool top = g_.app.topScene() == this;
        ui.inputEnabled = top;
        ui.dim(Color{2, 4, 10, 205});
        const float W = std::min(ui.screenW() - ui.s(40), ui.s(1100)), H = std::min(ui.screenH() - ui.s(40), ui.s(860));
        const Rect box{(ui.screenW() - W) * 0.5f, (ui.screenH() - H) * 0.5f, W, H};
        art.panel(box, ui.s(18), Color{9, 14, 32, 248});
        art.rim(box, ui.s(18), ui.theme().accent.withAlphaF(0.5f), ui.s(1.5f));
        ui.pushId("cooptime");
        const float in = ui.s(28);
        // The header: the title, « Fermer » at the right; then the level and the Duo / Trio tabs.
        UIContext::ButtonStyle cs;
        cs.small = true;
        const Rect close{box.right() - in - ui.s(150), box.y + ui.s(22), ui.s(150), ui.s(42)};
        const bool leave = ui.button("close", close, "Fermer", cs);
        {
            const std::string title = "CLASSEMENT AU TEMPS";
            const float room = close.x - ui.s(20) - (box.x + in);
            ui.label(title, {box.x + in, close.center().y}, ui.fitFont(title, FontFace::Title, 30, room), Color::white(), Align::Left, FontFace::Title,
                     VAlign::Middle);
        }
        const float tabsW = std::min(ui.s(300), box.w * 0.35f);
        const Rect tabs{box.right() - in - tabsW, close.bottom() + ui.s(14), tabsW, ui.s(38)};
        int sz = ref_.size - 2;
        if (ui.tabs("size", tabs, {"Duo", "Trio"}, sz) && sz + 2 != ref_.size) {
            ref_.size = sz + 2;
            data_ = Json();
            load();
        }
        {
            std::string sub = data_.is_object() ? jstr(data_.value("board", Json::object()), "title", ref_.title) : ref_.title;
            const bool theirs = ref_.kind == "community";
            const float room = tabs.x - ui.s(20) - (box.x + in);
            {
                std::optional<i18n::Verbatim> words;  // a community level's title: its author's words
                if (theirs) words.emplace();
                const float fs = ui.fitFont(sub, FontFace::Bold, 20, room * 0.6f, 0.75f);
                const std::string shown = ui.elide(sub, FontFace::Bold, fs, room * 0.6f);
                ui.label(shown, {box.x + in, tabs.center().y}, fs, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
                subW_ = ui.text().measure(shown, FontFace::Bold, ui.s(fs)).x;
            }
            const std::string kind = ref_.kind == "community" ? "communauté · version " + std::to_string(data_.is_object()
                                                                                                           ? jget<int>(data_.value("board", Json::object()), "version", ref_.version)
                                                                                                           : ref_.version)
                                                              : "campagne";
            const float kx = box.x + in + subW_ + ui.s(12), kroom = tabs.x - ui.s(20) - kx;
            if (kroom > ui.s(40))
                ui.label(ui.elide(kind, FontFace::Body, 16, kroom), {kx, tabs.center().y}, 16, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
        }
        const std::string rule = ref_.size >= 3 ? "Meilleur temps de chaque équipe de trois joueurs, niveau terminé : jamais mélangé au solo ni au Duo."
                                                : "Meilleur temps de chaque équipe de deux joueurs, niveau terminé : jamais mélangé au solo ni au Trio.";
        float y = tabs.bottom() + ui.s(12);
        y += ui.labelWrapped(rule, {box.x + in, y}, box.w - in * 2.0f, 15, ui.theme().textDim).y + ui.s(12);
        const float footH = ui.s(64);
        const Rect list{box.x + in, y, box.w - in * 2.0f, box.bottom() - footH - y};
        drawList(list);
        drawFooter({box.x + in, box.bottom() - footH, box.w - in * 2.0f, footH});
        if (top && (leave || (ui.backPressed() && !ui.editingText()))) g_.app.popScene();
        ui.popId();
        ui.inputEnabled = true;
        if (top) ui.end();
    }

private:
    void load() {
        loading_ = true;
        const int gen = ++generation_;
        g_.online.get(coopboard::query(ref_), OnlineService::guard(life_, [this, gen](const ApiResult& r) {
                          if (gen != generation_) return;
                          loading_ = false;
                          if (!r.ok) {
                              error_ = r.message;
                              return;
                          }
                          error_.clear();
                          data_ = r.data;
                      }),
                      false);
    }

    void drawList(const Rect& list) {
        UIContext& ui = g_.ui;
        if (!data_.is_object()) {
            const std::string m = loading_ ? "Chargement du classement…" : error_.empty() ? "Classement indisponible." : error_;
            ui.labelWrapped(m, {list.x, list.y + ui.s(20)}, list.w, 18, loading_ ? ui.theme().textDim : ui.theme().danger);
            return;
        }
        const Json ranking = data_.value("ranking", Json::array());
        if (!ranking.is_array() || ranking.empty()) {
            const std::string m = ref_.size >= 3 ? "Aucune équipe de trois n'est encore classée sur ce niveau : finissez-le à trois, chacun connecté à son compte."
                                                 : "Aucune équipe de deux n'est encore classée sur ce niveau : finissez-le à deux, chacun connecté à son compte.";
            ui.labelWrapped(m, {list.x, list.y + ui.s(20)}, list.w, 18, ui.theme().textDim);
            return;
        }
        const float rowH = ui.s(54), gap = ui.s(6);
        ui.beginScroll("teams", list, static_cast<float>(ranking.size()) * (rowH + gap));
        float y = list.y - ui.scrollOffset();
        for (size_t i = 0; i < ranking.size(); ++i) {
            const Rect row{list.x, y, list.w - ui.s(14), rowH};
            if (row.bottom() >= list.y - rowH && row.y <= list.bottom() + rowH) drawRow(ranking[i], row, static_cast<int>(i));
            y += rowH + gap;
        }
        ui.endScroll();
    }

    /// A team: its rank, its players (never translated), its date; its time and its replay at the right.
    void drawRow(const Json& e, const Rect& row, int index) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const bool me = jget<bool>(e, "me", false);
        art.panel(row, ui.s(6), me ? Color{18, 48, 74, 230} : Color{14, 22, 44, 200});
        const int rank = jget<int>(e, "rank", index + 1);
        const std::string rk = "n° " + std::to_string(rank);
        const float rw = ui.s(70);
        ui.label(ui.elide(rk, FontFace::Bold, 18, rw - ui.s(8)), {row.x + ui.s(12), row.center().y}, 18, rank == 1 ? Color{255, 210, 122, 255} : ui.theme().text,
                 Align::Left, FontFace::Bold, VAlign::Middle);
        const std::string time = formatRunTime(jget<int64_t>(e, "time_ms", 0));
        const float tw = ui.text().measure(time, FontFace::Bold, ui.s(20)).x;
        const float rx = row.right() - ui.s(12);
        ui.label(time, {rx, row.center().y}, 20, me ? ui.theme().accent : ui.theme().text, Align::Right, FontFace::Bold, VAlign::Middle);
        float right = rx - tw - ui.s(16);
        // ▶ the replay (when there is room for it and 140 px of names).
        const float nx = row.x + ui.s(12) + rw;
        if (jget<bool>(e, "has_replay", false) && right - ui.s(48) - nx > ui.s(140)) {
            const Rect vb{right - ui.s(40), row.center().y - ui.s(14), ui.s(40), ui.s(28)};
            UIContext::ButtonStyle vst;
            vst.small = true;
            vst.enabled = fetching_.empty();
            const std::string runId = jstr(e, "run_id");
            if (ui.button("rep" + std::to_string(index), vb, "", vst)) {
                fetching_ = runId;
                coopboard::watchTime(g_, e, ref_.size, life_, [this](const std::string& m) {
                    note_ = m;
                    if (m != "Téléchargement du replay…") fetching_.clear();
                });
            }
            const Vec2 c = vb.center();
            if (fetching_ == runId) ui.label("…", c, 16, ui.theme().accent, Align::Center, FontFace::Bold, VAlign::Middle);
            else lineicon::draw(ui, "play", Rect::fromCenter(c, {ui.s(28), ui.s(28)}), vst.enabled ? ui.theme().accent : ui.theme().textDim);
            right = vb.x - ui.s(10);
        }
        const float room = std::max(ui.s(40), right - nx);
        {
            i18n::Verbatim words;  // the players' names
            const std::string names = coopboard::teamNames(e);
            const float fs = ui.fitFont(names, FontFace::Bold, 18, room, 0.75f);
            ui.label(ui.elide(names, FontFace::Bold, fs, room), {nx, row.center().y - ui.s(9)}, fs, me ? ui.theme().accent : ui.theme().text, Align::Left,
                     FontFace::Bold, VAlign::Middle);
        }
        std::string sub = dateFr(jstr(e, "at"));
        const int revives = jget<int>(e, "revives", 0);
        if (revives > 0) sub += (sub.empty() ? "" : " · ") + std::to_string(revives) + (revives > 1 ? " réanimations" : " réanimation");
        if (jget<bool>(e, "incomplete", false)) sub += (sub.empty() ? "" : " · ") + std::string("équipe incomplète");
        if (!sub.empty()) {
            const float sf = ui.fitFont(sub, FontFace::Body, 14, room, 0.8f);
            ui.label(ui.elide(sub, FontFace::Body, sf, room), {nx, row.center().y + ui.s(11)}, sf, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
        }
    }

    void drawFooter(const Rect& f) {
        UIContext& ui = g_.ui;
        ui.separator({f.x, f.y + ui.s(6)}, f.w);
        std::string t;
        if (!note_.empty()) t = note_;
        else if (data_.is_object()) {
            const Json me = data_.value("me", Json());
            const int pending = jget<int>(data_, "my_pending", 0);
            if (me.is_object()) t = "Votre équipe : n° " + std::to_string(jget<int>(me, "rank", 0)) + " en " + formatRunTime(jget<int64_t>(me, "time_ms", 0)) + ".";
            else if (!g_.online.loggedIn()) t = "Connectez-vous à Cosmic Online pour voir la place de votre équipe.";
            else t = "Votre équipe n'est pas encore classée ici.";
            if (pending > 0)
                t += " " + std::to_string(pending) + (pending > 1 ? " tentatives attendent" : " tentative attend") + " la confirmation de chaque joueur.";
        }
        if (!t.empty()) {
            const Vec2 sz = ui.text().measureWrapped(t, FontFace::Body, ui.s(15), f.w);
            ui.labelWrapped(t, {f.x, f.y + ui.s(14) + std::max(0.0f, (f.h - ui.s(14) - sz.y) * 0.5f)}, f.w, 15, ui.theme().textDim);
        }
    }

    GameServices& g_;
    coopboard::Ref ref_;
    Json data_;
    std::string error_, note_, fetching_;
    bool loading_ = false;
    int generation_ = 0;
    float subW_ = 0.0f;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
};

}  // namespace

std::unique_ptr<Scene> makeCoopTimeBoard(GameServices& g, coopboard::Ref ref) { return std::make_unique<CoopTimeBoardScene>(g, std::move(ref)); }

}  // namespace cosmic
