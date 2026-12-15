// 2.165: the events of Cosmic Online as the game reads them (GET /api/v1/events, docs/online/EVENTS.md).
#include "game/online/LiveEvents.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
// 2026-12-15T12:00:00Z
constexpr int64_t kNoon = 1797336000;

Json answer() {
    return Json::parse(R"({
      "now": "2026-12-15T12:00:00.000Z",
      "events": [
        {"id": "a", "kind": "star_shower", "title": "Pluie d'étoiles", "title_en": "Star shower", "body": "x2", "body_en": "",
         "starts_at": "2026-12-15T10:00:00.000Z", "ends_at": "2026-12-17T10:00:00.000Z",
         "lumen_multiplier": 2, "reward_multiplier": 1, "ambiance": "shooting_stars", "reward_cosmetic": null},
        {"id": "b", "kind": "festival", "title": "Noël cosmique", "starts_at": "2026-12-20T00:00:00.000Z",
         "ends_at": "2026-12-27T00:00:00.000Z", "lumen_multiplier": 9, "ambiance": "snow"},
        {"id": "c", "kind": "unknown_kind", "title": "?", "starts_at": "2026-12-15T10:00:00.000Z", "ends_at": "2026-12-16T10:00:00.000Z"},
        {"id": "d", "kind": "festival", "title": "Ombres", "starts_at": "2026-12-15T10:00:00.000Z", "ends_at": "2026-12-16T10:00:00.000Z",
         "ambiance": "lasers"},
        {"id": "e", "kind": "bonus_weekend", "title": "Backwards", "starts_at": "2026-12-16T10:00:00.000Z", "ends_at": "2026-12-15T10:00:00.000Z"}
      ]})");
}
}  // namespace

TEST_CASE("live events: read and checked, unknown kinds, ambiances and bad windows left out") {
    LiveEvents ev;
    CHECK(ev.apply(answer(), kNoon));
    CHECK(ev.all().size() == 2u);  // c (kind), d (ambiance), e (ends before it starts) dropped
    CHECK(ev.all()[1].lumenMultiplier == 3);  // 9 clamped to 3
    CHECK(ev.all()[0].shownTitle(true) == "Star shower");
    CHECK(ev.all()[0].shownBody(true) == "x2");  // no English given: the French
    CHECK(!ev.apply(Json::parse(R"({"events": []})"), kNoon));  // no server clock: not an answer, the events kept
    CHECK(ev.all().size() == 2u);
}

TEST_CASE("live events: running now on the server's clock, the lumen and the ambiance") {
    LiveEvents ev;
    CHECK(ev.apply(answer(), kNoon));
    CHECK(ev.active(kNoon).size() == 1u);
    CHECK(ev.lumenMultiplier(kNoon) == 2);
    CHECK(ev.ambiance("shooting_stars", kNoon));
    CHECK(!ev.ambiance("snow", kNoon));
    CHECK(ev.upcoming(kNoon) && ev.upcoming(kNoon)->id == "b");
    CHECK(ev.lumenMultiplier(kNoon + 2 * 86400) == 1);  // ended on 17 December, 10:00
    // A computer one day late: the server's clock decides.
    LiveEvents late;
    CHECK(late.apply(answer(), kNoon - 86400));
    CHECK(late.lumenMultiplier(kNoon - 86400) == 2);
    CHECK(late.ambiance("snow", kNoon - 86400 + 5 * 86400 + 12 * 3600));  // 20 December, 12:00 on the server
}
