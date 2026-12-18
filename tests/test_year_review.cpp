// « Ton année » (game/records/YearReview.h): the year told from the player's own dated data, on made-up saves —
// what counts in the year and what does not, never counted twice, nothing invented when a save is silent; then the
// screen (ui/screens/YearReviewScene.cpp): every card drawn in both languages and sizes, its keys, its picture.

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <memory>
#include <thread>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "game/GameServices.h"
#include "game/achievements/Achievements.h"
#include "game/records/Records.h"
#include "game/records/YearReview.h"
#include "tests/TestFramework.h"
#include "ui/screens/Navigation.h"

using namespace cosmic;

namespace {

int day(int y, int m, int d) { return daysFromCivil(y, m, d); }

StatsCounters played(double sec) {
    StatsCounters c;
    c.playSec = sec;
    return c;
}

}  // namespace

TEST_CASE("year review: the year shown, the season of the main menu") {
    CHECK(reviewYear(day(2026, 12, 17)) == 2026);
    CHECK(reviewYear(day(2026, 6, 1)) == 2026);
    CHECK(reviewYear(day(2027, 1, 20)) == 2026);  // January still tells the year just ended
    CHECK(reviewYear(day(2027, 2, 1)) == 2027);
    CHECK(reviewSeason(day(2026, 12, 1)));
    CHECK(reviewSeason(day(2027, 1, 31)));
    CHECK(!reviewSeason(day(2026, 11, 30)));
    CHECK(!reviewSeason(day(2027, 2, 1)));
}

TEST_CASE("year review: time, days, streak and best day of the year only") {
    PlayStatsData s;
    s.days.push_back({day(2025, 12, 31), played(5000.0)});  // the year before: not counted
    s.days.push_back({day(2026, 3, 1), played(600.0)});
    s.days.push_back({day(2026, 3, 2), played(1200.0)});
    s.days.push_back({day(2026, 3, 3), played(300.0)});
    s.days.push_back({day(2026, 3, 4), played(0.5)});  // opened, not played: breaks the streak
    s.days.push_back({day(2026, 3, 5), played(900.0)});
    s.days.push_back({day(2026, 7, 14), played(3600.0)});
    s.days.back().c.trainSec = 120.0;
    s.days.back().c.hurt[static_cast<size_t>(HurtOrigin::Fall)] = 3;
    s.days.back().c.dodged = 7;
    s.days.push_back({day(2026, 12, 20), played(800.0)});  // after « today »: not yet
    YearReviewInputs in;
    in.year = 2026;
    in.today = day(2026, 12, 17);
    in.stats = &s;
    const YearReview r = computeYearReview(in);
    CHECK(r.year == 2026);
    CHECK_NEAR(r.total.playSec, 600.0 + 1200.0 + 300.0 + 0.5 + 900.0 + 3600.0, 1e-6);
    CHECK_NEAR(r.total.trainSec, 120.0, 1e-6);
    CHECK(r.total.hurt[static_cast<size_t>(HurtOrigin::Fall)] == 3);
    CHECK(r.total.dodged == 7);
    CHECK(r.daysPlayed == 5);
    CHECK(r.streak == 3);
    CHECK(r.bestDay == day(2026, 7, 14));
    CHECK_NEAR(r.bestDaySec, 3600.0, 1e-6);
    CHECK(!r.byMonth);
    // Nothing recorded: nothing told.
    PlayStatsData none;
    in.stats = &none;
    const YearReview e = computeYearReview(in);
    CHECK(e.total.playSec == 0.0 && e.daysPlayed == 0 && e.streak == 0 && e.bestDay == 0 && e.levelsFinished == 0);
    in.stats = nullptr;
    CHECK(computeYearReview(in).daysPlayed == 0);
}

TEST_CASE("year review: months kept apart count in the time, not in the days") {
    PlayStatsData s;
    s.months.push_back({2026 * 12 + 0, played(4000.0)});  // January 2026
    s.months.push_back({2025 * 12 + 11, played(9000.0)});  // December 2025
    s.days.push_back({day(2026, 9, 1), played(100.0)});
    YearReviewInputs in;
    in.year = 2026;
    in.today = day(2026, 12, 17);
    in.stats = &s;
    const YearReview r = computeYearReview(in);
    CHECK_NEAR(r.total.playSec, 4100.0, 1e-6);
    CHECK(r.daysPlayed == 1);
    CHECK(r.byMonth);
}

TEST_CASE("month recap (2.169): the month just ended, due once, and the past months and years listed newest first") {
    CHECK(previousMonth(day(2026, 12, 17)) == monthKey(2026, 11));
    CHECK(previousMonth(day(2027, 1, 3)) == monthKey(2026, 12));  // January tells December of the year before
    PlayStatsData s;
    s.months.push_back({monthKey(2025, 3), played(700.0)});  // merged: its year listed, not the month
    s.days.push_back({day(2026, 10, 2), played(600.0)});
    s.days.push_back({day(2026, 11, 5), played(0.5)});  // opened, not played
    s.days.push_back({day(2026, 11, 30), played(1200.0)});
    s.days.push_back({day(2026, 12, 1), played(300.0)});  // the month in progress: not yet told
    CHECK(periodPlayed(s, 2026, 11));
    CHECK(!periodPlayed(s, 2026, 9));
    CHECK(periodPlayed(s, 2025));
    CHECK(dueMonth(s, day(2026, 12, 17), 0) == monthKey(2026, 11));
    CHECK(dueMonth(s, day(2026, 12, 17), monthKey(2026, 11)) == -1);  // already opened
    CHECK(dueMonth(s, day(2026, 10, 17), 0) == -1);                   // September not played
    const auto p = recapPeriods(s, day(2026, 12, 17));
    CHECK(p.size() == 4);
    if (p.size() != 4) return;
    CHECK((p[0].year == 2026 && p[0].month == 11));
    CHECK((p[1].year == 2026 && p[1].month == 10));
    CHECK((p[2].year == 2026 && p[2].month == 0));
    CHECK((p[3].year == 2025 && p[3].month == 0));
    // The month told: its days only, to its last day.
    YearReviewInputs in;
    in.year = 2026;
    in.month = 11;
    in.today = day(2026, 12, 17);
    in.stats = &s;
    const YearReview r = computeYearReview(in);
    CHECK(r.month == 11);
    CHECK(r.from == day(2026, 11, 1));
    CHECK(r.last == day(2026, 11, 30));
    CHECK_NEAR(r.total.playSec, 1200.5, 1e-6);
    CHECK(r.daysPlayed == 1);
}

TEST_CASE("year review: bosses beaten this year and the toughest one") {
    PlayStatsData s;
    BossHistory& a = s.bosses["golem"];
    a.recent = {{day(2025, 12, 30), 0.5f, 0, false}, {day(2026, 1, 2), 0.2f, 0, false}, {day(2026, 1, 3), 0.4f, 1, false},
                {day(2026, 1, 4), 1.0f, 1, true}, {day(2026, 2, 1), 1.0f, 1, true}};
    BossHistory& b = s.bosses["kraken"];
    b.recent = {{day(2026, 5, 1), 1.0f, 2, true}};
    BossHistory& c = s.bosses["liche"];  // tried, never beaten
    c.recent = {{day(2026, 6, 1), 0.3f, 0, false}, {day(2026, 6, 2), 0.6f, 0, false}};
    BossHistory& d = s.bosses["phenix"];  // beaten the year before only
    d.recent = {{day(2025, 3, 1), 1.0f, 0, true}};
    YearReviewInputs in;
    in.year = 2026;
    in.today = day(2026, 12, 17);
    in.stats = &s;
    const YearReview r = computeYearReview(in);
    CHECK(r.bossesBeaten == 2);
    CHECK(r.bossWins == 3);
    CHECK(r.toughBoss == "golem");
    CHECK(r.toughTries == 3);  // the attempts of the year up to the first win of the year
}

TEST_CASE("year review: levels finished, favourite level and planet, never counted twice") {
    PlayStatsData s;
    LevelRuns& a = s.runs["sylvanox_1"];
    a.finishes = {{day(2025, 11, 2), 80.0f}, {day(2026, 2, 3), 70.0f}, {day(2026, 2, 4), 65.0f}, {day(2026, 4, 4), 64.0f}, {day(2026, 6, 6), 63.0f}};
    LevelRuns& b = s.runs["glacior_2"];
    b.finishes = {{day(2026, 8, 8), 90.0f}};
    RecordsManager rec;
    // The same runs in the local ranking: the larger count, not the sum.
    LevelRecord& ra = rec.getOrCreate("sylvanox_1");
    for (const char* date : {"2026-02-03 10:00", "2026-02-04 11:00", "2025-11-02 09:00"}) {
        RunResult run;
        run.levelId = "sylvanox_1";
        run.completed = true;
        run.date = date;
        run.medal = Medal::Silver;
        ra.leaderboard.push_back(run);
    }
    // A level the stats never saw (statistics turned off then): its ranking still tells it.
    LevelRecord& rc = rec.getOrCreate("glacior_3");
    RunResult gold;
    gold.levelId = "glacior_3";
    gold.completed = true;
    gold.date = "2026-10-10 20:00";
    gold.medal = Medal::Gold;
    rc.leaderboard.push_back(gold);
    gold.date = "2026-10-11 20:00";
    gold.medal = Medal::Bronze;
    rc.leaderboard.push_back(gold);
    YearReviewInputs in;
    in.year = 2026;
    in.today = day(2026, 12, 17);
    in.stats = &s;
    in.records = &rec;
    in.levels = {{"sylvanox_1", "sylvanox"}, {"glacior_2", "glacior"}, {"glacior_3", "glacior"}, {"custom", ""}};
    const YearReview r = computeYearReview(in);
    CHECK(r.levelsFinished == 3);
    CHECK(r.topLevel == "sylvanox_1");
    CHECK(r.topLevelRuns == 4);
    CHECK(r.topPlanet == "sylvanox");  // 4 runs against 1 + 2
    CHECK(r.topPlanetRuns == 4);
    CHECK(r.medals[static_cast<size_t>(Medal::Silver)] == 1);
    CHECK(r.medals[static_cast<size_t>(Medal::Gold)] == 1);  // a level's best medal of the year, once
    CHECK(r.medals[static_cast<size_t>(Medal::Bronze)] == 0);
}

TEST_CASE("year review: personal bests beaten this year and the biggest gain") {
    PlayStatsData s;
    LevelRuns& a = s.runs["a"];
    a.history = {{day(2025, 6, 1), 90.0f, -1.0f}, {day(2026, 1, 10), 80.0f, -1.0f}, {day(2026, 3, 1), 80.0f, -1.0f}, {day(2026, 5, 5), 71.5f, -1.0f}};
    LevelRuns& b = s.runs["b"];
    b.history = {{day(2026, 2, 1), 50.0f, -1.0f}, {day(2026, 2, 9), 49.0f, -1.0f}};  // a first PB is not « beaten »
    LevelRuns& c = s.runs["c"];
    c.history = {{day(2024, 1, 1), 40.0f, -1.0f}, {day(2025, 1, 1), 30.0f, -1.0f}};  // the years before
    RecordsManager rec;
    LevelRecord& d = rec.getOrCreate("d");  // no history: its best time of the year beat its first completion
    d.firstCompletionTime = 120.0f;
    d.bestTime = 100.0f;
    d.bestTimeDate = "2026-09-09 18:30";
    LevelRecord& e = rec.getOrCreate("e");  // its best is its first completion: nothing beaten
    e.firstCompletionTime = 60.0f;
    e.bestTime = 60.0f;
    e.bestTimeDate = "2026-09-10 18:30";
    YearReviewInputs in;
    in.year = 2026;
    in.today = day(2026, 12, 17);
    in.stats = &s;
    in.records = &rec;
    in.levels = {{"a", ""}, {"d", ""}, {"e", ""}};
    const YearReview r = computeYearReview(in);
    CHECK(r.pbBeaten == 4);  // a: 2, b: 1, d: 1
    CHECK(r.pbLevels == 3);
    CHECK(r.gainLevel == "a");
    CHECK_NEAR(r.gain, 18.5f, 1e-4f);
}

TEST_CASE("year review: achievements unlocked this year, their stars, the first and the hardest") {
    const fs::path dir = fs::temp_directory_path() / "cosmic_year_review";
    fs::create_directories(dir);
    const fs::path file = dir / "achievements.json";
    {
        std::ofstream out(file);
        out << R"({"format": "cosmic.achievements", "categories": [{"id": "voyage", "name": "Voyage"}], "achievements": [
            {"id": "a", "name": "A", "category": "voyage", "stars": 1},
            {"id": "b", "name": "B", "category": "voyage", "stars": 3},
            {"id": "c", "name": "C", "category": "voyage", "stars": 5},
            {"id": "d", "name": "D", "category": "voyage", "stars": 2},
            {"id": "e", "name": "E", "category": "voyage", "stars": 2}]})";
    }
    AchievementCatalog cat;
    CHECK(cat.load(file));
    AchievementBook book;
    book.fromJson(Json{{"unlocked", {{"a", "2026-04-02 10:00"}, {"b", "2026-02-11 09:30"}, {"c", "2025-12-31 23:59"}, {"d", "2026-11-30 21:00"}, {"e", "bad"}}}});
    YearReviewInputs in;
    in.year = 2026;
    in.today = day(2026, 12, 17);
    in.catalog = &cat;
    in.book = &book;
    const YearReview r = computeYearReview(in);
    CHECK(r.achievements == 3);
    CHECK(r.stars == 1 + 3 + 2);
    CHECK(r.firstAchievement == "b");
    CHECK(r.firstAchievementDay == day(2026, 2, 11));
    CHECK(r.hardestAchievement == "b");  // « c » was the year before
    std::error_code ec;
    fs::remove_all(dir, ec);
}

// ------------------------------------------------------------------ the screen

namespace {

struct ReviewRig {
    Application app;
    std::unique_ptr<GameServices> g;
    ReviewRig(int w, int h, Language l) {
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
        g->settings.language = i18n::code(l);
        g->applySettings();
        played(*g);
    }
    ~ReviewRig() {
        // What was made up here is not left in the saves of the tests that follow.
        g->achievements.fromJson(Json::object());
        g->companion.hatched = false;
        g->companion.xp = 0;
        g->companion.bestStreak = 0;
        g->progression.recapMonth = 0;
        g->playStats.dayOverride = 0;
        i18n::stopAudit();
        app.shutdown();
        app.onSceneRender = nullptr;
        i18n::setLanguage(Language::French);
    }

    /// A year of play as the saves keep it, so that every card has something to tell.
    static void played(GameServices& g) {
        const int today = day(2026, 12, 17);
        g.playStats.dayOverride = today;
        PlayStatsData d;
        for (int k = 59; k >= 0; --k) {
            if (k % 4 == 3) continue;
            StatsCounters& c = d.at(today - 3 * k);
            c.playSec = 900.0 + 120.0 * (k % 5);
            c.trainSec = k % 6 == 0 ? 300.0 : 0.0;
            c.deaths = 2 + k % 3;
            c.threats = 30 + k;
            c.dodged = 20 + k / 2;
            c.hurt[static_cast<size_t>(HurtOrigin::Fall)] = k % 2;
        }
        BossHistory& b = d.bosses["mycelia"];
        b.name = "Mycélia";
        for (int a = 0; a < 6; ++a) {
            BossAttemptRec r;
            r.day = today - 40 + a;
            r.removed = 0.3f + 0.1f * static_cast<float>(a);
            r.won = a == 4;
            b.recent.push_back(r);
        }
        LevelRuns& r = d.runs["aethra_01"];
        r.name = "Le Bosquet Englouti";
        for (int f = 0; f < 12; ++f) r.finishes.push_back({today - 100 + 5 * f, 170.0f - static_cast<float>(f)});
        r.history = {{today - 100, 171.0f, -1.0f}, {today - 50, 165.5f, -1.0f}, {today - 5, 158.9f, -1.0f}};
        g.playStats.setData(std::move(d));
        Json unlocked = Json::object();
        const auto& all = g.achievementCatalog.achievements();
        for (size_t i = 0; i < all.size() && i < 3; ++i) unlocked[all[i].id] = "2026-0" + std::to_string(3 + i) + "-10 18:00";
        g.achievements.fromJson(Json{{"unlocked", unlocked}});
        g.companion.hatched = true;
        g.companion.xp = 2400;
        g.companion.bestStreak = 6;
    }
};

void pressKey(SDL_Scancode sc, SDL_Keycode k) {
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

}  // namespace

TEST_CASE("year review screen: every card drawn at 1280 x 720 and 1920 x 1080, in French and in English (nothing left in French)") {
    for (int size = 0; size < 2; ++size)
        for (Language lang : {Language::French, Language::English}) {
            ReviewRig rig(size ? 1920 : 1280, size ? 1080 : 720, lang);
            GameServices& g = *rig.g;
            if (lang == Language::English) i18n::startAudit();
            rig.app.pushScene(makeMainMenu(g));  // its « Ton année » in December
            rig.app.runFrames(2);
            for (int card = 0; card < 18; ++card) {  // the year's cards, then November's (2.169)
                rig.app.pushScene(makeYearReview(g, card % 9, 2026, card < 9 ? 0 : 11));
                // COSMIC_YEAR_REVIEW_SHOTS=<folder>: each card as drawn, to look at without the game.
                if (const char* dir = std::getenv("COSMIC_YEAR_REVIEW_SHOTS"))
                    rig.app.scheduledScreenshots.push_back({static_cast<int>(rig.app.frameIndex()) + 45, std::string(dir) + "/card" + std::to_string(card) +
                                                                                                             "_" + std::to_string(size ? 1920 : 1280) + "_" +
                                                                                                             i18n::code(lang) + ".png"});
                rig.app.runFrames(50);  // past the animations
                CHECK(rig.app.sceneCount() == 2);
                rig.app.popScene();
                rig.app.runFrames(1);
            }
            rig.app.pushScene(makeStatistics(g, 0));  // its « Ton année » button
            rig.app.runFrames(3);
            if (lang == Language::English) {
                const std::vector<i18n::AuditFinding> wrong = i18n::auditFindings();
                for (size_t i = 0; i < wrong.size() && i < 30; ++i)
                    std::fprintf(stderr, "  [%s] %s -> %s\n", wrong[i].reason.c_str(), wrong[i].text.c_str(), wrong[i].shown.c_str());
                CHECK(wrong.empty());
                i18n::stopAudit();
            }
        }
}

TEST_CASE("year review screen: the keys go through the cards, the summary is saved as a picture, Retour leaves") {
    ReviewRig rig(1280, 720, Language::French);
    GameServices& g = *rig.g;
    rig.app.pushScene(makeMainMenu(g));
    rig.app.runFrames(2);
    rig.app.pushScene(makeYearReview(g));
    rig.app.runFrames(3);
    // Page Down (RB) to the summary, past it nothing more.
    for (int i = 0; i < 12; ++i) {
        pressKey(SDL_SCANCODE_PAGEDOWN, SDLK_PAGEDOWN);
        rig.app.runFrames(3);
    }
    const fs::path file = Paths::userDir() / "Galerie" / "ton_annee_2026.png";
    std::error_code ec;
    fs::remove(file, ec);
    pressKey(SDL_SCANCODE_RETURN, SDLK_RETURN);  // « Enregistrer l'image », focused on arriving
    for (int i = 0; i < 500 && !fs::exists(file); ++i) {
        rig.app.runFrames(1);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(fs::exists(file));
    CHECK(rig.app.sceneCount() == 2);
    pressKey(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
    rig.app.runFrames(3);
    CHECK(rig.app.sceneCount() == 1);
    fs::remove(file, ec);
}

TEST_CASE("mystery egg reveal (2.169.1): not skippable for its animation, then « Continuer »; every word in English") {
    ReviewRig rig(1280, 720, Language::English);
    GameServices& g = *rig.g;
    rig.app.pushScene(makeMainMenu(g));
    rig.app.runFrames(2);
    i18n::startAudit();
    rig.app.pushScene(makeEggReveal(g, "mirage"));
    rig.app.runFrames(60);  // 1 s
    pressKey(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
    rig.app.runFrames(3);
    CHECK(rig.app.sceneCount() == 2);  // the animation goes on
    rig.app.runFrames(240);            // past 4.6 s: « Continuer », the words drawn
    const std::vector<i18n::AuditFinding> wrong = i18n::auditFindings();
    for (size_t i = 0; i < wrong.size() && i < 10; ++i) std::fprintf(stderr, "  [%s] %s -> %s\n", wrong[i].reason.c_str(), wrong[i].text.c_str(), wrong[i].shown.c_str());
    CHECK(wrong.empty());
    i18n::stopAudit();
    pressKey(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
    rig.app.runFrames(3);
    CHECK(rig.app.sceneCount() == 1);
}

namespace {
// 2.170: stand-ins for the scenes on top: a level being played (it holds the notifications), a menu, the end of a run.
struct PlayingScene : Scene {
    bool holdsNotifications() const override { return true; }
    void render(float) override {}
};
struct MenuOver : Scene {
    bool isOverlay() const override { return true; }
    int announcementMoment() const override { return 1; }
    void render(float) override {}
};
struct RunEnd : Scene {
    bool isOverlay() const override { return true; }
    int announcementMoment() const override { return 2; }
    void render(float) override {}
};
}  // namespace

TEST_CASE("event introduction (2.170): once per running event, at a menu or a run's end, never during a game; every word in English") {
    ReviewRig rig(1280, 720, Language::English);
    GameServices& g = *rig.g;
    g.progression.eventIntros.clear();
    const auto iso = [](std::time_t t) {
        char b[32];
        std::strftime(b, sizeof b, "%Y-%m-%dT%H:%M:%SZ", std::gmtime(&t));
        return std::string(b);
    };
    const std::time_t now = std::time(nullptr);
    Json ans = Json::parse(R"({"events": [
        {"id": "ev-old", "kind": "comet", "title": "Passée", "starts_at": "2020-01-01T00:00:00Z", "ends_at": "2020-01-08T00:00:00Z"},
        {"id": "ev-fest", "kind": "festival", "title": "Fête des lumières", "title_en": "Festival of lights",
         "body": "Des feux d'artifice partout.", "body_en": "Fireworks everywhere.", "ambiance": "fireworks"},
        {"id": "ev-egg", "kind": "mystery_egg", "title": "Œuf mystère", "title_en": "Mystery egg", "reward_cosmetic": "mirage"}]})");
    ans["now"] = iso(now);
    ans["events"][1]["starts_at"] = iso(now - 7200), ans["events"][1]["ends_at"] = iso(now + 3 * 86400);
    ans["events"][2]["starts_at"] = iso(now - 3600), ans["events"][2]["ends_at"] = iso(now + 86400);
    CHECK(g.liveEvents.apply(ans, now));

    rig.app.pushScene(std::make_unique<PlayingScene>());
    rig.app.runFrames(2);
    CHECK(!openEventIntroIfDue(g));  // a level being played
    rig.app.pushScene(std::make_unique<MenuOver>());
    rig.app.runFrames(2);
    CHECK(!openEventIntroIfDue(g));  // its pause, its settings: the level is still under them
    rig.app.pushScene(std::make_unique<RunEnd>());
    rig.app.runFrames(2);
    i18n::startAudit();
    CHECK(openEventIntroIfDue(g));  // the end of the run: the earliest started first
    CHECK(g.progression.eventIntros == std::vector<std::string>{"ev-fest"});
    rig.app.runFrames(2);
    CHECK(rig.app.sceneCount() == 4);
    CHECK(!openEventIntroIfDue(g));  // not over itself
    rig.app.runFrames(30);  // 0.5 s
    pressKey(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
    rig.app.runFrames(3);
    CHECK(rig.app.sceneCount() == 4);  // not before 1.2 s
    rig.app.runFrames(90);
    const std::vector<i18n::AuditFinding> wrong = i18n::auditFindings();
    for (size_t i = 0; i < wrong.size() && i < 10; ++i) std::fprintf(stderr, "  [%s] %s -> %s\n", wrong[i].reason.c_str(), wrong[i].text.c_str(), wrong[i].shown.c_str());
    CHECK(wrong.empty());
    i18n::stopAudit();
    pressKey(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
    rig.app.runFrames(3);
    CHECK(rig.app.sceneCount() == 3);
    CHECK(openEventIntroIfDue(g));  // then the egg's, the old one never
    rig.app.runFrames(100);
    pressKey(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
    rig.app.runFrames(3);
    CHECK(g.progression.eventIntros.size() == 2u);
    CHECK(!openEventIntroIfDue(g));
}
