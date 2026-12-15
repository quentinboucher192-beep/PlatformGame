// The companion (2.160, docs/COMPANION.md): its levels and stages, the lumen of a run, the day's bonus and the streak
// of days, its save. Display and progression only: nothing here is read by the simulation.

#include <ctime>

#include "game/companion/Companion.h"
#include "game/records/Records.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
RunResult finished(int collectibles = 0) {
    RunResult r;
    r.levelId = "sylvanox_01";
    r.completed = true;
    r.collectibles = collectibles;
    return r;
}
}  // namespace

TEST_CASE("companion: levels 1 to 30 by lumen, five stages, each colour opened by a level") {
    CHECK(Companion::xpForLevel(1) == 0);
    for (int l = 1; l < Companion::kMaxLevel; ++l) {
        CHECK(Companion::xpForLevel(l + 1) > Companion::xpForLevel(l));
        CHECK(Companion::levelOf(Companion::xpForLevel(l)) == l);
        CHECK(Companion::levelOf(Companion::xpForLevel(l + 1) - 1) == l);
    }
    CHECK(Companion::levelOf(1 << 28) == Companion::kMaxLevel);
    CHECK(Companion::stageOf(1) == 1);
    CHECK(Companion::stageOf(4) == 1);
    CHECK(Companion::stageOf(5) == 2);
    CHECK(Companion::stageOf(12) == 3);
    CHECK(Companion::stageOf(20) == 4);
    CHECK(Companion::stageOf(30) == 5);
    for (int s = 1; s <= 5; ++s) CHECK(Companion::stageOf(Companion::stageLevel(s)) == s);
    Companion c;
    CHECK(c.stage() == 0);  // the egg
    c.hatched = true;
    CHECK(c.stage() == 1);
    c.colour = "supernova";  // not opened yet: the first colour is shown
    CHECK(std::string(c.colourInfo().id) == "cyan");
    c.xp = Companion::xpForLevel(30);
    CHECK(std::string(c.colourInfo().id) == "supernova");
}

TEST_CASE("companion: a run's lumen, never for a training run or a level not finished") {
    RunResult r = finished(20);
    r.relics = 1;
    r.secrets = 2;
    r.medal = Medal::Gold;
    CHECK(Companion::runLumen(r, true, 1) == 30 + 60 + 20 + 15 + 40 + 40 + 35);
    CHECK(Companion::runLumen(finished(500), false, 0) == 30 + 60);  // the shards count up to 60
    RunResult t = finished();
    t.training = true;
    CHECK(Companion::runLumen(t, true, 0) == 0);
    RunResult f = finished();
    f.completed = false;
    CHECK(Companion::runLumen(f, true, 0) == 0);
    Companion c;
    const CompanionGain g = c.noteRun(t, true, 0, 1000);
    CHECK(g.total == 0);
    CHECK(c.xp == 0);
    CHECK(c.lastDay == 0);  // a training run does not take the day's bonus
}

TEST_CASE("companion: the first level of a day counts double, triple from 7 days in a row; a missed day starts again") {
    Companion c;
    const int day = 20000;
    CompanionGain g = c.noteRun(finished(), false, 0, day);
    CHECK(g.firstOfDay);
    CHECK(g.multiplier == 2);
    CHECK(g.total == 60);
    CHECK(c.streak == 1);
    g = c.noteRun(finished(), false, 0, day);  // same day: no bonus
    CHECK(!g.firstOfDay);
    CHECK(g.multiplier == 1);
    CHECK(c.xp == 90);
    for (int d = 1; d < 6; ++d) CHECK(c.noteRun(finished(), false, 0, day + d).multiplier == 2);
    CHECK(c.streak == 6);
    g = c.noteRun(finished(), false, 0, day + 6);
    CHECK(c.streak == 7);
    CHECK(g.multiplier == 3);
    g = c.noteRun(finished(), false, 0, day + 8);  // a day missed
    CHECK(c.streak == 1);
    CHECK(g.multiplier == 2);
    CHECK(c.bestStreak == 7);
    // The level reached is reported.
    Companion d;
    g = d.noteRun(finished(60), true, 2, day);
    CHECK(g.levelBefore == 1);
    CHECK(g.levelAfter == Companion::levelOf(d.xp));
    CHECK(g.levelAfter > 1);
}

TEST_CASE("companion: saved and read back, damaged values bounded") {
    Companion c;
    c.hatched = true;
    c.name = "Pixel";
    c.colour = "rose";
    c.shown = false;
    c.noteRun(finished(12), true, 0, 19000);
    c.seenLevel = 2;
    c.pets = 5;
    Companion back;
    back.fromJson(c.toJson());
    CHECK(back.toJson() == c.toJson());
    Json bad = c.toJson();
    bad["xp"] = -50;
    bad["seenLevel"] = 999;
    bad["name"] = std::string(300, 'a');
    back.fromJson(bad);
    CHECK(back.xp == 0);
    CHECK(back.seenLevel == Companion::kMaxLevel);
    CHECK(back.name.size() == 64);
}

TEST_CASE("companion: the local day moves by one every 24 hours") {
    const long long noon = 1765713600;  // 2025-12-14 12:00 UTC
    const int d0 = Companion::localDay(noon);
    CHECK(d0 > 20000);
    for (int k = 1; k <= 40; ++k) {
        const int dk = Companion::localDay(noon + 86400LL * k);
        CHECK(dk - d0 == k);
    }
}
