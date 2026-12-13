// ADMINISTRATION's navigation (ui/screens/AdminNav.h, AdminScene.cpp, AdminDashboard.cpp): the catalogue of the
// sections (groups in order, an icon each, their novelties), every open string of before still opening its section,
// « Aller à… » (accents and capitals ignored, in French and in English, « Rechercher le joueur » for a pseudonym), the
// state kept on this computer (round trip, never trusted), every layout of the frame — the breadcrumb, the panel docked
// and reduced, the body as wide as each section needs, the dashboard's cards, the search window — measured at
// 1280 x 720 and 1920 x 1080 in French and in English, nothing over anything; then the screen itself against a fake
// server: the dashboard's real figures, the panel (↑ ↓, Entrée, LB / RB), « Aller à… » (Ctrl+K), a player's sheet and
// its gift, every text inside its place and none over another.

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "engine/core/Scene.h"
#include "game/GameServices.h"
#include "game/online/HttpTransport.h"
#include "game/online/OnlineService.h"
#include "tests/TestFramework.h"
#include "ui/screens/AdminDashboard.h"
#include "ui/screens/AdminNav.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/LineIcons.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

bool within(const Rect& r, const Rect& box, float tol = 0.5f) {
    return r.x >= box.x - tol && r.y >= box.y - tol && r.right() <= box.right() + tol && r.bottom() <= box.bottom() + tol;
}
bool overlap(const Rect& a, const Rect& b) { return a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f; }
/// What a text's letters cover: its box without the font's line spacing above and below.
Rect ink(const Rect& r) { return {r.x + 0.5f, r.y + r.h * 0.12f, std::max(0.0f, r.w - 1.0f), r.h * 0.76f}; }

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

std::vector<std::string> ids(const std::vector<adminnav::GotoResult>& r) {
    std::vector<std::string> out;
    for (const adminnav::GotoResult& g : r) out.push_back(g.section >= 0 ? adminnav::catalog()[static_cast<size_t>(g.section)].id : "player:" + g.player);
    return out;
}

const std::string kNova = "00000000-0000-4000-8000-000000000001", kVega = "00000000-0000-4000-8000-000000000002",
                  kOrion = "00000000-0000-4000-8000-000000000003";

Json playerJson(const std::string& id, const std::string& name, const std::string& role, const std::string& presence, const std::string& version) {
    return {{"id", id},
            {"username", name},
            {"avatar", "avatar_01"},
            {"avatar_url", nullptr},
            {"country_code", "FR"},
            {"role", role},
            {"account_status", "active"},
            {"closed_at", nullptr},
            {"created_at", "2026-01-02T10:00:00.000Z"},
            {"last_seen_at", "2026-12-01T10:00:00.000Z"},
            {"presence", presence},
            {"presence_hidden", false},
            {"profile_hidden", false},
            {"creations", 3},
            {"client_version", version},
            {"client_version_at", "2026-12-01T10:00:00.000Z"}};
}

/// A server that knows one administrator (Nova) and two players, answers ADMINISTRATION's lists, and refuses the rest.
class AdminServer final : public IHttpTransport {
public:
    HttpResponse perform(const HttpRequest& rq) override {
        const size_t api = rq.url.find("/api/");
        const std::string path = api == std::string::npos ? rq.url : rq.url.substr(api);
        auto starts = [&](const char* p) { return path.rfind(p, 0) == 0; };
        if (path == "/api/v1/auth/login")
            return ok({{"player", {{"id", kNova}, {"username", "Nova"}, {"country_code", "FR"}, {"role", "admin"}}},
                       {"session", {{"access_token", "access-token-000000000000000000"}, {"access_expires_at", "2099-01-01T00:00:00.000Z"},
                                    {"refresh_token", "refresh-token-00000000000000000"}, {"refresh_expires_at", "2099-02-01T00:00:00.000Z"}}}});
        if (starts("/api/v1/admin/players?")) {
            Json list = Json::array();
            const bool admins = path.find("filter=admins") != std::string::npos, online = path.find("filter=online") != std::string::npos;
            const bool vega = path.find("q=Vega") != std::string::npos;
            for (const Json& p : {playerJson(kNova, "Nova", "admin", "online", "2.146.2"), playerJson(kVega, "Vega", "player", "online", "2.140.0"),
                                  playerJson(kOrion, "Orion", "player", "offline", "")}) {
                if (admins && jstr(p, "role") != "admin") continue;
                if (online && jstr(p, "presence") != "online") continue;
                if (vega && jstr(p, "username") != "Vega") continue;
                list.push_back(p);
            }
            const int total = static_cast<int>(list.size());
            const bool one = path.find("limit=1&") != std::string::npos;
            if (one && list.size() > 1) list.erase(list.begin() + 1, list.end());
            return ok({{"players", list}, {"total", total}, {"players_total", 42}, {"admins_total", 1}, {"has_more", false}, {"offset", 0},
                       {"latest_client_version", "2.146.2"}});
        }
        if (starts("/api/v1/admin/log"))
            return ok({{"entries",
                        {{{"id", 1},
                          {"at", "2026-12-01T10:00:00.000Z"},
                          {"action", "admin_role_granted"},
                          {"actor", {{"id", kNova}, {"username", "Nova"}, {"avatar", "avatar_01"}}},
                          {"target", {{"id", kVega}, {"username", "Vega"}}}}}},
                       {"has_more", false}});
        if (starts("/api/v1/admin/challenges")) return ok({{"periods", Json::array()}});
        if (starts("/api/v1/admin/raids")) return ok({{"events", Json::array()}});
        if (starts("/api/v1/admin/backups"))
            return ok({{"backups", {{{"id", "b1"}, {"created_at", "2026-12-10T02:00:00.000Z"}, {"status", "ready"}, {"kind", "auto"}, {"bytes", 1234}}}},
                       {"imports", Json::array()}});
        if (starts("/api/v1/admin/")) return ok(Json::object());  // the other sections: nothing to list
        return reply(404, {{"ok", false}, {"error", {{"code", "NOT_FOUND"}, {"message", "NOT_FOUND"}}}, {"request_id", "t"}});
    }
    const char* name() const override { return "fake"; }

private:
    static HttpResponse ok(const Json& data) { return reply(200, {{"ok", true}, {"data", data}, {"request_id", "t"}}); }
    static HttpResponse reply(int status, const Json& body) {
        HttpResponse r;
        r.status = status;
        r.body = body.dump();
        r.headers["content-type"] = "application/json";
        return r;
    }
};

/// A headless game, the texts drawn recorded (their box and clip).
/// A scene that draws nothing: the main loop runs (a new frame, the window's new scale) without one of the game's.
struct Blank : Scene {
    void render(float) override {}
};

struct Rig {
    struct Drawn {
        std::string text;
        Rect box, clip;
    };
    Application app;
    std::unique_ptr<GameServices> g;
    std::vector<Drawn> drawn;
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
        app.text().setListener([this](std::string_view s, const Rect& box, const Rect& clip) {
            if (drawn.size() > 20000) drawn.erase(drawn.begin(), drawn.begin() + 10000);
            drawn.push_back({std::string(s), box, clip});
        });
    }
    ~Rig() {
        app.text().setListener(nullptr);
        g->online.shutdown();
        app.shutdown();
        app.onSceneRender = nullptr;
        i18n::setLanguage(Language::French);
    }
    void resize(int w, int h) {
        app.setWindowSize(w, h);
        app.renderer().refreshOutputSize();
        app.runFrames(1);
        app.renderer().refreshOutputSize();
    }
    /// Frames, the online answers delivered between them.
    void frames(int n) {
        for (int i = 0; i < n; ++i) {
            g->online.update(0.02f);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            app.runFrames(1);
        }
    }
    /// The texts of one frame.
    std::vector<Drawn> frame() {
        drawn.clear();
        frames(1);
        return drawn;
    }
    bool admin() {
        g->online.shutdown();
        const fs::path dir = fs::temp_directory_path() / ("cosmic_admin_nav_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        g->online.init(OnlineSettings{}, "http://127.0.0.1:9", std::make_unique<AdminServer>(), dir);
        bool done = false;
        g->online.login("Nova", "good password", true, [&](const ApiResult&) { done = true; });
        for (int i = 0; i < 300 && !(done && g->online.isAdmin()); ++i) {
            g->online.update(0.02f);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return g->online.isAdmin();
    }
    /// Frames until `text` is drawn (the server's answers come from another thread; a busy machine may be slow).
    std::vector<Drawn> frameShowing(const std::string& text, int tries = 400) {
        std::vector<Drawn> t = frame();
        for (int i = 0; i < tries && !shows(text); ++i) t = frame();
        return t;
    }
    bool shows(const std::string& text) const {
        for (const Drawn& d : drawn)
            if (d.text == text) return true;
        return false;
    }
};

/// The texts drawn in `area` (the header, the panel, a section's body): inside it and the window, none over another.
int checkTexts(const std::vector<Rig::Drawn>& texts, const Rect& area, const UIContext& ui, const std::string& what) {
    int problems = 0;
    auto fail = [&](const std::string& why) {
        if (++problems <= 8) std::fprintf(stderr, "  %s at %.0fx%.0f (%s): %s\n", what.c_str(), ui.screenW(), ui.screenH(), i18n::code(i18n::language()), why.c_str());
    };
    std::vector<Rig::Drawn> in;
    for (const Rig::Drawn& d : texts) {
        Rect b = ink(d.box);
        if (!d.clip.empty()) {
            if (!d.clip.intersects(b)) continue;
            b = d.clip.intersection(b);
        }
        if (b.w <= 0.5f || !area.contains(b.center())) continue;
        if (!within(b, area)) fail("« " + d.text + " » out of its place");
        if (!within(b, {0, 0, ui.screenW(), ui.screenH()})) fail("« " + d.text + " » out of the window");
        in.push_back({d.text, b, d.box});  // `clip` keeps the whole box here
    }
    for (size_t i = 0; i < in.size(); ++i)
        for (size_t k = i + 1; k < in.size(); ++k) {
            // A text drawn several times at its place (an outline, a glow, a title's bands each in its clip) is one text.
            const Rect& a = in[i].clip;
            const Rect& b = in[k].clip;
            const bool same = in[i].text == in[k].text && std::abs(a.x - b.x) < 4.0f && std::abs(a.y - b.y) < 4.0f;
            if (!same && overlap(in[i].box, in[k].box)) fail("« " + in[i].text + " » over « " + in[k].text + " »");
        }
    CHECK(problems == 0);
    return problems;
}

}  // namespace

TEST_CASE("admin navigation: the catalogue — groups in order, an icon, a description and words each, one id each") {
    const std::vector<adminnav::Section>& c = adminnav::catalog();
    CHECK(c.size() >= 15);
    CHECK(c.front().id == "dashboard");
    std::set<std::string> seen;
    std::set<int> groups;
    int last = 0;
    for (const adminnav::Section& s : c) {
        CHECK(seen.insert(s.id).second);
        CHECK(!s.label.empty() && !s.description.empty() && !s.keywords.empty());
        CHECK(lineicon::known(s.glyph));
        CHECK(static_cast<int>(s.group) >= last);  // the groups together, in their order
        last = static_cast<int>(s.group);
        groups.insert(last);
        CHECK(s.id.find(':') == std::string::npos);
        CHECK(std::string(adminnav::groupLabel(s.group)).size() > 0);
    }
    CHECK(static_cast<int>(groups.size()) == adminnav::kGroupCount);
    for (const char* id : {"dashboard", "players", "clans", "gifts", "campaign", "enemies", "creations", "assets", "films", "calendar", "raids", "log",
                           "backups", "reports", "tas"})
        CHECK(adminnav::indexOf(c, id) >= 0);
    CHECK(adminnav::indexOf(c, "nothing") == -1);
    // The novelties of the old tabs kept on their entries.
    CHECK(c[static_cast<size_t>(adminnav::indexOf(c, "calendar"))].feature == "admin.tab.calendar");
    CHECK(c[static_cast<size_t>(adminnav::indexOf(c, "films"))].feature == "admin.tab.films");
    // The icons: every one known draws, an unknown one is said so.
    CHECK(!lineicon::known("nothing"));
    for (const std::string& id : lineicon::ids()) CHECK(lineicon::known(id));
}

TEST_CASE("admin navigation: every open string of before opens its section, with what it asks for") {
    const std::vector<adminnav::Section>& c = adminnav::catalog();
    struct Case {
        const char* open;
        const char* section;
        const char* arg;
    };
    const Case cases[] = {
        {"tas", "tas", ""},
        {"reports", "reports", ""},
        {"reports:perf_20261201_101010.json", "reports", "perf_20261201_101010.json"},
        {"reports:live", "reports", "live"},
        {"gifts", "gifts", ""},
        {"raids", "raids", ""},
        {"films", "films", ""},
        {"clans", "clans", ""},
        {"backups", "backups", ""},
        {"creations", "creations", ""},
        {"creations:new", "creations", "new"},
        {"creations:trail:new", "creations", "trail:new"},
        {"enemies", "enemies", ""},
        {"assets", "assets", ""},
        {"assets:textures/enemies/drone.png", "assets", "textures/enemies/drone.png"},
        {"campaign", "campaign", ""},
        {"campaign:w1_l1", "campaign", "w1_l1"},
        {"log", "log", ""},
        {"calendar", "calendar", ""},
        {"calendar:2026-11:abc:objectif", "calendar", "2026-11:abc:objectif"},
        {"players:Nova", "players", "Nova"},
        {"players:Nova:confirm", "players", "Nova:confirm"},
        {"dashboard", "dashboard", ""},
    };
    for (const Case& k : cases) {
        const adminnav::OpenString o = adminnav::parseOpen(k.open, c);
        if (o.section != k.section || o.arg != k.arg) std::fprintf(stderr, "  « %s » → %s / %s\n", k.open, o.section.c_str(), o.arg.c_str());
        CHECK(o.section == k.section);
        CHECK(o.arg == k.arg);
    }
    // Nothing, or a word that names no section: no section (the one opened last, or the dashboard).
    for (const char* open : {"", "nothing", "tasks", "player:Nova", ":tas"}) CHECK(adminnav::parseOpen(open, c).section.empty());
}

TEST_CASE("admin navigation: « Aller à… » finds a section by its words, accents and capitals ignored, then a player") {
    const std::vector<adminnav::Section>& c = adminnav::catalog();
    CHECK(adminnav::gotoSearch(c, "").size() == c.size());  // nothing typed: every section, no player
    CHECK(adminnav::gotoSearch(c, "   ").size() == c.size());
    CHECK(ids(adminnav::gotoSearch(c, "joueurs")).front() == "players");
    CHECK(ids(adminnav::gotoSearch(c, "JOUEURS")).front() == "players");
    CHECK(ids(adminnav::gotoSearch(c, "jou")).front() == "players");
    // « defis », « DÉFIS », « calendrier », « cal »: the challenges' calendar.
    for (const char* q : {"defis", "DÉFIS", "calendrier", "cal", "paliers"}) CHECK(ids(adminnav::gotoSearch(c, q)).front() == "calendar");
    // A group finds its sections: « événements » (without its accents too) the challenges and the raids.
    for (const char* q : {"événements", "evenements"}) {
        const std::vector<std::string> r = ids(adminnav::gotoSearch(c, q));
        CHECK(std::find(r.begin(), r.end(), "calendar") != r.end());
        CHECK(std::find(r.begin(), r.end(), "raids") != r.end());
        CHECK(std::find(r.begin(), r.end(), "players") == r.end());
    }
    // Every word must be found: « sauvegarde import » the backups only (then the player item: not a pseudonym).
    CHECK(ids(adminnav::gotoSearch(c, "sauvegarde import")) == std::vector<std::string>{"backups"});
    // A label beginning with the query first: « ra » the raids before the reports' words.
    CHECK(ids(adminnav::gotoSearch(c, "ra")).front() == "raids");
    // A pseudonym: « Rechercher le joueur » last, as typed (spaces around it trimmed).
    {
        const std::vector<adminnav::GotoResult> r = adminnav::gotoSearch(c, " Vega ");
        CHECK(!r.empty() && r.back().section == -1 && r.back().player == "Vega");
    }
    CHECK(ids(adminnav::gotoSearch(c, "zz_9")) == std::vector<std::string>{"player:zz_9"});
    CHECK(adminnav::gotoSearch(c, "x").empty());               // one letter: not a pseudonym the server searches
    CHECK(ids(adminnav::gotoSearch(c, "été 2")).empty());      // accents, a space: neither
    CHECK(adminnav::searchablePseudo("Nova_2.0-b"));
    CHECK(!adminnav::searchablePseudo("a"));
    CHECK(!adminnav::searchablePseudo("abcdefghijklmnopqrstu"));
    CHECK(!adminnav::searchablePseudo("Éva"));
    CHECK(!adminnav::searchablePseudo("a b"));
}

TEST_CASE("admin navigation: the state kept on this computer — round trip, never trusted") {
    const std::vector<adminnav::Section>& c = adminnav::catalog();
    adminnav::NavState s;
    s.section = "raids";
    s.collapsed = true;
    CHECK(adminnav::NavState::fromJson(s.toJson(), c) == s);
    // A section that is not one, a value of the wrong kind, not an object: ignored.
    CHECK(adminnav::NavState::fromJson(Json{{"section", "../../etc"}, {"collapsed", true}}, c).section.empty());
    CHECK(adminnav::NavState::fromJson(Json{{"section", "../../etc"}, {"collapsed", true}}, c).collapsed);
    CHECK(adminnav::NavState::fromJson(Json{{"section", 5}, {"collapsed", "yes"}}, c) == adminnav::NavState{});
    CHECK(adminnav::NavState::fromJson(Json{{"section", std::string(300, 'a')}}, c).section.empty());
    CHECK(adminnav::NavState::fromJson(Json::array(), c) == adminnav::NavState{});
    CHECK(adminnav::NavState::fromJson(Json("tas"), c) == adminnav::NavState{});
    // In its file: written by a writing thread, read back; absent or broken: the defaults.
    const fs::path dir = fs::temp_directory_path() / ("cosmic_admin_nav_state_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const fs::path file = dir / "admin" / "navigation.json";
    CHECK(adminnav::NavState::load(file, c) == adminnav::NavState{});
    CHECK(s.save(file));
    FileUtil::flushWrites();
    CHECK(adminnav::NavState::load(file, c) == s);
    CHECK(FileUtil::writeTextAtomic(file, "{ not json"));
    CHECK(adminnav::NavState::load(file, c) == adminnav::NavState{});
    std::error_code ec;
    fs::remove_all(dir, ec);
    CHECK(adminnav::stateFile().filename() == "navigation.json");
}

TEST_CASE("admin navigation: the frame, the breadcrumb, the panel, the cards and « Aller à… » fit at 1280 x 720 and 1920 x 1080, in French and in English") {
    Rig r(1280, 720, Language::French);
    r.app.pushScene(std::make_unique<Blank>());
    UIContext& ui = r.g->ui;
    const std::vector<adminnav::Section>& c = adminnav::catalog();
    for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}})
        for (Language lang : {Language::French, Language::English}) {
            r.resize(static_cast<int>(size.x), static_cast<int>(size.y));
            i18n::setLanguage(lang);
            ui.begin(r.app, 1.0f / 60.0f);
            const Rect screen{0, 0, ui.screenW(), ui.screenH()};
            const bool narrow = size.x < adminnav::kNarrowWidth;
            for (const bool rail : {false, true}) {
                const adminnav::FrameLayout F = adminnav::frameLayout(ui, rail);
                // One after another, inside the window.
                const Rect parts[] = {F.header, F.back, F.description, F.panel, F.body, F.status};
                for (size_t i = 0; i < std::size(parts); ++i) {
                    CHECK(within(parts[i], screen));
                    CHECK(parts[i].w > 0.0f && parts[i].h > 0.0f);
                    for (size_t k = i + 1; k < std::size(parts); ++k) CHECK(!overlap(parts[i], parts[k]));
                }
                CHECK(F.body.y >= F.description.bottom() && F.panel.y >= F.description.bottom());
                CHECK(F.status.y >= F.body.bottom());
                CHECK(F.body.x >= F.panel.right());
                const Rect inner = adminnav::bodyInner(ui, F.body);
                CHECK(within(inner, F.body));
                // The panel: « Aller à… », the rows, the toggle; with a « NOUVEAU » pill and a count on some entries.
                std::vector<float> badges(c.size(), 0.0f);
                badges[1] = ui.newPillWidth(true);
                badges[2] = ui.s(40);
                badges[9] = ui.newPillWidth(true);
                const adminnav::PanelLayout P = adminnav::panelLayout(ui, F.panel, c, rail, badges);
                CHECK(within(P.search, F.panel) && within(P.list, F.panel) && within(P.toggle, F.panel));
                CHECK(!overlap(P.search, P.list) && !overlap(P.list, P.toggle));
                CHECK(within(P.searchIcon, P.search) && within(P.toggleIcon, P.toggle));
                if (!rail) {
                    CHECK(P.searchShown == "Aller à…");  // whole, never shortened at these sizes
                    CHECK(within(P.searchText, P.search) && !overlap(P.searchText, P.searchIcon));
                    CHECK(ui.text().measure(P.searchShown, FontFace::Bold, ui.s(P.searchSize)).x <= P.searchText.w + 0.5f);
                    if (P.searchHint.w > 0.0f) CHECK(within(P.searchHint, P.search) && !overlap(P.searchHint, P.searchText));
                    CHECK(within(P.toggleText, P.toggle) && !overlap(P.toggleText, P.toggleIcon));
                    CHECK(ui.text().measure(P.toggleShown, FontFace::Body, ui.s(P.toggleSize)).x <= P.toggleText.w + 0.5f);
                }
                int entries = 0;
                for (size_t i = 0; i < P.rows.size(); ++i) {
                    const adminnav::PanelRow& row = P.rows[i];
                    CHECK(row.r.x >= P.list.x - 0.5f && row.r.right() <= P.list.right() + 0.5f);
                    if (P.content <= P.list.h) CHECK(within(row.r, P.list));
                    for (size_t k = i + 1; k < P.rows.size(); ++k) CHECK(!overlap(row.r, P.rows[k].r));
                    if (row.header) {
                        if (!rail) CHECK(within(row.label, row.r) && row.labelShown == adminnav::groupLabel(row.group));
                        continue;
                    }
                    ++entries;
                    CHECK(within(row.icon, row.r));
                    if (row.badge.w > 0.0f) CHECK(within(row.badge, row.r) && !overlap(row.badge, row.icon));
                    if (!rail) {
                        CHECK(within(row.label, row.r) && !overlap(row.label, row.icon));
                        if (row.badge.w > 0.0f) CHECK(!overlap(row.label, row.badge));
                        CHECK(ui.text().measure(row.labelShown, FontFace::Bold, ui.s(row.labelSize)).x <= row.label.w + 0.5f);
                        CHECK(row.labelShown == c[static_cast<size_t>(row.section)].label);  // whole, never shortened
                    }
                }
                CHECK(entries == static_cast<int>(c.size()));
                if (rail) CHECK(P.content <= P.list.h);  // reduced: every entry without scrolling
                // The breadcrumb of each section, measured in its row beside « Retour ».
                for (const adminnav::Section& s : c) {
                    const std::string group = s.group == adminnav::Group::Home ? std::string() : adminnav::groupLabel(s.group);
                    const adminnav::CrumbsLayout C = adminnav::crumbsLayout(ui, F.header, group, s.label);
                    CHECK(within(C.title, F.header) && within(C.section, F.header));
                    CHECK(!overlap(C.title, C.section));
                    for (const Rect& sep : C.seps) CHECK(!overlap(sep, C.title) && !overlap(sep, C.section) && within(sep, F.header));
                    if (C.group.w > 0.0f) CHECK(!overlap(C.group, C.title) && !overlap(C.group, C.section) && C.group.right() <= C.section.x);
                    CHECK(ui.text().measure(C.sectionShown, FontFace::Bold, ui.s(C.crumbSize + 2.0f)).x <= C.section.w + 0.5f);
                    CHECK(C.sectionShown == s.label);                    // whole at these sizes
                    if (!group.empty()) CHECK(C.groupShown == group);    // the group too
                    CHECK(C.titleSize >= 30.0f);
                }
                // The dashboard's cards in the body: side by side, none over another, the room they need.
                for (const std::vector<int>& spans : {std::vector<int>{1, 1, 1, 2, 1, 1}, std::vector<int>{1, 1, 1, 2, 1, 1, 1}, std::vector<int>{2}}) {
                    const Rect area{inner.x, inner.y + ui.s(60), inner.w, inner.bottom() - inner.y - ui.s(60)};
                    const adminnav::CardGrid G = adminnav::cardGrid(ui, area, spans);
                    CHECK(G.cards.size() == spans.size());
                    CHECK(G.columns == 3);
                    for (size_t i = 0; i < G.cards.size(); ++i) {
                        CHECK(G.cards[i].x >= area.x - 0.5f && G.cards[i].right() <= area.right() + 0.5f);
                        CHECK(G.cards[i].h >= ui.s(210) - 0.5f && G.cards[i].w >= ui.s(400));
                        for (size_t k = i + 1; k < G.cards.size(); ++k) CHECK(!overlap(G.cards[i], G.cards[k]));
                    }
                    if (G.content <= area.h) CHECK(within(G.cards.back(), area));
                }
            }
            // The panel reduced where it must: on a narrow window, and for the sections that need the room; the body then
            // as wide as they need (the old tabs' body: 1760).
            for (const adminnav::Section& s : c) {
                const bool need = adminnav::railNeeded(ui, s);
                if (narrow) CHECK(need);
                if (!narrow) CHECK(need == (s.minBodyW > 0.0f));
                CHECK(adminnav::frameLayout(ui, need).body.w + 0.5f >= ui.s(s.minBodyW));
            }
            // « Aller à… »: its window inside the screen, its parts one under the other, its rows the list's.
            for (int n : {0, 1, 5, 16, 40}) {
                const adminnav::GotoLayout L = adminnav::gotoLayout(ui, n);
                CHECK(within(L.box, screen));
                const Rect parts[] = {L.intro, L.field, L.list, L.hint};
                for (size_t i = 0; i < std::size(parts); ++i) {
                    CHECK(within(parts[i], L.box));
                    if (i + 1 < std::size(parts)) CHECK(parts[i].bottom() <= parts[i + 1].y + 0.5f);
                }
                CHECK(L.list.h >= L.rowH - 0.5f);
                CHECK(L.content == static_cast<float>(n) * L.rowH);
            }
            ui.end();
        }
    // In English, « Aller à… » finds the sections by their English names too.
    i18n::setLanguage(Language::English);
    CHECK(ids(adminnav::gotoSearch(c, "players")).front() == "players");
    CHECK(ids(adminnav::gotoSearch(c, "challenges")).front() == "calendar");
    CHECK(ids(adminnav::gotoSearch(c, "backup")).front() == "backups");
    CHECK(ids(adminnav::gotoSearch(c, "dashboard")).front() == "dashboard");
    i18n::setLanguage(Language::French);
}

TEST_CASE("ADMINISTRATION: the dashboard's real figures, the panel, « Aller à… », a player's sheet — at 1920 x 1080 and 1280 x 720, nothing over anything") {
    std::error_code ec;
    for (const Language lang : {Language::French, Language::English}) {
        fs::remove(adminnav::stateFile(), ec);  // nothing kept from before: the dashboard
        Rig r(1920, 1080, lang);
        UIContext& ui = r.g->ui;
        CHECK(r.admin());
        // No open string, nothing kept: the dashboard.
        r.app.pushScene(makeAdmin(*r.g, ""));
        r.frames(40);
        const std::string where = lang == Language::French ? "fr" : "en";
        std::vector<Rig::Drawn> t = r.frameShowing("Nova");
        if (!r.shows("42")) t = r.frameShowing("42");
        CHECK(r.shows(i18n::tr("Tableau de bord")));
        CHECK(r.shows("42"));  // the accounts, as the server counts them
        CHECK(r.shows(i18n::tr("Activité récente")));
        CHECK(r.shows("Nova"));  // the Journal's entry: its administrator
        CHECK(ui.navigable("admin/dash/cardplayers0"));
        const adminnav::FrameLayout F = adminnav::frameLayout(ui, false);
        checkTexts(t, F.panel, ui, "dashboard panel " + where);
        checkTexts(t, F.body, ui, "dashboard body " + where);
        checkTexts(t, F.header, ui, "dashboard header " + where);
        // ↓ in the panel: from the dashboard's entry to « Joueurs », Entrée opens it (the breadcrumb says it).
        CHECK(ui.navigable("admin/nav/dashboard"));
        ui.setFocus("admin/nav/dashboard");
        r.frames(1);
        key(SDL_SCANCODE_DOWN, SDLK_DOWN);
        r.frames(2);
        CHECK(ui.focused("admin/nav/players"));
        key(SDL_SCANCODE_RETURN, SDLK_RETURN);
        r.frames(6);
        t = r.frame();
        CHECK(r.shows(i18n::tr("Communauté")));  // the breadcrumb's group
        CHECK(r.shows(i18n::tr(adminnav::catalog()[1].description)));
        // A row chosen: its sheet beside the list, its actions reachable.
        Rect row;
        for (int i = 0; i < 400 && !ui.navigable("admin/players/rowr" + kVega); ++i) r.frame();
        CHECK(ui.navigableRect("admin/players/rowr" + kVega, row));
        click(row.x + row.w * 0.75f, row.center().y);
        r.frames(4);
        t = r.frame();
        CHECK(ui.navigable("admin/players/sheet/gift"));
        CHECK(ui.navigable("admin/players/sheet/role"));
        CHECK(r.shows(i18n::tr("Actions")));
        checkTexts(t, F.body, ui, "players body " + where);
        checkTexts(t, F.header, ui, "players header " + where);
        // « Envoyer un cadeau… »: Cadeaux, the player among the chosen ones.
        Rect gift;
        CHECK(ui.navigableRect("admin/players/sheet/gift", gift));
        click(gift.center().x, gift.center().y);
        r.frames(6);
        r.frame();
        CHECK(r.shows(i18n::tr(adminnav::catalog()[static_cast<size_t>(adminnav::indexOf(adminnav::catalog(), "gifts"))].description)));
        // LB: back to the section before it (« Clans »), RB: to « Cadeaux » again.
        pad(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
        r.frames(4);
        r.frame();
        const std::string clans = i18n::tr(adminnav::catalog()[static_cast<size_t>(adminnav::indexOf(adminnav::catalog(), "clans"))].description);
        CHECK(r.shows(clans));
        pad(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
        r.frames(4);
        // Ctrl+K: « Aller à… », typing; ↓ ↓ then Entrée opens the third section of the list (« Clans »).
        SDL_SetModState(SDL_KMOD_LCTRL);
        key(SDL_SCANCODE_K, SDLK_K);
        r.frames(2);
        SDL_SetModState(SDL_KMOD_NONE);
        t = r.frame();
        CHECK(ui.editingText());
        const std::string intro = i18n::tr("Aller à une section, ou rechercher un joueur par son pseudo.");
        CHECK(r.shows(intro));
        {
            // Its window only: what it covers (the section under its veil) was drawn before its first text.
            auto from = std::find_if(t.begin(), t.end(), [&](const Rig::Drawn& d) { return d.text == intro; });
            checkTexts(std::vector<Rig::Drawn>(from, t.end()), adminnav::gotoLayout(ui, static_cast<int>(adminnav::catalog().size())).box, ui,
                       "goto " + where);
        }
        key(SDL_SCANCODE_DOWN, SDLK_DOWN);
        r.frames(1);
        key(SDL_SCANCODE_DOWN, SDLK_DOWN);
        r.frames(1);
        key(SDL_SCANCODE_RETURN, SDLK_RETURN);
        r.frames(4);
        CHECK(!ui.editingText());
        r.frame();
        CHECK(r.shows(clans));
        // The section opened last, kept (display only) for the next time.
        FileUtil::flushWrites();
        CHECK(adminnav::NavState::load(adminnav::stateFile(), adminnav::catalog()).section == "clans");
        // Échap: the main menu.
        r.app.popScene();
        r.frames(2);
    }
    // 1280 x 720: the panel reduced to its icons; the sheet of the player searched (the only one found) shown at once;
    // every text in its place.
    {
        Rig r(1280, 720, Language::French);
        UIContext& ui = r.g->ui;
        CHECK(r.admin());
        r.app.pushScene(makeAdmin(*r.g, "players:Vega"));
        r.frames(40);
        std::vector<Rig::Drawn> t = r.frame();
        for (int i = 0; i < 400 && !ui.navigable("admin/players/sheet/gift"); ++i) t = r.frame();
        const adminnav::FrameLayout F = adminnav::frameLayout(ui, true);
        Rect entry;
        CHECK(ui.navigableRect("admin/nav/players", entry));
        CHECK(entry.w <= ui.s(80));
        CHECK(ui.navigable("admin/players/sheet/gift"));
        CHECK(r.shows("Vega"));
        checkTexts(t, F.body, ui, "players 720p");
        checkTexts(t, F.header, ui, "header 720p");
        checkTexts(t, F.panel, ui, "panel 720p");
        // The toggle of a panel reduced by the window: the panel unfolded over the body, its names shown; Échap folds it.
        Rect toggle;
        CHECK(ui.navigableRect("admin/nav/toggle", toggle));
        click(toggle.center().x, toggle.center().y);
        r.frames(2);
        t = r.frame();
        CHECK(ui.navigable("drawer/players"));
        CHECK(r.shows(i18n::tr("Communauté")));
        key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
        r.frames(2);
        CHECK(!ui.navigable("drawer/players"));
        CHECK(ui.navigable("admin/nav/toggle"));  // still in ADMINISTRATION
    }
    fs::remove(adminnav::stateFile(), ec);
}

TEST_CASE("ADMINISTRATION: the dashboard's cards with nothing read — honest « Chargement… », every text inside its card") {
    Rig r(1920, 1080, Language::French);
    r.app.pushScene(std::make_unique<Blank>());
    UIContext& ui = r.g->ui;
    AdminDashboard dash(*r.g, [](const ApiResult&) { return false; }, [](const Json&) { return adminnav::LogLine{"Rôle", Color{255, 255, 255, 255}, "x"}; });
    int extra = 0;
    dash.addCards = [&](std::vector<AdminCard>& cards) {
        ++extra;
        cards.insert(cards.begin() + 1, AdminCard{"players", "Une carte de plus au titre bien plus long que les autres", "shield", "Ouvrir la section", 1,
                                                  [](AdminCardText& t) {
                                                      t.figures({{"12", "en attente"}, {"3", "aujourd'hui"}}, Color{255, 120, 120, 255});
                                                      t.line("Une ligne très longue qui ne tient pas dans la carte et qui doit être raccourcie proprement", Color{});
                                                      t.pair("Le plus ancien", "il y a 3 jours", Color{});
                                                      for (int i = 0; i < 20; ++i) t.line("Encore une ligne", Color{});
                                                  }});
    };
    for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}}) {
        r.resize(static_cast<int>(size.x), static_cast<int>(size.y));
        for (int f = 0; f < 3; ++f) {
            r.app.runFrames(1);  // a frame of its own each time
            r.drawn.clear();
            ui.begin(r.app, 1.0f / 60.0f);
            const adminnav::FrameLayout F = adminnav::frameLayout(ui, size.x < adminnav::kNarrowWidth);
            const Rect inner = adminnav::bodyInner(ui, F.body);
            dash.draw(inner, [](const std::string&) {});
            ui.end();
            const AdminDashboard::Layout& L = dash.lastLayout();
            CHECK(L.cards.size() == 7);
            CHECK(within(L.refresh, inner) && within(L.top, inner));
            for (size_t i = 0; i < L.cards.size(); ++i) {
                CHECK(L.cards[i].x >= inner.x - 0.5f && L.cards[i].right() <= inner.right() + 0.5f);
                for (size_t k = i + 1; k < L.cards.size(); ++k) CHECK(!overlap(L.cards[i], L.cards[k]));
                for (size_t a = 0; a < L.texts[i].size(); ++a) {
                    CHECK(within(L.texts[i][a], L.cards[i]));
                    for (size_t b = a + 1; b < L.texts[i].size(); ++b) CHECK(!overlap(L.texts[i][a], L.texts[i][b]));
                }
            }
            checkTexts(r.drawn, inner, ui, "dashboard alone");
        }
    }
    CHECK(extra > 0);
    CHECK(r.shows("Chargement…") || r.shows("Serveur injoignable : rien n'a pu être lu.") || r.shows("Refusé par le serveur."));
}
