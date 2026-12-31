// 2.80 (docs/RAIDS.md « Tester avec des joueurs invités »): the invitations to an administrator's test of a raid (Asterion
// or L'Horloger) still to answer, over the screen they were opened from (NOTIFICATIONS: its strip, or the notification
// « Répondre à l'invitation »). Each one says who invites, which test (one zone of a branch, or the whole raid simulated:
// its groups), where this player would play (the seat of a simulated player; the group), whether the administrator made
// them invincible and the time left (until the launch in the test's lobby, 2.144; else 3 minutes). « Accepter et rejoindre » checks this game's fingerprint with the server
// (the same version and rules as the test, else a clear message), then joins the test in place of this window
// (RaidGameScene); « Refuser » tells the administrator. A test never counts.
//
// 0305 (the pause's « Invitation reçue », docs/RAIDS.md §30, docs/COOP.md § 14): the same window over a run, with every
// invitation still to answer — the tests, the friends' rooms (« Rejoindre le salon », « Plus tard »), the clans' raids
// (« Voir le raid », « Ignorer »). Joining leaves the run (« Quitter la partie et rejoindre »: the scene's own way out);
// where a run cannot be left that way (an editor's test, the tutorial), joining waits and says so.
//
// Keyboard, gamepad (every button takes the focus, the list scrolls to it, Échap / B goes back) and mouse;
// every text measured into its room (wrapped on counted lines, fitted, shortened).

#include <algorithm>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "engine/core/I18n.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "game/online/Raids.h"
#include "game/raid/RaidBranch.h"
#include "game/raid/RaidRun.h"
#include "game/raid/RaidTestRelay.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/CoopGameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/RaidTestAnswer.h"

namespace cosmic {

namespace {

using namespace raidui;

const Color kRed{255, 106, 106, 255};
const Color kViolet{190, 150, 255, 255};

using Leave = std::function<void(std::unique_ptr<Scene>)>;

class RaidTestInviteScene : public Scene {
public:
    /// `all`: every invitation (the pause's « Invitation reçue »), left through `leave` (empty: joining waits).
    RaidTestInviteScene(GameServices& g, bool all, Leave leave) : g_(g), all_(all), leave_(std::move(leave)) {}

    bool isOverlay() const override { return true; }

    void onEnter() override {
        list_ = g_.online.testInvitations();
        load();
        if (all_) g_.online.refreshNotifications();  // the clans' raids that invite, unread
        g_.ui.setFocus("raidtestinvite/back");
        focusFirst_ = true;
    }

    void update(float dt) override {
        reloadIn_ -= dt;
        if (reloadIn_ <= 0.0f && !busy_) load();
    }

    void load() {
        reloadIn_ = 10.0f;
        if (!g_.online.loggedIn()) return;
        if (all_) {
            // The rooms and the tests at once (OnlineService keeps them: the pause's row follows).
            g_.online.refreshInvitations(OnlineService::guard(life_, [this](const ApiResult&) { loaded_ = true; }));
            return;
        }
        g_.online.get("/api/v1/raid-tests/invitations", OnlineService::guard(life_, [this](const ApiResult& r) {
                          loaded_ = true;
                          if (!r.ok || r.fromCache) return;
                          skew_ = skewOf(r.data);
                          list_ = jfield(r.data, "invitations", Json::array());
                          g_.online.noteTestInvitations(list_);
                      }),
                      false);
    }

    /// 2.121: the answer is the same from the co-op lobby (RaidTestAnswer).
    void answer(const Json& inv, bool yes) {
        if (busy_) return;
        busy_ = true;
        error_.clear();
        raidtest::answer(g_, life_, inv, yes, [this](const std::string& error, std::optional<RaidTestJoin> join) {
            busy_ = false;
            if (join) {
                if (all_ && leave_) leave_(makeRaidTestJoin(g_, std::move(*join)));  // the run left for the test
                else g_.app.replaceTop(makeRaidTestJoin(g_, std::move(*join)), 0.3f);
                return;
            }
            error_ = error;
            load();
        });
    }

    /// A clan's raid notification read (« Voir le raid », « Ignorer »): out of the pause's row at once.
    void markRead(const std::string& id) {
        if (id.empty()) return;
        g_.online.noteNotificationRead(id);
        g_.online.send("POST", "/api/v1/notifications/" + id + "/read", Json(), [](const ApiResult&) {});
    }

    // ------------------------------------------------------------------ the cards

    struct Item {
        enum class Kind { Test, Room, Clan } kind = Kind::Test;
        Json data;
        float h = 0.0f;
    };

    std::vector<Item> items() const {
        std::vector<Item> out;
        UIContext& ui = g_.ui;
        const Json& tests = all_ ? g_.online.testInvitations() : list_;
        if (tests.is_array())
            for (const Json& t : tests) out.push_back({Item::Kind::Test, t, ui.s(196)});
        if (!all_) return out;
        for (const Json& r : g_.online.coopInvitations())
            if (!jget<bool>(r, "started", false) && !g_.online.invitationDismissed(jstr(r, "room") + "|" + jstr(r, "at")))
                out.push_back({Item::Kind::Room, r, ui.s(170)});
        for (const Json& n : g_.online.clanRaidInvitations()) out.push_back({Item::Kind::Clan, n, ui.s(186)});
        return out;
    }

    /// The buttons at the bottom of a card: `first` (primary) and `second`; `firstOn` / `secondOn`: enabled. Returns 1 or 2
    /// when one is pressed (0 none). `focus`: this card takes the focus now (its first enabled button).
    int buttons(const Rect& card, const std::string& first, bool firstOn, const std::string& second, bool secondOn, bool focus) {
        UIContext& ui = g_.ui;
        const float cx = card.x + ui.s(16), cw = card.w - ui.s(32);
        const float gap = ui.s(12), bw = second.empty() ? cw : (cw - gap) * 0.5f, by = card.bottom() - ui.s(16) - ui.s(48);
        if (focus) ui.setFocus(firstOn || second.empty() ? "first" : "second");
        int pressed = 0;
        UIContext::ButtonStyle ok;
        ok.primary = true;
        ok.enabled = firstOn;
        ok.fontSize = ui.fitFont(first, FontFace::Bold, 22, bw - ui.s(24));
        if (ui.button("first", {cx, by, bw, ui.s(48)}, first, ok)) pressed = 1;
        if (!second.empty()) {
            UIContext::ButtonStyle no;
            no.enabled = secondOn;
            no.fontSize = ui.fitFont(second, FontFace::Bold, 22, bw - ui.s(24));
            if (ui.button("second", {cx + bw + gap, by, bw, ui.s(48)}, second, no)) pressed = 2;
        }
        return pressed;
    }

    /// An administrator's test: who, which test, where, « Invincible », the time left; accept or decline.
    void testCard(const Rect& card, const Json& inv, int64_t now, bool focus) {
        UIContext& ui = g_.ui;
        const float cx = card.x + ui.s(16), cw = card.w - ui.s(32);
        // The time left, at the right of the first line; who invites in what is left.
        // An invitation accepted (its game left the test): only to come back while the test lasts.
        const bool accepted = jstr(inv, "status") == "accepted";
        bool open = false;
        const std::string timeT = raidtest::stateText(inv, now, &open);
        const float tw = std::min(cw * 0.4f, textW(ui, timeT, 14, FontFace::Bold) + ui.s(4));
        fit(ui, timeT, {card.right() - ui.s(16) - tw, card.y + ui.s(26)}, 14, tw, open ? kGold : kRed, FontFace::Bold);
        const std::string admin = jstr(jfield(inv, "admin", Json::object()), "username");
        fit(ui, admin.empty() ? std::string("Un administrateur") : admin, {cx, card.y + ui.s(26)}, 19, cw - tw - ui.s(16), kText, FontFace::Bold, Align::Left,
            !admin.empty());
        const auto what = wrap(ui, raidtest::describe(inv), FontFace::Body, 15, cw, 2);
        drawLines(ui, what, {cx, card.y + ui.s(46)}, 15, ui.s(21), kDim);
        const bool inv8 = jget<bool>(inv, "invincible", false);
        fit(ui, inv8 ? "Invincible : oui (choisi par l'administrateur, qui peut le changer pendant le test)"
                     : "Invincible : non (l'administrateur peut le changer pendant le test)",
            {cx, card.y + ui.s(100)}, 15, cw, inv8 ? kGreen : kDim);
        const bool canJoin = !all_ || leave_ != nullptr;
        const std::string okT = accepted ? (all_ ? "Quitter la partie et revenir dans le test" : "Revenir dans le test")
                                         : (all_ ? "Quitter la partie et rejoindre" : "Accepter et rejoindre");
        const int b = buttons(card, okT, !busy_ && open && canJoin, accepted ? std::string() : std::string("Refuser"), !busy_ && open, focus);
        if (b == 1) answer(Json(inv), true);
        else if (b == 2) answer(Json(inv), false);
    }

    /// A friend's room (online, not started): who, its level, how many are in; join it or later.
    void roomCard(const Rect& card, const Json& room, bool focus) {
        UIContext& ui = g_.ui;
        const float cx = card.x + ui.s(16), cw = card.w - ui.s(32);
        const std::string count = std::to_string(std::max(0, jget<int>(room, "players", 0))) + " / " + std::to_string(std::max(1, jget<int>(room, "max_players", 3))) +
                                  " joueurs";
        const float tw = std::min(cw * 0.4f, textW(ui, count, 14, FontFace::Bold) + ui.s(4));
        fit(ui, count, {card.right() - ui.s(16) - tw, card.y + ui.s(26)}, 14, tw, kViolet, FontFace::Bold);
        const std::string host = jstr(jfield(room, "host", Json::object()), "username");
        fit(ui, host.empty() ? std::string("Un ami") : host, {cx, card.y + ui.s(26)}, 19, cw - tw - ui.s(16), kText, FontFace::Bold, Align::Left,
            !host.empty());
        const std::string title = jstr(room, "title");
        fit(ui, title.empty() ? std::string("Niveau du salon") : title, {cx, card.y + ui.s(54)}, 17, cw, kGold, FontFace::Bold, Align::Left, !title.empty());
        fit(ui, "Salon en équipe en ligne · la partie n'a pas commencé", {cx, card.y + ui.s(82)}, 15, cw, kDim);
        const bool canJoin = leave_ != nullptr;
        const int b = buttons(card, canJoin ? "Quitter la partie et rejoindre" : "Rejoindre le salon", canJoin && !busy_, "Plus tard", !busy_, focus);
        if (b == 1) leave_(makeCoopRoomJoin(g_, jstr(room, "room")));
        else if (b == 2) g_.online.dismissInvitation(jstr(room, "room") + "|" + jstr(room, "at"));
    }

    /// A clan's raid that invites (« invite »: a raid in common; « call »: to register): its sheet, or read.
    void clanCard(const Rect& card, const Json& n, bool focus) {
        UIContext& ui = g_.ui;
        const float cx = card.x + ui.s(16), cw = card.w - ui.s(32);
        const Json d = jfield(n, "data", Json::object());
        fit(ui, jstr(d, "event") == "call" ? "Raid de clan · inscription" : "Raid de clan · invitation", {cx, card.y + ui.s(26)}, 19, cw, kGold, FontFace::Bold);
        const auto text = wrap(ui, jstr(n, "text"), FontFace::Body, 15, cw, 3);
        drawLines(ui, text, {cx, card.y + ui.s(48)}, 15, ui.s(21), kDim);
        const std::string event = jstr(d, "event_id");
        const bool canJoin = leave_ != nullptr && !event.empty();
        const int b = buttons(card, canJoin ? "Quitter la partie et voir le raid" : "Voir le raid", canJoin && !busy_, "Ignorer", !busy_, focus);
        if (b == 1) {
            markRead(jstr(n, "id"));
            leave_(makeRaidEvent(g_, event));
        } else if (b == 2) {
            markRead(jstr(n, "id"));
        }
    }

    std::string title() const {
        if (all_) return "INVITATIONS REÇUES";
        int horloger = 0, asterion = 0;
        if (list_.is_array())
            for (const Json& t : list_) (raids::horlogerTest(t) ? horloger : asterion) += 1;
        if (horloger > 0 && asterion == 0) return "INVITATION À UN TEST DE L'HORLOGER";
        if (asterion > 0 && horloger == 0) return "INVITATION À UN TEST D'ASTERION";
        return "INVITATIONS À UN TEST DE RAID";
    }

    std::string intro() const {
        if (!all_)
            return "Un administrateur teste un raid et vous invite à y jouer. Un test ne compte jamais : ni record, ni contribution, ni récompense, "
                   "ni progression du raid.";
        if (leave_) return "Répondez sans attendre la fin de la partie : rejoindre quitte la partie en cours, refuser ou attendre la laisse continuer.";
        return "Rejoindre sera possible après cette partie (COOPÉRATION, NOTIFICATIONS) : vous pouvez déjà refuser un test ou remettre une invitation "
               "à plus tard.";
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        const bool top = g_.app.topScene() == this;
        ui.inputEnabled = top;
        const float W = ui.screenW(), H = ui.screenH();
        art.flat({0, 0, W, H}, 0.0f, Color{2, 4, 12, 200});
        const float w = std::min(ui.s(940), W - ui.s(32)), h = std::min(ui.s(640), H - ui.s(32));
        const Rect box{(W - w) * 0.5f, (H - h) * 0.5f, w, h};
        art.panel(box, ui.s(18), Color{9, 14, 32, 250});
        art.rim(box, ui.s(18), kGold, ui.s(1.5f));
        ui.pushId("raidtestinvite");
        const float p = ui.s(24), x = box.x + p, iw = w - p * 2;
        fit(ui, title(), {x, box.y + ui.s(40)}, 26, iw, kGold, FontFace::Title);
        const auto introLines = wrap(ui, intro(), FontFace::Body, 15, iw, 2);
        float y = box.y + ui.s(68);
        y += drawLines(ui, introLines, {x, y}, 15, ui.s(21), kDim) + ui.s(12);
        // The footer first (its room kept): the error, then « Retour ».
        const float bh = ui.s(50);
        const Rect back{x, box.bottom() - p - bh, iw, bh};
        const Rect err{x, back.y - ui.s(30), iw, ui.s(22)};
        const Rect list{x, y, iw, err.y - ui.s(8) - y};
        const int64_t now = all_ ? g_.online.serverNow() : nowUtc(skew_);
        const std::vector<Item> cards = items();
        if (cards.empty()) {
            const std::string none = !loaded_ ? "Chargement des invitations…"
                                     : all_   ? "Aucune invitation en attente."
                                              : "Aucune invitation à un test en attente.";
            const auto lines = wrap(ui, none, FontFace::Body, 17, list.w, 3);
            drawLines(ui, lines, {list.x, list.y + ui.s(12)}, 17, ui.s(24), kText);
        } else {
            const float gap = ui.s(12);
            float total = 0.0f;
            for (const Item& it : cards) total += it.h + gap;
            ui.beginScroll("list", list, total);
            float cy = list.y - ui.scrollOffset();
            for (size_t i = 0; i < cards.size(); cy += cards[i].h + gap, ++i) {
                const Item& it = cards[i];
                const Rect card{list.x, cy, list.w - ui.s(14), it.h};
                if (card.bottom() < list.y || card.y > list.bottom()) continue;
                art.panel(card, ui.s(12), Color{22, 28, 60, 255});
                const bool focus = focusFirst_ && i == 0;
                if (focus) focusFirst_ = false;
                // Each card's widgets under its id (a test's, a room's, a notification's: distinct UUIDs).
                ui.pushId(jstr(it.data, it.kind == Item::Kind::Test ? "test_id" : it.kind == Item::Kind::Room ? "room" : "id"));
                // Copied: a card's answer may change the lists it was read from.
                const Json data = it.data;
                if (it.kind == Item::Kind::Test) testCard(card, data, now, focus);
                else if (it.kind == Item::Kind::Room) roomCard(card, data, focus);
                else clanCard(card, data, focus);
                ui.popId();
            }
            ui.endScroll();
        }
        if (busy_) fit(ui, "Réponse envoyée au serveur…", {err.x, err.center().y}, 15, err.w, kDim);
        else if (!error_.empty()) fit(ui, error_, {err.x, err.center().y}, 15, err.w, kRed);
        UIContext::ButtonStyle bs;
        bs.fontSize = ui.fitFont("Retour", FontFace::Bold, 22, back.w - ui.s(24));
        if (ui.button("back", back, "Retour", bs) || (top && ui.backPressed())) g_.app.popScene();
        ui.popId();
        ui.inputEnabled = true;
        if (top) ui.end();
    }

private:
    GameServices& g_;
    bool all_ = false;
    Leave leave_;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
    Json list_ = Json::array();
    bool loaded_ = false, busy_ = false, focusFirst_ = false;
    float reloadIn_ = 10.0f;
    int64_t skew_ = 0;
    std::string error_;
};

}  // namespace

std::unique_ptr<Scene> makeRaidTestInvites(GameServices& g) { return std::make_unique<RaidTestInviteScene>(g, false, nullptr); }

std::unique_ptr<Scene> makeInvitationsReceived(GameServices& g, std::function<void(std::unique_ptr<Scene>)> leave) {
    return std::make_unique<RaidTestInviteScene>(g, true, std::move(leave));
}

bool invitationRow(GameServices& g, std::string& label, std::string& sub) {
    const std::vector<OnlineService::PendingInvitation> list = g.online.pendingInvitations();
    if (list.empty()) return false;
    label = list.size() == 1 ? std::string("Invitation reçue") : "Invitations reçues (" + std::to_string(list.size()) + ")";
    // The first one: what, then who (a player's name as written) or its level's title.
    const OnlineService::PendingInvitation& p = list.front();
    std::string what = i18n::tr(p.title);
    if (!p.from.empty()) what += " · " + p.from;
    else if (!p.detail.empty()) what += " · " + (p.detailVerbatim ? p.detail : i18n::tr(p.detail));
    sub = i18n::keep(what);
    return true;
}

}  // namespace cosmic
