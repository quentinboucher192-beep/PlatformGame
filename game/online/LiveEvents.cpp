#include "game/online/LiveEvents.h"

#include <algorithm>
#include <chrono>
#include <cstring>

#include "game/online/OnlineSession.h"

namespace cosmic {

namespace {

constexpr const char* kKinds[] = {"star_shower", "bonus_weekend", "festival"};
constexpr const char* kAmbiances[] = {"", "shooting_stars", "snow", "shadows", "fireworks"};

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

bool LiveEvents::ambiance(const char* ambiance, int64_t localNow) const {
    for (const LiveEvent* e : active(localNow))
        if (e->ambiance == ambiance) return true;
    return false;
}

}  // namespace cosmic
