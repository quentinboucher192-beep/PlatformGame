#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "engine/core/Json.h"

namespace cosmic {

/// 2.165: an event of Cosmic Online (GET /api/v1/events, docs/online/EVENTS.md), scheduled on the site de gestion.
/// What it changes in this game is never the simulation: the companion's lumen and an ambiance drawn over the levels
/// (the replays, the records and the rankings stay the same). The rewards it gives online are the server's business.
struct LiveEvent {
    std::string id, kind, title, titleEn, body, bodyEn, ambiance, rewardCosmetic;
    int64_t startsAt = 0, endsAt = 0;  // Unix seconds, server time
    int lumenMultiplier = 1, rewardMultiplier = 1;
    // 2.166: « Éclipse » (eclipse: its planet), « Comète rare » (comet: the fragments that win its cosmetic), « Boss
    // errant » (wandering_boss: its boss, its level, the community goal and where it stands: verified victories).
    // 2.168: « Œuf mystère » (mystery_egg): its egg, a companion (docs/COMPANION.md), won like a festival's cosmetic.
    std::string planet, boss, levelId;
    int fragmentsNeeded = 0, goal = 0, progress = 0;
    int eggLevels = 1;  // 2.169.1: an « Œuf mystère »'s different campaign levels to finish (egg_levels)
    /// The title / text in the game's language (the English the site gave, else the French).
    const std::string& shownTitle(bool english) const { return english && !titleEn.empty() ? titleEn : title; }
    const std::string& shownBody(bool english) const { return english && !bodyEn.empty() ? bodyEn : body; }
};

/// 2.166: what this player has of an event (GET /api/v1/events/me, the server's count): comet fragments, victories
/// given to a wandering boss, its cosmetic won.
struct LiveEventMine {
    int fragments = 0, contribution = 0;
    bool rewarded = false;
    std::string kind;  // 2.167: the event's kind (its achievements, also once it has ended); "" from an older server
};

class LiveEvents {
public:
    static constexpr size_t kMaxEvents = 8;
    static constexpr int kMaxMultiplier = 3;

    /// The server's answer, read at `localNow` (this computer's clock, Unix seconds): the events it lists and its
    /// clock (`now`), so that a computer at the wrong time still starts and ends them when the server does.
    /// False, and what was known kept, when the answer is not one. Every value is checked (kinds, ambiances,
    /// multipliers 1..3, lengths), never taken as given.
    bool apply(const Json& data, int64_t localNow);
    void clear() { events_.clear(); }

    /// The events running at `localNow` (corrected by the server's clock), soonest end first.
    std::vector<const LiveEvent*> active(int64_t localNow) const;
    /// The next event to start (within the week the server lists), or null.
    const LiveEvent* upcoming(int64_t localNow) const;
    /// The companion's lumen multiplier now: the highest of the running events (1 without one).
    int lumenMultiplier(int64_t localNow) const;
    /// The running event that gives that multiplier (null when it is 1).
    const LiveEvent* lumenEvent(int64_t localNow) const;
    /// Whether a running event asks for `ambiance` (shooting_stars, snow, shadows, fireworks).
    bool ambiance(const char* ambiance, int64_t localNow) const;
    /// 2.166: the eclipse over `planet` running now, or null.
    const LiveEvent* eclipse(const std::string& planet, int64_t localNow) const;
    /// 2.166: GET /api/v1/events/me (`data`); false, and what was known kept, when it is not an answer.
    bool applyMine(const Json& data);
    /// 2.166: this player's part of the event `id` (null: nothing known).
    const LiveEventMine* mine(const std::string& id) const;
    void clearMine() { mine_.clear(); }
    /// 2.167: every event this player has a part of (event id → its part).
    const std::map<std::string, LiveEventMine>& allMine() const { return mine_; }
    /// 2.170: the running event whose introduction this player has not seen yet (`seen`: their ids), the earliest
    /// started; null when there is none (an event that has ended is never introduced).
    const LiveEvent* unseen(const std::vector<std::string>& seen, int64_t localNow) const;
    /// Server time at `localNow`.
    int64_t serverTime(int64_t localNow) const { return localNow + offset_; }
    const std::vector<LiveEvent>& all() const { return events_; }

private:
    std::vector<LiveEvent> events_;
    std::map<std::string, LiveEventMine> mine_;
    int64_t offset_ = 0;  // server clock - this computer's clock, in seconds
};

}  // namespace cosmic
