// ADMINISTRATION › « Ouvrir le site de gestion » (ui/screens/AdminSiteLink.h): the server's answer read (only a safe
// address is ever opened), the steps (asked, opened, browser failed, copied, expired), the buttons and the header of
// « Assets » measured at 1280 x 720 and 1920 x 1080 in French and in English; then the action against a fake server:
// asked with the session (POST, body {}), opened off the main thread, by the keyboard, the gamepad, the mouse and the
// dashboard's card; « Copier le lien » when the browser does not open; a refusal said; « unknown route » closes the
// screen; its texts in English, nothing left in French.

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "engine/core/Scene.h"
#include "engine/core/UrlOpener.h"
#include "game/GameServices.h"
#include "game/content/AssetCatalog.h"
#include "game/online/HttpTransport.h"
#include "game/online/OnlineService.h"
#include "tests/TestFramework.h"
#include "ui/screens/AdminAssets.h"
#include "ui/screens/AdminNav.h"
#include "ui/screens/AdminSiteLink.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;
using sitelink::Flow;

namespace {

const std::string kUrl = "https://gestion.example.org/connexion#jeton=7f3a9c0e5b2d41f8a6c3e9b0d7f1a2c4";

ApiResult okWith(const Json& data) {
    ApiResult r;
    r.ok = true;
    r.status = 200;
    r.data = data;
    return r;
}
ApiResult refused(int status, const std::string& code, const std::string& message) {
    ApiResult r;
    r.status = status;
    r.code = code;
    r.message = message;
    return r;
}

bool inside(const Rect& outer, const Rect& in) { return in.w <= 0.0f || outer.expanded(0.5f).containsRect(in); }
bool apart(const Rect& a, const Rect& b) {
    if (a.w <= 0.0f || b.w <= 0.0f) return true;
    return !a.expanded(-0.25f).intersects(b.expanded(-0.25f));
}
/// A button's label fits its button (cframe::button keeps about 10 px a side).
bool labelFits(UIContext& ui, const std::string& label, float size, const Rect& r) {
    return r.w <= 0.0f || ui.text().measure(label, FontFace::Bold, ui.s(size)).x <= r.w - ui.s(20) + 0.5f;
}

// ------------------------------------------------------------------ a fake server

/// Knows one administrator (Nova); answers POST /admin/site/link as told; every other admin route with nothing to list.
class SiteServer final : public IHttpTransport {
public:
    struct Seen {
        std::string method, auth, body;
    };
    HttpResponse perform(const HttpRequest& rq) override {
        const size_t api = rq.url.find("/api/");
        const std::string path = api == std::string::npos ? rq.url : rq.url.substr(api);
        if (path == "/api/v1/auth/login")
            return reply(200, {{"ok", true},
                               {"data",
                                {{"player", {{"id", "00000000-0000-4000-8000-000000000001"}, {"username", "Nova"}, {"country_code", "FR"}, {"role", "admin"}}},
                                 {"session",
                                  {{"access_token", "access-token-000000000000000000"}, {"access_expires_at", "2099-01-01T00:00:00.000Z"},
                                   {"refresh_token", "refresh-token-00000000000000000"}, {"refresh_expires_at", "2099-02-01T00:00:00.000Z"}}}}},
                               {"request_id", "t"}});
        if (path == sitelink::kRoute) {
            std::lock_guard<std::mutex> lock(m);
            Seen s{rq.method, {}, rq.body};
            for (const auto& [k, v] : rq.headers)
                if (k == "Authorization") s.auth = v;
            seen.push_back(s);
            return reply(siteStatus, siteBody);
        }
        if (path.rfind("/api/v1/admin/", 0) == 0) return reply(200, {{"ok", true}, {"data", Json::object()}, {"request_id", "t"}});
        return reply(404, {{"ok", false}, {"error", {{"code", "NOT_FOUND"}, {"message", "NOT_FOUND"}}}, {"request_id", "t"}});
    }
    const char* name() const override { return "fake"; }

    void answer(int status, const Json& body) {
        std::lock_guard<std::mutex> lock(m);
        siteStatus = status;
        siteBody = body;
    }
    std::vector<Seen> requests() {
        std::lock_guard<std::mutex> lock(m);
        return seen;
    }

private:
    static HttpResponse reply(int status, const Json& body) {
        HttpResponse r;
        r.status = status;
        r.body = body.dump();
        r.headers["content-type"] = "application/json";
        return r;
    }
    std::mutex m;
    std::vector<Seen> seen;
    int siteStatus = 200;
    Json siteBody = {{"ok", true}, {"data", {{"url", kUrl}, {"expiresInSec", 300}}}, {"request_id", "t"}};
};

/// What the browser was given (the opener's own thread), and whether it « opens ».
struct Browser {
    std::mutex m;
    std::vector<std::string> urls;
    std::atomic<bool> works{true};
    std::atomic<int> calls{0};
    void install() {
        UrlOpener::setBackend([this](const std::string& url, std::string* error) {
            {
                std::lock_guard<std::mutex> lock(m);
                urls.push_back(url);
            }
            ++calls;
            if (works.load()) return true;
            if (error) *error = "aucun navigateur";
            return false;
        });
    }
    std::string last() {
        std::lock_guard<std::mutex> lock(m);
        return urls.empty() ? std::string() : urls.back();
    }
};

void key(SDL_Scancode sc, SDL_Keycode k) {
    SDL_Event down{};
    down.type = SDL_EVENT_KEY_DOWN;
    down.key.scancode = sc;
    down.key.key = k;
    down.key.down = true;
    SDL_PushEvent(&down);
    SDL_Event up = down;
    up.type = SDL_EVENT_KEY_UP;
    up.key.down = false;
    SDL_PushEvent(&up);
}

void pad(SDL_GamepadButton b) {
    SDL_Event down{};
    down.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    down.gbutton.button = static_cast<Uint8>(b);
    down.gbutton.down = true;
    SDL_PushEvent(&down);
    SDL_Event up = down;
    up.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
    up.gbutton.down = false;
    SDL_PushEvent(&up);
}

void click(float x, float y) {
    SDL_Event move{};
    move.type = SDL_EVENT_MOUSE_MOTION;
    move.motion.x = x;
    move.motion.y = y;
    move.motion.xrel = 2;
    SDL_PushEvent(&move);
    SDL_Event down{};
    down.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    down.button.button = SDL_BUTTON_LEFT;
    down.button.down = true;
    down.button.x = x;
    down.button.y = y;
    SDL_PushEvent(&down);
    SDL_Event up = down;
    up.type = SDL_EVENT_MOUSE_BUTTON_UP;
    up.button.down = false;
    SDL_PushEvent(&up);
}

struct Blank : Scene {
    void render(float) override {}
};

/// A headless game signed in as an administrator on SiteServer, the texts drawn recorded.
struct Rig {
    Application app;
    std::unique_ptr<GameServices> g;
    SiteServer* server = nullptr;
    std::vector<std::string> drawn;
    std::mutex drawnM;
    Rig(int w, int h, Language lang) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = w;
        cfg.height = h;
        cfg.vsync = false;
        app.init(cfg);
        app.headlessDt = 1.0f / 30.0f;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        app.onSceneRender = [this](bool covered) { g->ui.sceneInput = !covered; };
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->progression.asterionFilmSeen = true;
        g->settings.language = i18n::code(lang);
        g->applySettings();
        app.text().setListener([this](std::string_view s, const Rect&, const Rect&) {
            if (drawn.size() > 20000) drawn.erase(drawn.begin(), drawn.begin() + 10000);
            drawn.emplace_back(s);
        });
    }
    ~Rig() {
        app.text().setListener(nullptr);
        g->online.shutdown();
        app.shutdown();
        app.onSceneRender = nullptr;
        i18n::setLanguage(Language::French);
    }
    bool admin() {
        g->online.shutdown();
        auto t = std::make_unique<SiteServer>();
        server = t.get();
        const fs::path dir = fs::temp_directory_path() / ("cosmic_site_link_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        g->online.init(OnlineSettings{}, "http://127.0.0.1:9", std::move(t), dir);
        bool done = false;
        g->online.login("Nova", "good password", true, [&](const ApiResult&) { done = true; });
        for (int i = 0; i < 300 && !(done && g->online.isAdmin()); ++i) {
            g->online.update(0.02f);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return g->online.isAdmin();
    }
    void frames(int n) {
        for (int i = 0; i < n; ++i) {
            g->online.update(0.02f);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            app.runFrames(1);
        }
    }
    bool shows(const std::string& text) const {
        for (const std::string& d : drawn)
            if (d == text) return true;
        return false;
    }
    /// Frames until `text` is drawn (the answers come from other threads).
    bool waitShowing(const std::string& text, int tries = 600) {
        for (int i = 0; i < tries; ++i) {
            drawn.clear();
            frames(1);
            if (shows(text)) return true;
        }
        return false;
    }
    template <typename F>
    bool waitFor(F f, int tries = 600) {
        for (int i = 0; i < tries && !f(); ++i) frames(1);
        return f();
    }
};

}  // namespace

TEST_CASE("admin site link: the server's answer read, only a safe address opened") {
    CHECK(sitelink::acceptableUrl(kUrl));
    CHECK(sitelink::acceptableUrl("HTTPS://Gestion.Example.org"));
    CHECK(sitelink::acceptableUrl("https://gestion.example.org:8443/a?b=c"));
    CHECK(sitelink::acceptableUrl("http://localhost:8787/admin/site?t=1"));
    CHECK(sitelink::acceptableUrl("http://127.0.0.1:8787/x"));
    CHECK(sitelink::acceptableUrl("http://[::1]:8787/x"));
    for (const char* bad : {"", "http://gestion.example.org/x", "javascript:alert(1)", "file:///etc/passwd", "ftp://example.org", "https://",
                            "https:///path", "https://user@evil.example/x", "https://exa mple.org", "https://example.org/\x01", "https://example.org\\@evil",
                            "https://example.org/<script>", "https://exämple.org", "http://localhost.evil.example/x", "//example.org/x"})
        CHECK(!sitelink::acceptableUrl(bad));
    CHECK(!sitelink::acceptableUrl("https://example.org/" + std::string(sitelink::kMaxUrl, 'a')));

    sitelink::Answer a = sitelink::readAnswer(okWith({{"url", kUrl}, {"expiresInSec", 300}}));
    CHECK(a.ok && a.url == kUrl && a.expiresInSec == 300 && a.error.empty());
    a = sitelink::readAnswer(okWith({{"url", kUrl}}));  // no validity said: the usual five minutes
    CHECK(a.ok && a.expiresInSec == sitelink::kDefaultExpiry);
    for (const Json& e : {Json(0), Json(-5), Json(999999), Json("300"), Json(nullptr)}) {
        a = sitelink::readAnswer(okWith({{"url", kUrl}, {"expiresInSec", e}}));
        CHECK(a.ok && a.expiresInSec == sitelink::kDefaultExpiry);
    }
    a = sitelink::readAnswer(okWith({{"url", kUrl}, {"expiresInSec", 120}}));
    CHECK(a.expiresInSec == 120);
    for (const Json& d : {Json::object(), Json{{"url", "http://evil.example/x"}}, Json{{"url", 42}}, Json::array(), Json("https://x.org")}) {
        a = sitelink::readAnswer(okWith(d));
        CHECK(!a.ok && a.url.empty() && a.error == "Le serveur a répondu sans lien valable.");
    }
    a = sitelink::readAnswer(refused(401, "UNAUTHORIZED", "Session expirée : reconnectez-vous."));
    CHECK(!a.ok && a.error == "Session expirée : reconnectez-vous.");
    a = sitelink::readAnswer(refused(500, "INTERNAL", ""));
    CHECK(!a.ok && a.error == "Le serveur a refusé la demande.");
    ApiResult net;
    net.net = NetError::Timeout;
    a = sitelink::readAnswer(net);
    CHECK(!a.ok && a.error == "Serveur injoignable : aucun lien créé. Vérifie la connexion, puis réessaie.");

    CHECK(sitelink::validityText(300) == "5 minutes");
    CHECK(sitelink::validityText(60) == "1 minute");
    CHECK(sitelink::validityText(89) == "1 minute");
    CHECK(sitelink::validityText(90) == "2 minutes");
    CHECK(sitelink::validityText(45) == "45 secondes");
    CHECK(sitelink::validityText(1) == "1 seconde");
}

TEST_CASE("admin site link: the steps — asked, opened, browser failed, copied, expired") {
    Flow f;
    CHECK(f.state() == Flow::State::Idle && !f.busy() && f.message().empty());
    CHECK(f.answered(sitelink::readAnswer(okWith({{"url", kUrl}})), 0.0).empty());  // nothing asked: nothing taken
    // Asked, refused: said, nothing kept.
    CHECK(f.start());
    CHECK(f.busy() && !f.start());  // one at a time
    CHECK(f.answered(sitelink::readAnswer(refused(403, "FORBIDDEN", "Refusé.")), 10.0).empty());
    CHECK(f.state() == Flow::State::Failed && f.messageIsError() && f.message() == "Refusé.");
    CHECK(f.link().empty() && !f.canCopy(10.0));
    // Asked, answered, opened: the link forgotten at once (one use), the validity said.
    CHECK(f.start());
    CHECK(f.message().empty());
    CHECK(f.answered(sitelink::readAnswer(okWith({{"url", kUrl}, {"expiresInSec", 300}})), 100.0) == kUrl);
    CHECK(f.state() == Flow::State::Opening && f.busy());
    f.opened(true, 101.0);
    CHECK(f.state() == Flow::State::Opened && !f.busy());
    CHECK(f.message() == "Site ouvert dans ton navigateur (lien valable 5 minutes)" && !f.messageIsError());
    CHECK(f.link().empty() && !f.canCopy(101.0));
    f.opened(false, 102.0);  // nothing under way: ignored
    CHECK(f.state() == Flow::State::Opened);
    // The browser does not open: « Copier le lien » while it is valid, then forgotten.
    CHECK(f.start());
    CHECK(f.answered(sitelink::readAnswer(okWith({{"url", kUrl}, {"expiresInSec", 120}})), 200.0) == kUrl);
    f.opened(false, 203.0);
    CHECK(f.state() == Flow::State::BrowserFailed && f.messageIsError());
    CHECK(f.canCopy(203.0) && f.link() == kUrl);
    f.copied(true);
    CHECK(!f.messageIsError() && f.message().find("Lien copié") == 0);
    f.copied(false);
    CHECK(f.messageIsError() && f.message() == "Le presse-papiers a refusé le lien.");
    f.tick(319.0);
    CHECK(f.canCopy(319.0));
    CHECK(!f.canCopy(320.0));
    f.tick(320.0);
    CHECK(f.state() == Flow::State::Idle && f.link().empty() && !f.canCopy(320.0));
    CHECK(!f.messageIsError() && f.message().find("Lien expiré") == 0);
    // The browser answered after the link expired (a slow system): nothing to copy.
    CHECK(f.start());
    CHECK(f.answered(sitelink::readAnswer(okWith({{"url", kUrl}, {"expiresInSec", 5}})), 400.0) == kUrl);
    f.opened(false, 406.0);
    CHECK(f.state() == Flow::State::Failed && f.link().empty() && !f.canCopy(406.0));
    // Cancelled (the role gone): back to nothing, nothing said.
    CHECK(f.start());
    f.cancel();
    CHECK(f.state() == Flow::State::Idle && f.message().empty() && !f.busy());
}

TEST_CASE("admin site link: the buttons and the header of « Assets » measured (1280×720, 1920×1080, FR / EN)") {
    Rig r(1280, 720, Language::French);
    r.app.pushScene(std::make_unique<Blank>());
    for (const Language lang : {Language::French, Language::English}) {
        i18n::setLanguage(lang);
        for (const Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}}) {
            r.app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
            r.app.renderer().refreshOutputSize();
            r.app.runFrames(1);
            r.app.renderer().refreshOutputSize();
            UIContext& ui = r.g->ui;
            ui.begin(r.app, 1.0f / 60.0f);
            CHECK(ui.screenW() == size.x && ui.screenH() == size.y);
            const Rect in = adminnav::sectionInner(ui, "assets");
            const Rect row{in.x, in.y, in.w, ui.s(46)};
            for (const bool site : {false, true})
                for (const bool copy : {false, true}) {
                    if (copy && !site) continue;
                    for (const int unused : {0, 1563, 123456}) {
                        const AdminAssets::ToolbarLayout T = AdminAssets::toolbarLayout(ui, row, unused, site, copy);
                        std::vector<Rect> all = {T.search, T.unused, T.grid, T.list};
                        if (site) {
                            all.push_back(T.site.open);
                            if (copy) all.push_back(T.site.copy);
                            CHECK(T.site.open.w > 0.0f);
                            CHECK((T.site.copy.w > 0.0f) == copy);
                            CHECK(T.site.size >= 13.0f);
                            // Room enough: never shortened in these windows.
                            CHECK(T.site.openShown == sitelink::openLabel());
                            CHECK(labelFits(ui, T.site.openShown, T.site.size, T.site.open));
                            CHECK(labelFits(ui, T.site.busyShown, T.site.size, T.site.open));
                            if (copy) CHECK(labelFits(ui, T.site.copyShown, T.site.size, T.site.copy));
                        } else {
                            CHECK(T.site.open.w == 0.0f);
                        }
                        for (size_t i = 0; i < all.size(); ++i) {
                            CHECK(inside(row, all[i]));
                            for (size_t k = i + 1; k < all.size(); ++k) CHECK(apart(all[i], all[k]));
                        }
                        CHECK(T.search.w >= ui.s(120) - 0.5f);
                        CHECK(labelFits(ui, T.unusedLabel, 16, T.unused));
                        CHECK(labelFits(ui, "Grille", 16, T.grid));
                        CHECK(labelFits(ui, "Liste", 16, T.list));
                    }
                }
            // A row with hardly any room: the buttons stay in it, their labels shortened to fit.
            const sitelink::ButtonsLayout L = sitelink::buttonsLayout(ui, in.x + ui.s(200), in.y, ui.s(46), in.x, true);
            CHECK(L.copy.x >= in.x - 0.5f && apart(L.copy, L.open) && L.open.right() <= in.x + ui.s(200) + 0.5f);
            CHECK(labelFits(ui, L.openShown, L.size, L.open) && labelFits(ui, L.copyShown, L.size, L.copy));
            ui.end();
        }
    }
    i18n::setLanguage(Language::French);
}

TEST_CASE("admin site link: keyboard, gamepad, mouse and the dashboard's card — asked with the session, opened off the main thread") {
    for (const Vec2 size : {Vec2{1920, 1080}, Vec2{1280, 720}}) {
        Rig r(static_cast<int>(size.x), static_cast<int>(size.y), Language::French);
        CHECK(r.admin());
        Browser browser;
        browser.install();
        std::error_code ec;
        fs::remove(adminnav::stateFile(), ec);
        r.app.pushScene(makeAdmin(*r.g, "assets"));
        UIContext& ui = r.g->ui;
        const std::string openId = "admin/assets/siteopen", copyId = "admin/assets/sitecopy";
        CHECK(r.waitFor([&] { return ui.navigable(openId); }));
        CHECK(r.waitShowing("Ouvrir le site de gestion"));

        // Keyboard: Entrée on the button. The link asked with the game's session, the browser given exactly it.
        ui.setFocus(openId);
        r.frames(1);
        key(SDL_SCANCODE_RETURN, SDLK_RETURN);
        CHECK(r.waitFor([&] { return browser.calls.load() == 1; }));
        CHECK(browser.last() == kUrl);
        CHECK(r.waitShowing("Site ouvert dans ton navigateur (lien valable 5 minutes)"));
        {
            const std::vector<SiteServer::Seen> seen = r.server->requests();
            CHECK(seen.size() == 1);
            CHECK(seen[0].method == "POST" && seen[0].body == "{}");
            CHECK(seen[0].auth == "Bearer access-token-000000000000000000");
        }

        // Gamepad: A on the button; the browser does not open — the error, then « Copier le lien », which copies it.
        browser.works = false;
        ui.setFocus(openId);
        r.frames(1);
        pad(SDL_GAMEPAD_BUTTON_SOUTH);
        CHECK(r.waitFor([&] { return browser.calls.load() == 2; }));
        CHECK(r.waitShowing("Le navigateur ne s'est pas ouvert : « Copier le lien », puis colle-le dans ton navigateur."));
        CHECK(r.waitFor([&] { return ui.navigable(copyId); }));
        CHECK(r.shows("Copier le lien"));
        SDL_SetClipboardText("autre chose");
        ui.setFocus(copyId);
        r.frames(1);
        pad(SDL_GAMEPAD_BUTTON_SOUTH);
        CHECK(r.waitShowing("Lien copié : colle-le dans la barre d'adresse de ton navigateur (une seule utilisation)."));
        if (char* clip = SDL_GetClipboardText()) {
            CHECK(std::string(clip) == kUrl);
            SDL_free(clip);
        }
        SDL_SetClipboardText("");

        // Mouse: a click on the button where the header's layout puts it.
        browser.works = true;
        CHECK(r.waitFor([&] { return sharedAssetCatalog(r.g->content) != nullptr; }, 3000));
        r.frames(2);
        const Rect in = adminnav::sectionInner(ui, "assets");
        const AdminAssets::ToolbarLayout T =
            AdminAssets::toolbarLayout(ui, {in.x, in.y, in.w, ui.s(46)}, sharedAssetCatalog(r.g->content)->unusedCount(), true, true);
        click(T.site.open.center().x, T.site.open.center().y);
        CHECK(r.waitFor([&] { return browser.calls.load() == 3; }));
        CHECK(r.waitShowing("Site ouvert dans ton navigateur (lien valable 5 minutes)"));
        CHECK(r.waitFor([&] { return !ui.navigable(copyId); }));  // opened: nothing left to copy

        // A refusal: the server's words, nothing opened.
        r.server->answer(403, {{"ok", false}, {"error", {{"code", "FORBIDDEN"}, {"message", "Réservé aux administrateurs."}}}, {"request_id", "t"}});
        ui.setFocus(openId);
        r.frames(1);
        key(SDL_SCANCODE_RETURN, SDLK_RETURN);
        CHECK(r.waitShowing("Réservé aux administrateurs."));
        CHECK(browser.calls.load() == 3);

        // The dashboard's card: Entrée on it opens the site too.
        r.server->answer(200, {{"ok", true}, {"data", {{"url", kUrl}, {"expiresInSec", 300}}}, {"request_id", "t"}});
        r.app.switchScene(makeAdmin(*r.g, "dashboard"), 0.0f);
        std::string card;
        CHECK(r.waitFor([&] {
            for (int i = 0; i < 12 && card.empty(); ++i)
                if (ui.navigable("admin/dash/cardassets" + std::to_string(i))) card = "admin/dash/cardassets" + std::to_string(i);
            return !card.empty();
        }));
        CHECK(r.waitShowing("Site de gestion"));
        ui.setFocus(card);
        r.frames(1);
        key(SDL_SCANCODE_RETURN, SDLK_RETURN);
        CHECK(r.waitFor([&] { return browser.calls.load() == 4; }));
        CHECK(r.waitShowing("Site ouvert dans ton navigateur (lien valable 5 minutes)"));

        // « Unknown route »: the role is gone, the screen closes, nothing opened.
        r.server->answer(404, {{"ok", false}, {"error", {{"code", "NOT_FOUND"}, {"message", "NOT_FOUND"}}}, {"request_id", "t"}});
        ui.setFocus(card);
        r.frames(1);
        key(SDL_SCANCODE_RETURN, SDLK_RETURN);
        CHECK(r.waitFor([&] { return r.server->requests().size() == 6; }));
        r.frames(40);
        CHECK(!ui.navigable(card));
        CHECK(browser.calls.load() == 4);
        UrlOpener::setBackend({});
    }
}

TEST_CASE("admin site link: offline, nothing offered; its texts in English, nothing left in French") {
    Rig r(1280, 720, Language::French);
    r.app.pushScene(std::make_unique<Blank>());
    std::vector<std::pair<std::string, bool>> said;
    AdminSiteLink site(*r.g, [&](const std::string& m, bool e) { said.emplace_back(m, e); }, [](const ApiResult&) { return false; });
    CHECK(!site.available());  // not signed in: never offered
    UIContext& ui = r.g->ui;
    ui.begin(r.app, 1.0f / 60.0f);
    CHECK(site.drawButtons(ui, 500.0f, 10.0f, 40.0f, 0.0f) == 500.0f);  // nothing drawn
    ui.end();
    // Without Cosmic Online: asked anyway (a stale card), the refusal said, nothing opened.
    site.start();
    r.frames(2);
    CHECK(site.flow().state() == Flow::State::Failed);
    CHECK(!said.empty() && said.back().second);

    i18n::setLanguage(Language::English);
    i18n::startAudit();
    const std::vector<std::string> texts = {
        sitelink::openLabel(), sitelink::busyLabel(), sitelink::copyLabel(), "Site de gestion", "Les assets du jeu, dans ton navigateur.",
        "Connexion par un lien à usage unique, créé pour ton compte.", "Création du lien…", "Ouverture du navigateur…",
        "Site ouvert dans ton navigateur (lien valable " + sitelink::validityText(300) + ")",
        "Site ouvert dans ton navigateur (lien valable " + sitelink::validityText(60) + ")",
        "Site ouvert dans ton navigateur (lien valable " + sitelink::validityText(45) + ")",
        "Site ouvert dans ton navigateur (lien valable " + sitelink::validityText(1) + ")",
        "Le navigateur ne s'est pas ouvert : « Copier le lien », puis colle-le dans ton navigateur.",
        "Le navigateur ne s'est pas ouvert et le lien a expiré : ouvre le site à nouveau.",
        "Lien expiré : « Ouvrir le site de gestion » en crée un nouveau.",
        sitelink::communityLabel(), "Lien expiré : « Ouvrir mon compte sur le site » en crée un nouveau.",
        "Lien copié : colle-le dans la barre d'adresse de ton navigateur (une seule utilisation).", "Le presse-papiers a refusé le lien.",
        "Serveur injoignable : aucun lien créé. Vérifie la connexion, puis réessaie.", "Le serveur a répondu sans lien valable.",
        "Le serveur a refusé la demande."};
    for (const std::string& t : texts) (void)i18n::tr(t);
    const std::vector<i18n::AuditFinding> found = i18n::auditFindings();
    for (const auto& f : found) std::fprintf(stderr, "  [%s] %s -> %s (%s)\n", f.reason.c_str(), f.text.c_str(), f.shown.c_str(), f.part.c_str());
    CHECK(found.empty());
    CHECK(i18n::tr("Site ouvert dans ton navigateur (lien valable 5 minutes)") == "Site opened in your browser (link valid for 5 minutes)");
    i18n::stopAudit();
    i18n::setLanguage(Language::French);
}

TEST_CASE("admin preview (2.165): everything unlocked while on, nothing written, the saves back as they were once off") {
    Rig r(1280, 720, Language::French);
    GameServices& g = *r.g;
    g.setAdminPreview(true);
    CHECK(!g.adminPreview());  // a player: never
    CHECK(r.admin());
    const int achievementsBefore = g.achievements.unlockedCount(), doneBefore = g.progression.completedCount(), xpBefore = g.companion.xp;
    const bool unlockAllBefore = g.progression.unlockAll;
    g.progression.save();
    FileUtil::flushWrites();
    const auto fileBefore = FileUtil::readText(Paths::savesDir() / "progress.json");

    g.setAdminPreview(true);
    CHECK(g.adminPreview());
    CHECK(g.achievements.unlockedCount() == static_cast<int>(g.achievementCatalog.achievements().size()));
    CHECK(g.progression.unlockAll);
    CHECK(g.progression.completedCount() > doneBefore);
    for (const auto& s : Companion::allSpecies()) CHECK(g.companion.levelOfSpecies(s.id) >= Companion::kSupernovaLevel);
    const CosmeticProgress p = g.cosmeticProgress();
    for (const auto& item : g.cosmetics.items()) CHECK(cosmeticUnlocked(item, p));
    g.progression.save();  // nothing reaches the disk
    g.companion.save();
    FileUtil::flushWrites();
    CHECK(FileUtil::readText(Paths::savesDir() / "progress.json") == fileBefore);

    g.setAdminPreview(false);
    CHECK(!g.adminPreview());
    CHECK(g.achievements.unlockedCount() == achievementsBefore);
    CHECK(g.progression.completedCount() == doneBefore);
    CHECK(g.progression.unlockAll == unlockAllBefore);
    CHECK(g.companion.xp == xpBefore);
    g.progression.save();  // written again
    FileUtil::flushWrites();
    CHECK(!FileUtil::frozen(Paths::savesDir() / "progress.json"));
}
