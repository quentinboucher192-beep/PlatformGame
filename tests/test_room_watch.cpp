// Watching a friend in a raid or an online coop room (game/online/RoomWatch, ui/screens/RoomSpectateScene.cpp,
// docs/online/API.md §8.7 ter): the server's answer read without trusting it, whom the camera may follow (only the
// players who let their friends watch them, in the game shown, wrapping), what SOCIAL › Amis and the bar say of what
// the friend plays, and why watching stops (an end goes back to SOCIAL by itself, a problem waits to be read).

#include <string>

#include "engine/core/Json.h"
#include "game/online/RoomWatch.h"
#include "tests/TestFramework.h"

using namespace cosmic;
using namespace cosmic::roomwatch;

namespace {

const char* kRoom = "6f1c2a43-8a3e-4c3e-9a51-0e8f6b1f2d10";
const char* kKey = "0b8c3e2f-9d4a-4f6b-8e1c-2a7d5c9e3f41";

Json raidAnswer() {
    return Json{{"live", true},
                {"kind", "raid"},
                {"room", kRoom},
                {"key", kKey},
                {"renew_seconds", 4},
                {"players", 8},
                {"friend_seat", 2},
                {"seats",
                 Json::array({Json{{"seat", 5}, {"name", "Orion"}, {"friend", false}, {"playing", true}},
                              Json{{"seat", 2}, {"name", "Lyra"}, {"friend", true}, {"playing", true}},
                              Json{{"seat", 0}, {"name", nullptr}, {"friend", false}, {"playing", false}}})},
                {"level", Json{{"source", "raid"}, {"id", "raid:asterion_bras_droit"}, {"hash", "3.7.d3"}}},
                {"raid", Json{{"branch", "asterion_bras_droit"},
                              {"part", "bras_droit"},
                              {"branch_name", "BRAS DROIT"},
                              {"zone_name", "Biceps de basalte"},
                              {"group", 3},
                              {"zone", 2},
                              {"start_zone", 0},
                              {"event", "world"}}}};
}

Json coopAnswer(const std::string& source) {
    Json level{{"source", source}, {"id", source == "campaign" ? "pyralis_07" : kRoom}, {"hash", std::string(64, 'a')}, {"title", "Le Gouffre Final"}};
    if (source == "community") level["version"] = 3;
    return Json{{"live", true},
                {"kind", "coop"},
                {"room", kRoom},
                {"key", kKey},
                {"players", 2},
                {"friend_seat", 0},
                {"seats", Json::array({Json{{"seat", 0}, {"name", "Nova"}, {"friend", true}, {"playing", true}},
                                       Json{{"seat", 1}, {"name", "Vega"}, {"friend", false}, {"playing", true}}})},
                {"level", level}};
}

}  // namespace

TEST_CASE("room watch: the server's answer, read without trusting it") {
    auto r = readRoom(raidAnswer());
    CHECK(r.has_value());
    CHECK(r->raid());
    CHECK(r->room == kRoom && r->key == kKey);
    CHECK(r->renewSeconds == 4 && r->players == 8 && r->friendSeat == 2);
    CHECK(r->part == "bras_droit" && r->branchName == "BRAS DROIT" && r->zone == 2 && r->group == 3 && r->startZone == 0 && r->event == "world");
    CHECK(r->levelId == "raid:asterion_bras_droit" && r->levelHash == "3.7.d3");
    // The seats in order, the friend marked by the friend's seat (never by what a seat says of itself).
    CHECK(r->seats.size() == 3);
    CHECK(r->seats[0].seat == 0 && r->seats[1].seat == 2 && r->seats[2].seat == 5);
    CHECK(r->seats[1].friendSeat && !r->seats[0].friendSeat && !r->seats[2].friendSeat);
    // A player who does not let their friends watch them: no name here, « Joueur N » shown, never followed.
    CHECK(r->nameOf(0) == "Joueur 1");
    CHECK(r->nameOf(2) == "Lyra" && r->nameOf(5) == "Orion");
    CHECK(r->nameOf(7) == "Joueur 8");  // a free seat
    CHECK(!r->followable(0) && r->followable(2) && r->followable(5) && !r->followable(7));

    auto c = readRoom(coopAnswer("community"));
    CHECK(c.has_value() && !c->raid());
    CHECK(c->levelSource == "community" && c->levelVersion == 3 && c->levelTitle == "Le Gouffre Final");
    CHECK(c->renewSeconds == 4);  // the default when the server says nothing

    // Not live, or anything malformed: nothing to watch.
    CHECK(!readRoom(Json{{"live", false}}).has_value());
    CHECK(!readRoom(Json::array()).has_value());
    Json bad = raidAnswer();
    bad["key"] = "../../etc";
    CHECK(!readRoom(bad).has_value());
    bad = raidAnswer();
    bad["kind"] = "solo";
    CHECK(!readRoom(bad).has_value());
    bad = raidAnswer();
    bad["friend_seat"] = 4;  // a seat the answer does not list
    CHECK(!readRoom(bad).has_value());
    bad = raidAnswer();
    bad["players"] = 12;  // more seats than a raid has
    CHECK(!readRoom(bad).has_value());
    bad = coopAnswer("campaign");
    bad["players"] = 8;  // a coop room has 3 seats at most
    CHECK(!readRoom(bad).has_value());
    bad = coopAnswer("campaign");
    bad["level"]["source"] = "workshop";
    CHECK(!readRoom(bad).has_value());
    bad = raidAnswer();
    bad["raid"].erase("part");  // which branch to load: required
    CHECK(!readRoom(bad).has_value());
    bad = raidAnswer();
    bad["level"] = "raid:x";
    CHECK(!readRoom(bad).has_value());
    // A seat out of the room, or listed twice, is ignored; a name too long is cut.
    Json odd = raidAnswer();
    odd["seats"].push_back(Json{{"seat", 9}, {"name", "Intrus"}});
    odd["seats"].push_back(Json{{"seat", 5}, {"name", "Double"}});
    odd["seats"].push_back(Json{{"seat", 6}, {"name", std::string(300, 'x')}});
    auto o = readRoom(odd);
    CHECK(o.has_value() && o->seats.size() == 4);
    CHECK(o->nameOf(5) == "Orion");
    CHECK(o->nameOf(6).size() == 40);
}

TEST_CASE("room watch: previous and next follow only the players who let friends watch them") {
    const Room r = *readRoom(raidAnswer());
    auto all = [](int) { return true; };
    // From the friend (seat 2): next is Orion (5), then back to the friend (seat 0 hides itself).
    CHECK(stepSeat(r, 2, +1, all) == 5);
    CHECK(stepSeat(r, 5, +1, all) == 2);
    CHECK(stepSeat(r, 2, -1, all) == 5);
    CHECK(stepSeat(r, 5, -1, all) == 2);
    // A player not in the game shown (gone, a free seat): skipped; only the friend left: the friend.
    auto onlyFriend = [](int s) { return s == 2; };
    CHECK(stepSeat(r, 2, +1, onlyFriend) == 2);
    CHECK(stepSeat(r, 5, +1, onlyFriend) == 2);
    // Nobody to follow at all.
    CHECK(stepSeat(r, 2, +1, [](int) { return false; }) == -1);
    // From no seat (-1): the first (or the last) one.
    CHECK(stepSeat(r, -1, +1, all) == 2);
    CHECK(stepSeat(r, -1, -1, all) == 5);
    const Room c = *readRoom(coopAnswer("campaign"));
    CHECK(stepSeat(c, 0, +1, all) == 1);
    CHECK(stepSeat(c, 1, +1, all) == 0);
}

TEST_CASE("room watch: what the friend plays, as SOCIAL and the bar say it") {
    const Playing raid = playingOf(Json{{"kind", "raid"}, {"branch_name", "BRAS DROIT"}, {"zone", 3}, {"zone_name", "Biceps de basalte"}});
    CHECK(raid.prefix == "En raid · ");
    CHECK(raid.title == "Asterion, BRAS DROIT, zone 3 (Biceps de basalte)");
    CHECK(!raid.verbatim);
    CHECK(playingOf(Json{{"kind", "raid"}, {"branch_name", "CRÂNE"}, {"zone", 1}}).title == "Asterion, CRÂNE, zone 1");
    CHECK(playingOf(Json{{"kind", "raid"}, {"branch_name", "TORSE"}, {"zone", 0}}).title == "Asterion, TORSE");
    const Playing camp = playingOf(Json{{"kind", "coop"}, {"level_title", "La Forge du Noyau"}, {"level_source", "campaign"}});
    CHECK(camp.prefix == "En coopération · " && camp.title == "La Forge du Noyau" && !camp.verbatim);
    // A community level's title is its author's: never translated.
    CHECK(playingOf(Json{{"kind", "coop"}, {"level_title", "Le Gouffre Final"}, {"level_source", "community"}}).verbatim);
    CHECK(playingOf(Json{{"kind", "solo"}}).title.empty());
    CHECK(playingOf(Json()).prefix.empty());
    // The same from the watch key's answer.
    CHECK(playingOf(*readRoom(raidAnswer())).title == "Asterion, BRAS DROIT, zone 2 (Biceps de basalte)");
    CHECK(playingOf(*readRoom(coopAnswer("community"))).verbatim);
    // The colours of the seats: a coop room's three, a raid's eight (each its own).
    CHECK(seatColor(0, false).r == 62 && seatColor(1, false).r == 255);
    CHECK(seatColor(2, true).r == 124 && seatColor(7, true).r == 255 && seatColor(9, true).r == seatColor(7, true).r);
}

TEST_CASE("room watch: why it stops, said; an end goes back to SOCIAL, a problem waits") {
    for (Stop s : {Stop::NotPlaying, Stop::Over, Stop::Completed, Stop::Failed, Stop::Wiped}) {
        CHECK(stopReturns(s));
        const StopText t = stopText(s, "Lyra");
        CHECK(!t.title.empty() && t.title.find("Lyra") != std::string::npos);
    }
    for (Stop s : {Stop::Forbidden, Stop::SignedOut, Stop::Version}) CHECK(!stopReturns(s));
    CHECK(stopText(Stop::Forbidden, "Lyra").title == "Vous ne pouvez pas regarder la partie de Lyra.");
    CHECK(stopText(Stop::Wiped, "Lyra").title == "Le groupe de Lyra a été éliminé.");
    CHECK(stopText(Stop::None, "Lyra").title.empty());
    CHECK(kMissesToStop >= 2);  // a short absence of the friend's game is forgiven
}
