#include "game/online/LiveEvents.h"

#include <algorithm>
#include <chrono>
#include <cstring>

#include "game/online/OnlineSession.h"

namespace cosmic {

namespace {

constexpr const char* kKinds[] = {"star_shower", "bonus_weekend", "festival", "eclipse", "comet", "wandering_boss", "mystery_egg"};
constexpr const char* kAmbiances[] = {"", "shooting_stars", "snow", "shadows", "fireworks", "eclipse"};
constexpr int kMaxCount = 1'000'000'000;

std::optional<int64_t> unixOf(const std::string& iso) {
    auto t = parseIsoUtc(iso);
    if (!t) return std::nullopt;
    return std::chrono::duration_cast<std::chrono::seconds>(t->time_since_epoch()).count();
}

template <size_t N>
bool oneOf(const std::string& v, const char* const (&set)[N]) {
    return std::any_of(std::begin(set), std::end(set), [&](const char* s) { return v == s; });
}

/// At most `max` bytes, never cut inside a UTF-8 character.
std::string capped(std::string s, size_t max) {
    if (s.size() <= max) return s;
    size_t n = max;
    while (n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) --n;
    s.resize(n);
    return s;
}

}  // namespace

bool LiveEvents::apply(const Json& data, int64_t localNow) {
    if (!data.is_object() || !data.contains("events") || !data["events"].is_array()) return false;
    const auto now = unixOf(jstr(data, "now"));
    if (!now) return false;
    std::vector<LiveEvent> got;
    for (const Json& e : data["events"]) {
        if (got.size() >= kMaxEvents) break;
        LiveEvent ev;
        ev.id = capped(jstr(e, "id"), 64);
        ev.kind = jstr(e, "kind");
        ev.ambiance = jstr(e, "ambiance");
        ev.title = capped(jstr(e, "title"), 240);
        ev.titleEn = capped(jstr(e, "title_en"), 240);
        ev.body = capped(jstr(e, "body"), 960);
        ev.bodyEn = capped(jstr(e, "body_en"), 960);
        ev.rewardCosmetic = capped(jstr(e, "reward_cosmetic"), 64);
        const auto s = unixOf(jstr(e, "starts_at")), en = unixOf(jstr(e, "ends_at"));
        // A kind or an ambiance this version does not know is left out, never guessed.
        if (ev.id.empty() || ev.title.empty() || !s || !en || *en <= *s || !oneOf(ev.kind, kKinds) || !oneOf(ev.ambiance, kAmbiances)) continue;
        ev.startsAt = *s;
        ev.endsAt = *en;
        ev.lumenMultiplier = std::clamp(jget<int>(e, "lumen_multiplier", 1), 1, kMaxMultiplier);
        ev.rewardMultiplier = std::clamp(jget<int>(e, "reward_multiplier", 1), 1, kMaxMultiplier);
        // 2.166: what each new kind needs; one without it is left out.
        ev.planet = capped(jstr(e, "planet"), 64);
        ev.boss = capped(jstr(e, "boss"), 64);
        ev.levelId = capped(jstr(e, "level_id"), 128);
        ev.fragmentsNeeded = std::clamp(jget<int>(e, "fragments_needed", 10), 1, 100);
        ev.goal = std::clamp(jget<int>(e, "goal", 0), 0, kMaxCount);
        ev.progress = std::clamp(jget<int>(e, "progress", 0), 0, kMaxCount);
        ev.eggLevels = std::clamp(jget<int>(e, "egg_levels", 1), 1, 50);
        if (ev.kind == "eclipse" && ev.planet.empty()) continue;
        if (ev.kind == "wandering_boss" && (ev.goal <= 0 || ev.levelId.empty())) continue;
        got.push_back(std::move(ev));
    }
    std::sort(got.begin(), got.end(), [](const LiveEvent& a, const LiveEvent& b) { return a.startsAt < b.startsAt; });
    events_ = std::move(got);
    offset_ = *now - localNow;
    return true;
}

std::vector<const LiveEvent*> LiveEvents::active(int64_t localNow) const {
    const int64_t t = serverTime(localNow);
    std::vector<const LiveEvent*> out;
    for (const auto& e : events_)
        if (e.startsAt <= t && t < e.endsAt) out.push_back(&e);
    std::sort(out.begin(), out.end(), [](const LiveEvent* a, const LiveEvent* b) { return a->endsAt < b->endsAt; });
    return out;
}

const LiveEvent* LiveEvents::unseen(const std::vector<std::string>& seen, int64_t localNow) const {
    const int64_t t = serverTime(localNow);
    for (const auto& e : events_)  // sorted by start
        if (e.startsAt <= t && t < e.endsAt && std::find(seen.begin(), seen.end(), e.id) == seen.end()) return &e;
    return nullptr;
}

const LiveEvent* LiveEvents::upcoming(int64_t localNow) const {
    const int64_t t = serverTime(localNow);
    for (const auto& e : events_)  // sorted by start
        if (e.startsAt > t) return &e;
    return nullptr;
}

const LiveEvent* LiveEvents::lumenEvent(int64_t localNow) const {
    const LiveEvent* best = nullptr;
    for (const LiveEvent* e : active(localNow))
        if (e->lumenMultiplier > 1 && (!best || e->lumenMultiplier > best->lumenMultiplier)) best = e;
    return best;
}

int LiveEvents::lumenMultiplier(int64_t localNow) const {
    const LiveEvent* e = lumenEvent(localNow);
    return e ? e->lumenMultiplier : 1;
}

const LiveEvent* LiveEvents::eclipse(const std::string& planet, int64_t localNow) const {
    if (planet.empty()) return nullptr;
    for (const LiveEvent* e : active(localNow))
        if (e->kind == "eclipse" && e->planet == planet) return e;
    return nullptr;
}

bool LiveEvents::applyMine(const Json& data) {
    if (!data.is_object() || !data.contains("events") || !data["events"].is_array()) return false;
    std::map<std::string, LiveEventMine> got;
    for (const Json& e : data["events"]) {
        const std::string id = capped(jstr(e, "id"), 64);
        if (id.empty() || got.size() >= 32) continue;
        LiveEventMine m;
        m.fragments = std::clamp(jget<int>(e, "fragments", 0), 0, kMaxCount);
        m.contribution = std::clamp(jget<int>(e, "contribution", 0), 0, kMaxCount);
        m.rewarded = jget<bool>(e, "rewarded", false);
        m.kind = capped(jstr(e, "kind"), 32);
        got[id] = m;
    }
    mine_ = std::move(got);
    return true;
}

const LiveEventMine* LiveEvents::mine(const std::string& id) const {
    auto it = mine_.find(id);
    return it == mine_.end() ? nullptr : &it->second;
}

bool LiveEvents::ambiance(const char* ambiance, int64_t localNow) const {
    for (const LiveEvent* e : active(localNow))
        if (e->ambiance == ambiance) return true;
    return false;
}

}  // namespace cosmic
