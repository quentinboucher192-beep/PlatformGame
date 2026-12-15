#pragma once

#include <cstdint>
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
    /// The title / text in the game's language (the English the site gave, else the French).
    const std::string& shownTitle(bool english) const { return english && !titleEn.empty() ? titleEn : title; }
    const std::string& shownBody(bool english) const { return english && !bodyEn.empty() ? bodyEn : body; }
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
    /// Server time at `localNow`.
    int64_t serverTime(int64_t localNow) const { return localNow + offset_; }
    const std::vector<LiveEvent>& all() const { return events_; }

private:
    std::vector<LiveEvent> events_;
    int64_t offset_ = 0;  // server clock - this computer's clock, in seconds
};

}  // namespace cosmic
