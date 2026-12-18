// The companion (2.160, docs/COMPANION.md): its levels and stages, the lumen of a run, the day's bonus and the streak
// of days, its save. Display and progression only: nothing here is read by the simulation.

#include <algorithm>
#include <ctime>

#include "game/companion/Companion.h"
#include "game/content/ContentDatabase.h"
#include "game/coop/CoopProtocol.h"
#include "game/cosmetics/Collection.h"
#include "game/progression/Progression.h"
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

TEST_CASE("companion: levels 1 to 50 by lumen, then star levels without end; five stages, each colour opened by a level") {
    CHECK(Companion::xpForLevel(1) == 0);
    for (int l = 1; l < Companion::kSupernovaLevel + 20; ++l) {
        CHECK(Companion::xpForLevel(l + 1) > Companion::xpForLevel(l));
        CHECK(Companion::levelOf(Companion::xpForLevel(l)) == l);
        CHECK(Companion::levelOf(Companion::xpForLevel(l + 1) - 1) == l);
    }
    // 2.161: past Supernova each star level costs the same.
    CHECK(Companion::xpForLevel(52) - Companion::xpForLevel(51) == Companion::kStarCost);
    CHECK(Companion::xpForLevel(51) - Companion::xpForLevel(50) == Companion::kStarCost);
    CHECK(Companion::levelOf(Companion::kMaxXp) > 1000);
    CHECK(Companion::levelOf(Companion::xpForLevel(Companion::levelOf(Companion::kMaxXp))) == Companion::levelOf(Companion::kMaxXp));
    CHECK(Companion::stageOf(1) == 1);
    CHECK(Companion::stageOf(7) == 1);
    CHECK(Companion::stageOf(8) == 2);
    CHECK(Companion::stageOf(18) == 3);
    CHECK(Companion::stageOf(32) == 4);
    CHECK(Companion::stageOf(50) == 5);
    CHECK(Companion::stageOf(400) == 5);
    for (int s = 1; s <= 5; ++s) CHECK(Companion::stageOf(Companion::stageLevel(s)) == s);
    Companion c;
    CHECK(c.stage() == 0);  // the egg
    c.hatched = true;
    CHECK(c.stage() == 1);
    CHECK(c.stars() == 0);
    c.colour = "supernova";  // not opened yet: the first colour is shown
    CHECK(std::string(c.colourInfo().id) == "cyan");
    c.xp = Companion::xpForLevel(50);
    CHECK(std::string(c.colourInfo().id) == "supernova");
    CHECK(c.stars() == 0);
    c.xp = Companion::xpForLevel(53) + 10;
    CHECK(c.stars() == 3);
}

TEST_CASE("companion: the pace — Supernova after some three months of regular play, not within the campaign") {
    // A regular player: 4 levels a day, about 170 lumen each before the day's bonus (first clears
    // and replays mixed), a streak kept. The campaign (31 levels, some 250 lumen the first time) alone.
    Companion campaign;
    for (int i = 0; i < 31; ++i) campaign.noteRun(finished(60), true, i % 4 == 3 ? 1 : 0, 30000 + i / 3);
    CHECK(campaign.level() >= 12);
    CHECK(campaign.level() < 25);  // Astre (32) and Supernova (50) are far after the campaign
    Companion regular;
    RunResult r = finished(60);
    r.medal = Medal::Gold;  // 30 + 60 + 35 + a boss now and then: about 170
    int day = 30000;
    for (; regular.level() < Companion::kSupernovaLevel && day < 30000 + 400; ++day)
        for (int k = 0; k < 4; ++k) regular.noteRun(r, false, k == 0 ? 1 : 0, day);
    CHECK(day - 30000 > 60);   // not in two months
    CHECK(day - 30000 < 130);  // but within some four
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
    // 2.161: past the day's first 5 levels, half the lumen.
    Companion h;
    for (int k = 1; k <= 7; ++k) {
        const CompanionGain gk = h.noteRun(finished(), false, 0, day + 100);
        CHECK(gk.runOfDay == k);
        CHECK(gk.reduced == (k > 5));
        if (k > 5) CHECK(gk.total == 15);
    }
    CHECK(h.noteRun(finished(), false, 0, day + 101).reduced == false);  // a new day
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
    c.noteRun(finished(12), true, 0, 19000);
    c.shown = false;  // after the run: one left at home gains nothing (2.166)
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
    CHECK(back.seenLevel == back.level());  // never above its level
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

TEST_CASE("companion: a save of 2.160 keeps the colours it had unlocked; its level is counted again, slower") {
    Json v1 = {{"hatched", true}, {"xp", 60 * 12 + 12 * 12 * 11}, {"colour", "emeraude"}, {"seenLevel", 13}};  // level 13 in 2.160
    Companion c;
    c.fromJson(Companion::migrateFromV1(v1));
    CHECK(c.level() < 13);
    CHECK(c.seenLevel == c.level());
    CHECK(std::string(c.colourInfo().id) == "emeraude");  // kept although its level is 18 now
    const auto& list = Companion::colours();
    const auto solaire = std::find_if(list.begin(), list.end(), [](const CompanionColour& k) { return std::string(k.id) == "solaire"; });
    CHECK(!c.colourUnlocked(*solaire));  // not unlocked in 2.160 either
}

TEST_CASE("companion: the account's copy and this computer's merged — most lumen, the latest streak, the look chosen here") {
    Companion here, there;
    here.hatched = true;
    here.name = "Pixel";
    here.colour = "cyan";
    here.xp = 500;
    here.streak = 2;
    here.lastDay = 20010;
    here.bestStreak = 4;
    there.hatched = true;
    there.name = "Autre";
    there.xp = 9000;
    there.streak = 6;
    there.lastDay = 20012;
    there.bestStreak = 6;
    there.keptColours = {"rose"};
    Companion m;
    m.fromJson(Companion::merge(here.toJson(), there.toJson()));
    CHECK(m.xp == 9000);
    CHECK(m.name == "Pixel");
    CHECK(m.colour == "cyan");
    CHECK(m.streak == 6);
    CHECK(m.lastDay == 20012);
    CHECK(m.bestStreak == 6);
    CHECK(m.keptColours.size() == 1);
    // Nothing on the other side: this computer's, unchanged; nothing here: the account's.
    CHECK(Companion::merge(here.toJson(), Json::object()) == here.toJson());
    Companion fresh;
    fresh.fromJson(Companion::merge(Json::object(), there.toJson()));
    CHECK(fresh.xp == 9000);
}

TEST_CASE("companion 2.162: one companion at a time, each keeps its own level, name and colour; the day's counts are shared") {
    Companion c;
    c.hatched = true;
    c.name = "Pixel";
    c.xp = Companion::xpForLevel(20);
    c.colour = "violet";
    c.streak = 3;
    CHECK(c.species == "lumi");
    c.choose("pyralis");
    CHECK(c.species == "pyralis");
    CHECK(!c.hatched);  // a new egg
    CHECK(c.xp == 0);
    CHECK(c.name.empty());
    CHECK(c.displayName() == "Braise");
    CHECK(c.streak == 3);  // shared
    CHECK(std::string(c.colourInfo().name) == "Naturel");  // its own colour first
    CHECK(c.levelOfSpecies("lumi") == 20);
    CHECK(c.levelOfSpecies("glacior") == 0);
    c.hatched = true;
    c.xp = Companion::xpForLevel(5);
    // Saved and read back (the stable included), then back to Lumi: as it was left.
    Companion d;
    d.fromJson(c.toJson());
    CHECK(d.species == "pyralis");
    CHECK(d.level() == 5);
    CHECK(d.hatchedOf("lumi"));
    d.choose("lumi");
    CHECK(d.name == "Pixel");
    CHECK(d.level() == 20);
    CHECK(d.colour == "violet");
    CHECK(d.levelOfSpecies("pyralis") == 5);
    // Unknown species: Lumi; a stable entry for an unknown species or the active one is dropped.
    Json bad = d.toJson();
    bad["species"] = "inconnu";
    bad["stable"]["inconnu"] = Json{{"xp", 99}};
    bad["stable"]["lumi"] = Json{{"xp", 99}};
    Companion e;
    e.fromJson(bad);
    CHECK(e.species == "lumi");
    CHECK(!e.stable.contains("inconnu"));
    CHECK(!e.stable.contains("lumi"));
    CHECK(e.stable.contains("pyralis"));
    // A save of 2.161 (no species): Lumi, nothing else.
    Companion f;
    f.fromJson(Json{{"hatched", true}, {"xp", 300}});
    CHECK(f.species == "lumi");
    CHECK(f.stable.empty());
}

TEST_CASE("companion 2.162: the account's copy and this computer's merged companion by companion") {
    Companion here, there;
    here.hatched = true;
    here.xp = 1000;
    here.choose("sylvanox");  // Lumi in the stable, Mousse an egg here
    there.hatched = true;
    there.xp = 50;
    there.choose("glacior");
    there.hatched = true;
    there.xp = 4000;
    there.name = "Hulotte";
    Companion m;
    m.fromJson(Companion::merge(here.toJson(), there.toJson()));
    CHECK(m.species == "sylvanox");  // the one chosen here
    CHECK(m.levelOfSpecies("lumi") == Companion::levelOf(1000));
    CHECK(m.levelOfSpecies("glacior") == Companion::levelOf(4000));
    CHECK(m.hatchedOf("glacior"));
    m.choose("glacior");
    CHECK(m.name == "Hulotte");
}

TEST_CASE("companion 2.163: its look for the others in coop, and back to a pose (bounded)") {
    Companion c;
    CHECK(!c.look().shown());  // still an egg
    c.hatched = true;
    c.choose("drakonys");
    c.hatched = true;
    c.xp = Companion::xpForLevel(Companion::kSupernovaLevel + 3);
    const CompanionLook l = c.look();
    CHECK(l.shown());
    CHECK(Companion::allSpecies()[l.species].id == std::string("drakonys"));
    CHECK(l.stage == 5);
    CHECK(l.stars == 3);
    CHECK(l.colour == 0);  // its « Naturel »
    c.shown = false;
    CHECK(!c.look().shown());
    CHECK(Companion::allSpecies().size() <= coopnet::kCompanionSpecies);
    CHECK(Companion::colours().size() <= coopnet::kCompanionColours);
}

TEST_CASE("companion (2.166): one taken along at a time, and it alone gains the lumen") {
    Companion c;
    c.hatched = true;
    c.choose("lumi");
    c.stable["pyralis"] = {{"hatched", true}, {"xp", 100}};
    CHECK(c.takeAlong("pyralis"));
    CHECK(c.species == "pyralis");
    CHECK(c.shown);
    const int lumiXp = c.levelOfSpecies("lumi"), braiseXp = c.xp;
    c.noteRun(finished(60), true, 0, 30000);
    CHECK(c.xp > braiseXp);                       // the one taken along
    CHECK(c.levelOfSpecies("lumi") == lumiXp);    // the others: nothing
    CHECK(c.takeAlong(""));                       // none: none follows, none gains
    CHECK(!c.shown);
    const int xpOff = c.xp;
    c.noteRun(finished(60), false, 0, 30001);
    CHECK(c.xp == xpOff);
    CHECK(!c.takeAlong(""));
}

TEST_CASE("companion 2.168: the mirage, an event's egg — locked without the server's reward, unlocked by it alone") {
    const CompanionSpecies& mirage = Companion::speciesOf("mirage");
    CHECK(mirage.id == std::string("mirage"));
    CHECK(mirage.event);
    CHECK(Companion::allSpecies().back().id == std::string("mirage"));  // last: the others keep their index (coop, saves)
    Progression p;
    ContentDatabase content;
    Companion c;
    CHECK(!c.speciesUnlocked(mirage, p, content));
    CHECK(c.newEggs(p, content) == 0);
    // GET /players/me/rewards: a cosmetic of the same name unlocks nothing; the event's companion does.
    auto reward = [](const char* kind) {
        return Json{{"challenge", {{"id", "event:6f1c2a4e-1b7d-4c55-9d1e-2f0a9b3c4d5e"}, {"kind", nullptr}, {"period", nullptr}, {"date", nullptr}}},
                    {"kind", kind},
                    {"ref", "mirage"},
                    {"granted_at", "2026-12-15T12:00:00.000Z"}};
    };
    auto cosmetic = WonRewards::fromJson(Json::array({reward("item")}));
    CHECK(cosmetic.has_value());
    CHECK(!c.setEventEggs(*cosmetic));
    CHECK(!c.speciesUnlocked(mirage, p, content));
    auto won = WonRewards::fromJson(Json::array({reward("companion")}));
    CHECK(won.has_value());
    CHECK(won->companion("mirage"));
    CHECK(!won->has("mirage"));  // never a cosmetic of the Collection
    CHECK(won->origin("mirage") == nullptr);
    CHECK(!c.setEventEggs(*won));
    CHECK(c.speciesUnlocked(mirage, p, content));
    CHECK(c.newEggs(p, content) == 1);  // its egg waits on the companion's screen
    // The rewards as kept on this computer (state.json), read back offline: still won.
    auto cached = WonRewards::fromJson(won->toJson());
    CHECK(cached.has_value());
    CHECK(cached->companion("mirage"));

    // Once won, a companion like a planet's: it hatches, evolves, follows Nova, is saved and read back.
    c.choose("mirage");
    c.hatched = true;
    c.xp = Companion::xpForLevel(20);
    CHECK(c.newEggs(p, content) == 0);
    CHECK(c.stage() == 3);
    CHECK(c.look().species == 8);
    CHECK(c.look().species < coopnet::kCompanionSpecies);
    CHECK(std::string(c.palette().front().name) == "Naturel");
    Companion d;
    d.fromJson(c.toJson());
    CHECK(d.species == "mirage");
    CHECK(d.level() == 20);
    CHECK(d.eventEggs.empty());   // never read from its file
    CHECK(!d.setEventEggs(*cached));  // the rewards say it: it stays
    CHECK(d.species == "mirage");
    CHECK(d.toJson().dump().find("eventEggs") == std::string::npos);  // never written to it either

    // Its file alone, or the account's copy merged into this computer's, unlocks nothing.
    Companion here;
    here.fromJson(Companion::merge(Companion{}.toJson(), c.toJson()));
    CHECK(here.stable.contains("mirage"));
    CHECK(!here.speciesUnlocked(mirage, p, content));
    Companion copy;
    copy.fromJson(Companion::merge(Json::object(), c.toJson()));  // the copy alone, the mirage following Nova
    CHECK(copy.species == "mirage");
    CHECK(copy.setEventEggs(WonRewards{}));  // no reward read (or another account's): Lumi follows Nova in its place
    CHECK(copy.species == "lumi");
    CHECK(!copy.speciesUnlocked(mirage, p, content));
    CHECK(copy.levelOfSpecies("mirage") == 20);  // its progress kept for when the reward is read
    // The administrators' preview: every event companion.
    CHECK(!copy.setEventEggs(WonRewards{}, true));
    CHECK(copy.speciesUnlocked(mirage, p, content));
}
