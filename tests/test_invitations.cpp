// 0305 (docs/RAIDS.md §30, docs/COOP.md § 14): the invitations told during a run. The pulse (GET /invitations/pulse) reads
// them as soon as someone invites this player — the administrators' tests (their raid named: Asterion or L'Horloger), the
// friends' rooms — and only then; an older server (404) leaves the slower reads alone. The banner of a run is placed in
// the first free place of the top band (never over what the scene keeps, none when nothing is free) and measured into its
// width in French and in English.

#include <SDL3/SDL.h>

#include <chrono>
#include <cmath>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Json.h"
#include "engine/core/Scene.h"
#include "game/GameServices.h"
#include "game/online/HttpTransport.h"
#include "game/online/OnlineService.h"
#include "game/online/Raids.h"
#include "game/raid/RaidTestRelay.h"
#include "tests/TestFramework.h"
#include "ui/online/OnlineToasts.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/RaidTestAnswer.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;
namespace fs = std::filesystem;

namespace {

HttpResponse reply(int status, const Json& body) {
    HttpResponse r;
    r.status = status;
    r.body = body.dump();
    r.headers["content-type"] = "application/json";
    return r;
}
HttpResponse okData(const Json& data) { return reply(200, {{"ok", true}, {"data", data}, {"request_id", "t"}}); }
HttpResponse notFound() { return reply(404, {{"ok", false}, {"error", {{"code", "NOT_FOUND"}, {"message", "NOT_FOUND"}}}, {"request_id", "t"}}); }

int64_t nowSeconds() {
    return static_cast<int64_t>(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count());
}

/// A server that invites the player once: a test of L'Horloger (one zone) by Lyra, a room of Kael's.
struct InviteServer {
    std::mutex m;
    bool pulseMissing = false;  // a server before 0305
    std::string invitedAt = "2026-12-11T10:00:00.000Z";
    int pulses = 0, reads = 0;
    const int64_t sent = nowSeconds() - 5;  // when Kael invited (the room's `at`) and Lyra (the test's)

    HttpResponse handle(const HttpRequest& rq) {
        std::lock_guard lock(m);
        const size_t api = rq.url.find("/api/");
        const std::string path = api == std::string::npos ? rq.url : rq.url.substr(api);
        if (path == "/api/v1/health") return okData({{"status", "ok"}});
        if (path == "/api/v1/auth/login")
            return okData({{"player", {{"id", "11111111-1111-4111-8111-111111111111"}, {"username", "Nova"}, {"country_code", "FR"}}},
                           {"session",
                            {{"access_token", "access-token-000000000000000000"}, {"access_expires_at", "2099-01-01T00:00:00.000Z"},
                             {"refresh_token", "refresh-token-00000000000000000"}, {"refresh_expires_at", "2099-02-01T00:00:00.000Z"}}}});
        const int64_t now = nowSeconds();
        if (path == "/api/v1/invitations/pulse") {
            ++pulses;
            if (pulseMissing) return notFound();
            return okData({{"invited_at", invitedAt}, {"server_time", raids::isoUtc(now)}, {"poll_seconds", 4}});
        }
        if (path == "/api/v1/coop/invitations") {
            ++reads;
            const Json room = {{"room", "22222222-2222-4222-8222-222222222222"},
                               {"title", "Les Ruines Suspendues"},
                               {"level", "sylvanox_03"},
                               {"host", {{"id", "33333333-3333-4333-8333-333333333333"}, {"username", "Kael"}}},
                               {"started", false},
                               {"players", 1},
                               {"max_players", 3},
                               {"at", raids::isoUtc(sent)}};
            const Json test = {{"test_id", "44444444-4444-4444-8444-444444444444"},
                               {"mode", "zone"},
                               {"raid", "horloger"},
                               {"title", "L'Horloger · une zone"},
                               {"config", {{"branch", "horloger_serre"}, {"zone", 1}, {"players", 2}}},
                               {"group", 0},
                               {"invincible", false},
                               {"admin", {{"id", "55555555-5555-4555-8555-555555555555"}, {"username", "Lyra"}}},
                               {"created_at", raids::isoUtc(sent)},
                               {"expires_at", raids::isoUtc(sent + 180)},
                               {"status", "pending"},
                               {"seen_at", nullptr}};
            return okData({{"invitations", Json::array({room})}, {"raid_tests", Json::array({test})}, {"server_time", raids::isoUtc(now)}});
        }
        return notFound();
    }
};

class Transport final : public IHttpTransport {
public:
    explicit Transport(std::shared_ptr<InviteServer> s) : s_(std::move(s)) {}
    HttpResponse perform(const HttpRequest& rq) override { return s_->handle(rq); }
    const char* name() const override { return "fake"; }

private:
    std::shared_ptr<InviteServer> s_;
};

template <typename Pred>
bool pump(OnlineService& svc, Pred done, int timeoutMs = 4000, float dt = 0.25f) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < end) {
        svc.update(dt);
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    svc.update(dt);
    return done();
}

struct Harness {
    std::shared_ptr<InviteServer> server = std::make_shared<InviteServer>();
    fs::path dir;
    OnlineService svc;
    explicit Harness(const std::string& name) {
        dir = fs::temp_directory_path() / ("cosmic_invites_" + name + "_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::create_directories(dir);
        svc.init(OnlineSettings{}, "http://127.0.0.1:9", std::make_unique<Transport>(server), dir);
    }
    ~Harness() {
        svc.shutdown();
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
    bool login() {
        bool done = false, ok = false;
        svc.login("Nova", "good password", true, [&](const ApiResult& r) {
            done = true;
            ok = r.ok;
        });
        pump(svc, [&] { return done; }, 3000, 0.016f);
        return ok;
    }
    int pulses() {
        std::lock_guard lock(server->m);
        return server->pulses;
    }
    int reads() {
        std::lock_guard lock(server->m);
        return server->reads;
    }
};

bool apart(const Rect& a, const Rect& b, float gap) {
    const Rect w{a.x - gap + 0.01f, a.y - gap + 0.01f, a.w + 2.0f * gap - 0.02f, a.h + 2.0f * gap - 0.02f};
    return b.empty() || !w.intersects(b);
}

struct Blank : Scene {
    void render(float) override {}
};

}  // namespace

TEST_CASE("invitations (0305): the pulse reads them once when someone invites — the raid named, each told once as an invitation") {
    Harness h("pulse");
    CHECK(h.login());
    // The first pulse (2 s after the login): never invited before → the invitations read at once.
    CHECK(pump(h.svc, [&] { return h.svc.pendingInvitations().size() == 2; }));
    const auto list = h.svc.pendingInvitations();
    if (list.size() == 2) {
        CHECK(list[0].kind == OnlineService::PendingInvitation::Kind::RaidTest);
        CHECK(list[0].title == "Test de L'Horloger");
        CHECK(list[0].from == "Lyra");
        CHECK(list[0].detail == "une zone");
        CHECK(list[1].kind == OnlineService::PendingInvitation::Kind::CoopRoom);
        CHECK(list[1].from == "Kael");
        CHECK(list[1].detail == "Les Ruines Suspendues" && list[1].detailVerbatim);
    }
    // Told once each, as invitations (a run shows them as a banner; the other notifications wait for its end).
    const auto told = h.svc.takeInvitationNotifications();
    CHECK(told.size() == 2);
    bool test = false, room = false;
    for (const auto& n : told) {
        CHECK(n.invitation);
        test = test || (n.title == "Invitation à un test de L'Horloger" && n.text.find("Lyra vous invite (une zone)") == 0);
        room = room || (n.title == "Invitation à jouer en équipe" && n.text == "Kael vous invite dans son salon : Les Ruines Suspendues.");
    }
    CHECK(test && room);
    for (const auto& n : h.svc.takeNotifications()) CHECK(!n.invitation);
    // Nothing new: the pulses go on (every 4 s), the invitations are not read again, nothing told twice.
    const int reads = h.reads(), pulses = h.pulses();
    CHECK(reads == 1);
    pump(h.svc, [&] { return h.pulses() >= pulses + 2; });
    CHECK(h.pulses() >= pulses + 2);
    CHECK(h.reads() == reads);
    CHECK(h.svc.takeInvitationNotifications().empty());
    // Invited again: read at the next pulse.
    {
        std::lock_guard lock(h.server->m);
        h.server->invitedAt = "2026-12-11T10:05:00.000Z";
    }
    CHECK(pump(h.svc, [&] { return h.reads() == reads + 1; }));
    // « Plus tard » on the room: no longer offered by the pause.
    h.svc.dismissInvitation(list.size() == 2 ? list[1].key : std::string());
    CHECK(h.svc.pendingInvitations().size() == 1);
}

TEST_CASE("invitations (0305): an older server without the pulse — asked once, then left alone") {
    Harness h("nopulse");
    h.server->pulseMissing = true;
    CHECK(h.login());
    CHECK(pump(h.svc, [&] { return h.pulses() >= 1 && !h.svc.pulseAvailable(); }));
    const int pulses = h.pulses();
    for (int i = 0; i < 40; ++i) {
        h.svc.update(0.25f);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    CHECK(h.pulses() == pulses);
}

TEST_CASE("invitations (0305): a test names its raid — Asterion or L'Horloger, a whole raid with its groups") {
    CHECK(raids::horlogerTest(Json{{"raid", "horloger"}}));
    CHECK(!raids::horlogerTest(Json{{"raid", "asterion"}}));
    // A server before 0305: by the settings.
    CHECK(raids::horlogerTest(Json{{"mode", "zone"}, {"config", {{"branch", "horloger_serre"}}}}));
    CHECK(raids::horlogerTest(Json{{"mode", "zone"}, {"config", {{"branch", "essai_cadran"}}}}));
    CHECK(!raids::horlogerTest(Json{{"mode", "zone"}, {"config", {{"branch", "asterion_nord"}}}}));
    CHECK(raids::horlogerTest(Json{{"mode", "raid"}, {"config", {{"raid", "horloger"}}}}));
    CHECK(!raids::horlogerTest(Json{{"mode", "raid"}, {"config", Json::object()}}));
    raid::RelayedTestConfig c;
    c.fullRaid = true;
    c.raid = "horloger";
    c.raidPlayers = 16;
    const Json inv = {{"mode", "raid"}, {"raid", "horloger"}, {"config", c.toJson()}, {"group", 1}};
    CHECK(raidtest::testTitle(inv) == "Test de L'Horloger");
    const std::string d = raidtest::describe(inv);
    CHECK(d.find("L'Horloger, raid complet simulé : 16 joueurs en " + std::to_string(c.groupCount())) == 0);
    CHECK(d.find("Groupe 2") != std::string::npos);
    raid::RelayedTestConfig a;
    a.fullRaid = true;
    a.raidPlayers = 35;
    const Json asterion = {{"mode", "raid"}, {"config", a.toJson()}, {"group", 0}};
    CHECK(raidtest::testTitle(asterion) == "Test d'Asterion");
    CHECK(raidtest::describe(asterion).find("Asterion, raid complet simulé : 35 joueurs en 7 groupes") == 0);
}

TEST_CASE("invitations (0305): the banner's place — the top band, clear of every block kept, none when nothing is free") {
    const float W = 1280.0f, maxY = 720.0f * 0.45f, margin = 12.0f, gap = 8.0f;
    const Vec2 size{520.0f, 120.0f};
    // Nothing to avoid: centred at the top.
    auto r = OnlineToasts::placeBanner(size, {}, W, maxY, margin, gap);
    CHECK(r && std::abs(r->x - (W - size.x) * 0.5f) < 0.5f && std::abs(r->y - margin) < 0.5f);
    // A block at the top centre: beside it, never on it.
    const Rect hud{(W - 600.0f) * 0.5f, 0.0f, 600.0f, 90.0f};
    r = OnlineToasts::placeBanner(size, {hud}, W, maxY, margin, gap);
    CHECK(r && apart(*r, hud, gap));
    // The whole top band taken: lower, still above maxY.
    const Rect band{0.0f, 0.0f, W, 160.0f};
    r = OnlineToasts::placeBanner(size, {band}, W, maxY, margin, gap);
    CHECK(r && r->y >= band.bottom() + gap - 0.5f && r->bottom() <= maxY + 0.5f);
    // Nothing free (or too wide for the window): none — it waits.
    CHECK(!OnlineToasts::placeBanner(size, {Rect{0.0f, 0.0f, W, 720.0f}}, W, maxY, margin, gap));
    CHECK(!OnlineToasts::placeBanner({W, 100.0f}, {}, W, maxY, margin, gap));
    // Random HUDs: wherever it goes, apart from each block, inside the window and the band.
    std::mt19937 rng(305);
    std::uniform_real_distribution<float> X(0.0f, W), Y(0.0f, 400.0f), S(20.0f, 420.0f);
    int placed = 0;
    for (int k = 0; k < 400; ++k) {
        std::vector<Rect> avoid;
        const int n = 1 + k % 7;
        for (int i = 0; i < n; ++i) avoid.push_back({X(rng), Y(rng), S(rng), S(rng) * 0.5f});
        const auto p = OnlineToasts::placeBanner(size, avoid, W, maxY, margin, gap);
        if (!p) continue;
        ++placed;
        bool ok = p->x >= margin - 0.5f && p->right() <= W - margin + 0.5f && p->y >= margin - 0.5f && p->bottom() <= maxY + 0.5f;
        for (const Rect& a : avoid) ok = ok && apart(*p, a, gap);
        CHECK(ok);
    }
    CHECK(placed > 50);
}

TEST_CASE("invitations (0305): the banner measured — its title, text and hint inside it, French and English") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        app.pushScene(std::make_unique<Blank>());
        OnlineService::Notification n;
        n.kind = OnlineService::Notification::Kind::Friend;
        n.invitation = true;
        n.title = "Invitation à un test de L'Horloger";
        n.text = "Capitaine_Nebuleuse vous invite (raid complet simulé) : répondez sous 3 minutes dans COOPÉRATION (Invitations reçues) ou "
                 "NOTIFICATIONS.";
        for (const Language lang : {Language::French, Language::English}) {
            i18n::setLanguage(lang);
            for (const Vec2 sz : {Vec2{1280, 720}, Vec2{1920, 1080}, Vec2{800, 600}}) {
                app.setWindowSize(static_cast<int>(sz.x), static_cast<int>(sz.y));
                app.renderer().refreshOutputSize();
                app.runFrames(1);
                app.renderer().refreshOutputSize();
                UIContext& ui = g.ui;
                ui.begin(app, 1.0f / 60.0f);
                const float bw = std::min(ui.s(520), ui.screenW() - ui.s(32));
                const OnlineToasts::Banner b = OnlineToasts::layoutBanner(ui, n, bw);
                const float textW = bw - ui.s(14) * 2.0f - ui.s(6);
                CHECK(!b.body.empty() && b.body.size() <= 3 && !b.hint.empty() && b.hint.size() <= 2);
                CHECK(ui.text().measure(n.title, FontFace::Bold, ui.s(b.titleSize)).x <= textW + 0.5f ||
                      b.titleSize <= 17.0f * 0.75f + 0.01f);  // else shortened with « … » as it is drawn
                {
                    i18n::Verbatim shown(true);  // the lines are already translated: drawn as they are (raidui::drawLines)
                    for (const std::string& l : b.body) CHECK(ui.text().measure(l, FontFace::Body, ui.s(15)).x <= textW + 0.5f);
                    for (const std::string& l : b.hint) CHECK(ui.text().measure(l, FontFace::Body, ui.s(13)).x <= textW + 0.5f);
                }
                // Small enough to find a place in the top band of an empty screen.
                CHECK(b.size.y < ui.screenH() * 0.45f - ui.s(12));
                CHECK(OnlineToasts::placeBanner(b.size, {}, ui.screenW(), ui.screenH() * 0.45f, ui.s(12), ui.s(8)).has_value());
                ui.end();
            }
        }
        i18n::setLanguage(Language::French);
    }
    app.shutdown();
}

namespace {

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

struct DrawnText {
    std::string text;
    Rect box, clip;
};

/// A text's ink (its line box less the room above and below the letters).
Rect ink(const Rect& r) { return {r.x + 0.5f, r.y + r.h * 0.12f, std::max(0.0f, r.w - 1.0f), r.h * 0.76f}; }

}  // namespace

TEST_CASE("invitations (0305): « INVITATIONS REÇUES » — a test and a room, nothing over anything, French and English, the keyboard") {
    const std::string kTest = "44444444-4444-4444-8444-444444444444", kRoom = "22222222-2222-4222-8222-222222222222";
    for (auto [W, H] : {std::pair{1280, 720}, std::pair{1920, 1080}, std::pair{1024, 768}, std::pair{1280, 600}})
        for (const Language lang : {Language::French, Language::English}) {
            SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
            Application app;
            AppConfig cfg;
            cfg.headless = true;
            cfg.width = W;
            cfg.height = H;
            cfg.vsync = false;
            CHECK(app.init(cfg));
            app.headlessDt = 1.0f / 30.0f;
            std::vector<DrawnText> drawn;
            {
                GameServices g(app);
                g.loadAll();
                g.progression.tutorial = "finished";
                g.settings.gameplay.attractTrailer = false;
                g.progression.asterionFilmSeen = true;
                g.settings.language = i18n::code(lang);
                g.applySettings();
                // Signed in to a server that invites: a test of L'Horloger by Lyra, a room of Kael's.
                auto server = std::make_shared<InviteServer>();
                const fs::path dir = fs::temp_directory_path() / ("cosmic_invites_window_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
                g.online.shutdown();
                g.online.init(OnlineSettings{}, "http://127.0.0.1:9", std::make_unique<Transport>(server), dir);
                bool done = false;
                g.online.login("Nova", "good password", true, [&](const ApiResult&) { done = true; });
                CHECK(pump(g.online, [&] { return done && g.online.pendingInvitations().size() == 2; }, 4000, 0.25f));
                g.online.takeInvitationNotifications();  // told elsewhere (the banner): only the window is drawn here
                g.online.takeNotifications();
                if (lang == Language::English) i18n::startAudit();
                TextRenderer& t = app.text();
                t.setListener([&drawn](std::string_view s, const Rect& box, const Rect& clip) { drawn.push_back({std::string(s), box, clip}); });
                app.pushScene(std::make_unique<Blank>());
                std::unique_ptr<Scene> left;
                app.pushScene(makeInvitationsReceived(g, [&left](std::unique_ptr<Scene> next) { left = std::move(next); }));
                app.runFrames(10);
                drawn.clear();
                app.runFrames(1);
                UIContext& ui = g.ui;
                const float s = ui.s(1.0f), sw = ui.screenW(), sh = ui.screenH();
                const float w = std::min(940.0f * s, sw - 32.0f * s), h = std::min(640.0f * s, sh - 32.0f * s);
                const Rect box{(sw - w) * 0.5f, (sh - h) * 0.5f, w, h};
                // Every text inside the window (as far as a scrolled list shows it), none over another.
                CHECK(drawn.size() >= 10);
                std::set<std::string> shown;
                std::vector<Rect> inks;
                int wrong = 0;
                for (const DrawnText& d : drawn) {
                    shown.insert(d.text);
                    Rect b = ink(d.box);
                    if (!d.clip.empty()) {
                        const float x0 = std::max(b.x, d.clip.x), y0 = std::max(b.y, d.clip.y);
                        const float x1 = std::min(b.right(), d.clip.right()), y1 = std::min(b.bottom(), d.clip.bottom());
                        if (x1 <= x0 || y1 <= y0) continue;  // scrolled out of the list
                        b = {x0, y0, x1 - x0, y1 - y0};
                    }
                    if (!(b.x >= box.x - 0.5f && b.right() <= box.right() + 0.5f && b.y >= box.y - 0.5f && b.bottom() <= box.bottom() + 0.5f)) {
                        if (++wrong <= 6) std::fprintf(stderr, "  invitations %dx%d %s: [%s] out of the window\n", W, H, i18n::code(lang), d.text.c_str());
                    }
                    for (const Rect& o : inks)
                        if (o.intersects({b.x + 0.5f, b.y + 0.5f, b.w - 1.0f, b.h - 1.0f})) {
                            if (++wrong <= 6) std::fprintf(stderr, "  invitations %dx%d %s: [%s] over another text\n", W, H, i18n::code(lang), d.text.c_str());
                        }
                    inks.push_back(b);
                }
                CHECK(wrong == 0);
                // Both cards' buttons, each inside the window, side by side.
                Rect a, b, c, d, back;
                CHECK(ui.navigableRect("raidtestinvite/" + kTest + "/first", a) && ui.navigableRect("raidtestinvite/" + kTest + "/second", b));
                CHECK(ui.navigableRect("raidtestinvite/" + kRoom + "/first", c) && ui.navigableRect("raidtestinvite/" + kRoom + "/second", d));
                CHECK(ui.navigableRect("raidtestinvite/back", back));
                CHECK(!a.intersects(b) && !c.intersects(d) && a.bottom() <= c.y && !back.intersects(c) && !back.intersects(d));
                // The keyboard: the first card's answer focused at once; « Plus tard » forgets the room (the pause's row too);
                // « Quitter la partie et rejoindre » leaves the run for the room.
                CHECK(ui.focused("raidtestinvite/" + kTest + "/first"));
                ui.setFocus("raidtestinvite/" + kRoom + "/first");
                key(SDL_SCANCODE_RETURN, SDLK_RETURN);
                app.runFrames(3);
                CHECK(left != nullptr);
                ui.setFocus("raidtestinvite/" + kRoom + "/second");
                key(SDL_SCANCODE_RETURN, SDLK_RETURN);
                app.runFrames(3);
                CHECK(g.online.pendingInvitations().size() == 1);
                if (lang == Language::English) {
                    int french = 0;
                    for (const i18n::AuditFinding& f : i18n::auditFindings())
                        if (shown.count(f.shown) && f.text != "Lyra" && f.text != "Kael") {
                            if (++french <= 8) std::fprintf(stderr, "  invitations: [%s] %s -> %s\n", f.reason.c_str(), f.text.c_str(), f.shown.c_str());
                        }
                    CHECK(french == 0);
                    i18n::stopAudit();
                }
                t.setListener(nullptr);
                // Escape closes the window (the run under it goes on).
                key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
                app.runFrames(3);
                CHECK(app.topScene() && dynamic_cast<Blank*>(app.topScene()) != nullptr);
                g.online.shutdown();
                std::error_code ec;
                fs::remove_all(dir, ec);
            }
            app.shutdown();
            i18n::setLanguage(Language::French);
        }
}
