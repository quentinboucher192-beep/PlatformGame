#pragma once
// ADMINISTRATION › « Ouvrir le site de gestion »: the management site (the game's assets in a browser, served by the
// Cosmic Online server; docs/ASSET_PACK.md) opened already signed in, from the game's own session.
//
//   1. POST /api/v1/admin/site/link with the session, body {} — answered 200 {"url": "...", "expiresInSec": 300}: a
//      link of one use and a few minutes. Through OnlineService (its network thread); 404 « unknown route » means the
//      role is gone (as every admin route: AdminScene::lostRole), any other refusal is said with the server's words.
//   2. The link opened by the system's browser on a thread of its own (engine/core/UrlOpener.h: never SDL_OpenURL on
//      the main thread). Meanwhile the button says « Ouverture… » and does nothing.
//   3. Opened: « Site ouvert dans ton navigateur (lien valable 5 minutes) ». Not opened: the error, and « Copier le
//      lien » (SDL clipboard) while the link is valid; past its validity the link is forgotten.
// The link is never written anywhere (log, cache, file): it opens the site as this administrator. Only an https://
// address is opened (http:// for this computer only: a local server), whatever the server sends.
//
// Shown to administrators while Cosmic Online is reachable: in the header of « Assets » (AdminAssets) and as a card of
// the « Tableau de bord » (AdminScene). Keyboard, gamepad and mouse: buttons and a card of the UIContext.
// Pure parts (the answer read, the steps, the buttons' layout): tests/test_admin_site_link.cpp.
//
// 2.175: the same action for every player, « Ouvrir mon compte sur le site » (community: true): POST /api/v1/web/link
// gives the single-use link of the community site (server/src/web.ts), offered to a player signed in to Cosmic Online.

#include <functional>
#include <memory>
#include <string>

#include "engine/core/Math.h"
#include "engine/core/UrlOpener.h"
#include "game/online/OnlineTypes.h"

namespace cosmic {

class GameServices;
class UIContext;

namespace sitelink {

inline constexpr const char* kRoute = "/api/v1/admin/site/link";
inline constexpr const char* kCommunityRoute = "/api/v1/web/link";  // 2.175: the community site, for every player
inline constexpr int kDefaultExpiry = 300;  // seconds, when the server does not say
inline constexpr int kMaxExpiry = 3600;
inline constexpr size_t kMaxUrl = 2048;

/// The labels (French, translated when drawn).
const char* openLabel();  // « Ouvrir le site de gestion »
const char* busyLabel();  // « Ouverture… »
const char* copyLabel();  // « Copier le lien »
const char* communityLabel();  // « Ouvrir mon compte sur le site »

/// What the server answered, read: a link to open, or why there is none.
struct Answer {
    bool ok = false;
    std::string url;
    int expiresInSec = 0;
    std::string error;  // French, to show; empty when ok
};
/// An address the game agrees to give the browser: https://, or http:// on this computer (localhost, 127.0.0.1,
/// [::1]); a host; no space nor control character; kMaxUrl bytes at most.
bool acceptableUrl(const std::string& url);
/// POST /admin/site/link's answer: {url, expiresInSec} (kDefaultExpiry when absent or not 1..kMaxExpiry).
Answer readAnswer(const ApiResult& r);
/// Why a request failed, in words: the network, else the server's own message.
std::string errorText(const ApiResult& r);
/// « 5 minutes », « 1 minute », « 45 secondes ».
std::string validityText(int seconds);

/// The steps of the action, with a clock given by the caller (seconds).
class Flow {
public:
    enum class State { Idle, Asking, Opening, Opened, BrowserFailed, Failed };
    State state() const { return state_; }
    bool busy() const { return state_ == State::Asking || state_ == State::Opening; }
    /// Asked for a link: false (nothing changes) while busy.
    bool start();
    /// The server's answer (only while Asking): the address to open, "" when there is none (the error in message()).
    std::string answered(const Answer& a, double now);
    /// Back to Idle with nothing said (the request dropped: the role is gone).
    void cancel();
    /// The browser's outcome (only while Opening). Opened: the link forgotten at once (one use).
    void opened(bool ok, double now);
    /// Each frame: a link kept for « Copier le lien » is forgotten once it expired.
    void tick(double now);
    /// « Copier le lien » is offered: the browser did not open, the link has not expired.
    bool canCopy(double now) const;
    const std::string& link() const { return link_; }
    /// The copy done (true) or refused by the clipboard: what is said.
    void copied(bool ok);
    /// What the action says now ("" nothing), an error or not.
    const std::string& message() const { return message_; }
    bool messageIsError() const { return error_; }
    int expiresInSec() const { return expiresIn_; }
    /// The community site's action: its own words where the action is named.
    void setCommunity(bool c) { community_ = c; }

private:
    void forget();
    bool community_ = false;
    State state_ = State::Idle;
    std::string link_;
    double expiresAt_ = 0.0;
    int expiresIn_ = 0;
    std::string message_;
    bool error_ = false;
};

/// The buttons, from `right` leftwards on the row (y, h): « Ouvrir le site de gestion » (as wide as « Ouverture… »
/// too: it never moves), and before it « Copier le lien » when `copy`; their letters smaller (16 down to 13), then
/// the labels shortened, never left of `minLeft`.
struct ButtonsLayout {
    Rect open, copy;  // copy.w == 0: absent
    float size = 16.0f;
    std::string openShown, busyShown, copyShown;  // the labels as drawn (shortened when there was no room)
    float left = 0.0f;                            // the left edge of what is drawn
};
ButtonsLayout buttonsLayout(UIContext& ui, float right, float y, float h, float minLeft, bool copy, bool community = false);

}  // namespace sitelink

/// The action with its requests and its browser: one for the whole ADMINISTRATION screen.
class AdminSiteLink {
public:
    /// `say`: the screen's message line; `lostRole`: an answer that means the account is no longer an administrator.
    /// `community`: « Ouvrir mon compte sur le site » (any signed-in player, the community site).
    AdminSiteLink(GameServices& g, std::function<void(const std::string&, bool)> say, std::function<bool(const ApiResult&)> lostRole,
                  bool community = false);

    /// Offered: an administrator (community: a signed-in player), Cosmic Online reachable (or the action under way, or a
    /// link to copy).
    bool available() const;
    /// « Ouvrir le site de gestion »: asks for a link, then opens it. Nothing while under way.
    void start();
    /// Each frame, main thread: the browser's outcome, the link's expiry.
    void update();
    /// « Copier le lien »: true when the clipboard took it.
    bool copy();
    bool canCopy() const;
    const sitelink::Flow& flow() const { return flow_; }

    /// The buttons drawn from `right` leftwards on the row (y, h), never left of `minLeft`; returns their left edge
    /// (`right` when the action is not offered).
    float drawButtons(UIContext& ui, float right, float y, float h, float minLeft);
    /// The same with a layout made beforehand (sitelink::buttonsLayout with `canCopy()`); nothing when `L.open` is empty.
    void drawButtons(UIContext& ui, const sitelink::ButtonsLayout& L);

    /// The server's answer, as OnlineService delivers it (tests: an answer without a server).
    void answer(const ApiResult& r);

private:
    double now() const;

    GameServices& g_;
    std::function<void(const std::string&, bool)> say_;
    std::function<bool(const ApiResult&)> lostRole_;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
    sitelink::Flow flow_;
    UrlOpener opener_;
    bool community_ = false;
};

}  // namespace cosmic
