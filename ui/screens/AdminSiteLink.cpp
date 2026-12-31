#include "ui/screens/AdminSiteLink.h"

#include <SDL3/SDL_clipboard.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <optional>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "game/GameServices.h"
#include "game/online/OnlineService.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace sitelink {

const char* openLabel() { return "Ouvrir le site de gestion"; }
const char* busyLabel() { return "Ouverture…"; }
const char* copyLabel() { return "Copier le lien"; }
const char* communityLabel() { return "Ouvrir mon compte sur le site"; }

bool acceptableUrl(const std::string& url) {
    if (url.empty() || url.size() > kMaxUrl) return false;
    for (const char ch : url) {
        const unsigned char c = static_cast<unsigned char>(ch);
        // Printable ASCII only (a server percent-encodes the rest), none of the characters browsers read loosely.
        if (c <= 0x20 || c >= 0x7F || ch == '\\' || ch == '"' || ch == '<' || ch == '>' || ch == '`' || ch == '{' || ch == '}' || ch == '|' ||
            ch == '^')
            return false;
    }
    std::string lower = url;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    size_t at = 0;
    bool secure = false;
    if (lower.rfind("https://", 0) == 0) {
        at = 8;
        secure = true;
    } else if (lower.rfind("http://", 0) == 0) {
        at = 7;
    } else {
        return false;
    }
    const size_t end = lower.find_first_of("/?#", at);
    const std::string authority = lower.substr(at, end == std::string::npos ? std::string::npos : end - at);
    if (authority.empty() || authority.find('@') != std::string::npos) return false;  // no « user@ » before the host
    std::string host = authority;
    if (host.front() == '[') {
        const size_t close = host.find(']');
        if (close == std::string::npos) return false;
        host = host.substr(0, close + 1);
    } else if (const size_t colon = host.find(':'); colon != std::string::npos) {
        host = host.substr(0, colon);
    }
    if (host.empty()) return false;
    return secure || host == "localhost" || host == "127.0.0.1" || host == "[::1]";
}

std::string errorText(const ApiResult& r) {
    if (r.networkFailure()) return "Serveur injoignable : aucun lien créé. Vérifie la connexion, puis réessaie.";
    return r.message.empty() ? std::string("Le serveur a refusé la demande.") : r.message;
}

Answer readAnswer(const ApiResult& r) {
    Answer a;
    if (!r.ok) {
        a.error = errorText(r);
        return a;
    }
    const std::string url = jstr(r.data, "url");
    if (!r.data.is_object() || !acceptableUrl(url)) {
        a.error = "Le serveur a répondu sans lien valable.";
        return a;
    }
    const int expires = jget<int>(r.data, "expiresInSec", 0);
    a.ok = true;
    a.url = url;
    a.expiresInSec = expires >= 1 && expires <= kMaxExpiry ? expires : kDefaultExpiry;
    return a;
}

std::string validityText(int seconds) {
    if (seconds >= 60) {
        const int m = (seconds + 30) / 60;
        return m == 1 ? std::string("1 minute") : std::to_string(m) + " minutes";
    }
    if (seconds <= 1) return "1 seconde";
    return std::to_string(seconds) + " secondes";
}

// ------------------------------------------------------------------------------ the steps

void Flow::forget() {
    // One use, a few minutes: nothing of it stays once it is no longer needed.
    std::fill(link_.begin(), link_.end(), '\0');
    link_.clear();
    link_.shrink_to_fit();
    expiresAt_ = 0.0;
}

bool Flow::start() {
    if (busy()) return false;
    forget();
    state_ = State::Asking;
    message_.clear();
    error_ = false;
    return true;
}

std::string Flow::answered(const Answer& a, double now) {
    if (state_ != State::Asking) return {};
    if (!a.ok) {
        state_ = State::Failed;
        message_ = a.error.empty() ? std::string("Le serveur a refusé la demande.") : a.error;
        error_ = true;
        return {};
    }
    link_ = a.url;
    expiresIn_ = a.expiresInSec;
    expiresAt_ = now + a.expiresInSec;
    state_ = State::Opening;
    return link_;
}

void Flow::cancel() {
    forget();
    state_ = State::Idle;
    message_.clear();
    error_ = false;
}

void Flow::opened(bool ok, double now) {
    if (state_ != State::Opening) return;
    if (ok) {
        forget();
        state_ = State::Opened;
        message_ = "Site ouvert dans ton navigateur (lien valable " + validityText(expiresIn_) + ")";
        error_ = false;
        return;
    }
    error_ = true;
    if (now >= expiresAt_) {
        forget();
        state_ = State::Failed;
        message_ = "Le navigateur ne s'est pas ouvert et le lien a expiré : ouvre le site à nouveau.";
        return;
    }
    state_ = State::BrowserFailed;
    message_ = "Le navigateur ne s'est pas ouvert : « Copier le lien », puis colle-le dans ton navigateur.";
}

void Flow::tick(double now) {
    if (state_ != State::BrowserFailed || now < expiresAt_) return;
    forget();
    state_ = State::Idle;
    message_ = community_ ? "Lien expiré : « Ouvrir mon compte sur le site » en crée un nouveau." : "Lien expiré : « Ouvrir le site de gestion » en crée un nouveau.";
    error_ = false;
}

bool Flow::canCopy(double now) const { return state_ == State::BrowserFailed && !link_.empty() && now < expiresAt_; }

void Flow::copied(bool ok) {
    if (state_ != State::BrowserFailed) return;
    message_ = ok ? "Lien copié : colle-le dans la barre d'adresse de ton navigateur (une seule utilisation)." : "Le presse-papiers a refusé le lien.";
    error_ = !ok;
}

// ------------------------------------------------------------------------------ the buttons

ButtonsLayout buttonsLayout(UIContext& ui, float right, float y, float h, float minLeft, bool copy, bool community) {
    ButtonsLayout L;
    const std::string open = community ? communityLabel() : openLabel(), busy = busyLabel(), cp = copyLabel();
    const float pad = ui.s(30), gap = ui.s(10);
    auto measure = [&](const std::string& t, float f) { return ui.text().measure(t, FontFace::Bold, ui.s(f)).x; };
    float ow = 0.0f, cw = 0.0f;
    auto total = [&](float f) {
        ow = std::max(measure(open, f), measure(busy, f)) + pad;
        cw = copy ? measure(cp, f) + pad : 0.0f;
        return ow + (copy ? gap + cw : 0.0f);
    };
    float f = 16.0f;
    while (f > 13.0f && right - total(f) < minLeft) f -= 1.0f;
    const float need = total(f);
    L.size = f;
    L.openShown = open;
    L.busyShown = busy;
    L.copyShown = cp;
    if (right - need < minLeft) {
        // No room even with small letters: the room shared (the main button its larger part), the labels shortened.
        const float room = std::max(0.0f, right - minLeft);
        if (copy) {
            ow = std::max(ui.s(40), (room - gap) * 0.6f);
            cw = std::max(ui.s(40), room - gap - ow);
        } else {
            ow = std::max(ui.s(40), room);
        }
        L.openShown = ui.elide(open, FontFace::Bold, f, ow - ui.s(20));
        L.busyShown = ui.elide(busy, FontFace::Bold, f, ow - ui.s(20));
        if (copy) L.copyShown = ui.elide(cp, FontFace::Bold, f, cw - ui.s(20));
    }
    L.open = {right - ow, y, ow, h};
    if (copy) L.copy = {L.open.x - gap - cw, y, cw, h};
    L.left = copy ? L.copy.x : L.open.x;
    return L;
}

}  // namespace sitelink

// ------------------------------------------------------------------------------ the action

AdminSiteLink::AdminSiteLink(GameServices& g, std::function<void(const std::string&, bool)> say, std::function<bool(const ApiResult&)> lostRole,
                             bool community)
    : g_(g), say_(std::move(say)), lostRole_(std::move(lostRole)), community_(community) {
    flow_.setCommunity(community);
}

double AdminSiteLink::now() const {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool AdminSiteLink::available() const {
    if (community_ ? !g_.online.loggedIn() : !g_.online.isAdmin()) return false;
    if (flow_.busy() || canCopy()) return true;  // under way, or a link in hand: never hidden meanwhile
    const OnlineState s = g_.online.state();
    return s == OnlineState::Online || s == OnlineState::Connecting || s == OnlineState::Idle;
}

void AdminSiteLink::start() {
    if (!flow_.start()) return;
    // The game's session (OnlineService: its network thread, the access token renewed when needed); the answer is
    // never cached (a POST) nor logged.
    g_.online.send("POST", community_ ? sitelink::kCommunityRoute : sitelink::kRoute, Json::object(), OnlineService::guard(life_, [this](const ApiResult& r) { answer(r); }));
}

void AdminSiteLink::answer(const ApiResult& r) {
    if (flow_.state() != sitelink::Flow::State::Asking) return;
    if (lostRole_ && lostRole_(r)) {  // « unknown route »: the role is gone (the screen closes)
        flow_.cancel();
        return;
    }
    const std::string url = flow_.answered(sitelink::readAnswer(r), now());
    if (url.empty()) {
        if (say_) say_(flow_.message(), true);
        return;
    }
    opener_.open(url);  // its own thread (SDL_OpenURL may wait for the browser): its outcome polled by update()
}

void AdminSiteLink::update() {
    if (std::optional<bool> opened = opener_.poll()) {
        flow_.opened(*opened, now());
        if (say_ && !flow_.message().empty()) say_(flow_.message(), flow_.messageIsError());
    }
    flow_.tick(now());
}

bool AdminSiteLink::canCopy() const { return flow_.canCopy(now()); }

bool AdminSiteLink::copy() {
    if (!canCopy()) return false;
    const bool ok = SDL_SetClipboardText(flow_.link().c_str());
    flow_.copied(ok);
    if (say_) say_(flow_.message(), !ok);
    return ok;
}

float AdminSiteLink::drawButtons(UIContext& ui, float right, float y, float h, float minLeft) {
    if (!available()) return right;
    const sitelink::ButtonsLayout L = sitelink::buttonsLayout(ui, right, y, h, minLeft, canCopy(), community_);
    drawButtons(ui, L);
    return L.left;
}

void AdminSiteLink::drawButtons(UIContext& ui, const sitelink::ButtonsLayout& L) {
    if (L.open.w <= 0.0f) return;
    UIContext::ButtonStyle st;
    st.small = true;
    st.fontSize = L.size;
    // « Copier le lien » only where the layout made room for it, and while the link is valid.
    if (L.copy.w > 0.0f && canCopy() && cframe::button(ui, "sitecopy", L.copy, L.copyShown, st)) copy();
    st.enabled = !flow_.busy();
    if (cframe::button(ui, "siteopen", L.open, flow_.busy() ? L.busyShown : L.openShown, st)) start();
}

}  // namespace cosmic
