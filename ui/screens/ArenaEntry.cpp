#include "ui/screens/ArenaEntry.h"

#include <cmath>
#include <limits>
#include <map>

#include "engine/core/Log.h"
#include "engine/core/Paths.h"
#include "game/GameServices.h"
#include "game/content/BossStories.h"
#include "game/gameplay/ArenaStyles.h"
#include "game/gameplay/GameWorld.h"
#include "game/progression/Progression.h"
#include "game/raid/EntryFilms.h"
#include "game/raid/RaidBranch.h"
#include "game/raid/RaidRun.h"
#include "ui/screens/BossStoryScene.h"

namespace cosmic::arenaentry {

namespace {
constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
}  // namespace

std::shared_ptr<const BossStory> film(const std::string& id) {
    static std::map<std::string, std::shared_ptr<const BossStory>> cached;
    if (const auto it = cached.find(id); it != cached.end()) return it->second;
    if (!raid::entryFilmById(id)) return nullptr;
    std::shared_ptr<const BossStory>& slot = cached[id];
    std::string err;
    if (auto f = story::loadFilm(Paths::dataDir() / "raids" / (id + ".json"), &err)) slot = std::make_shared<const BossStory>(std::move(*f));
    else Log::warn("Film d'arène {} : {}", id, err);
    return slot;
}

std::unique_ptr<Scene> makeReplay(GameServices& g, const std::string& id) {
    auto f = film(id);
    return f ? makeFilm(g, f, false) : nullptr;
}

void noteSeen(GameServices& g, const raid::EntryFilm& f) {
    const int bit = 1 << f.bit;
    if ((g.progression.entryFilms & bit) != 0) return;
    g.progression.entryFilms |= bit;
    g.progression.save();
}

float filmClock(const raid::RaidRun& run, int zone) {
    if (!run.entryHold(zone)) return kNaN;
    return static_cast<float>(run.entryHoldElapsed(zone)) / static_cast<float>(kSimHz) - raid::kEntryLead;
}

void Director::reset() {
    transition_.stop();
    holding_ = false;
    zone_ = -1;
    pushedZone_ = -1;
    pushedStart_ = 0;
}

void Director::zoneChanged(const raid::RaidRun& run, int from, int to) {
    zone_ = to;
    // Only from the lair's vestiaire into an arena of a gigaboss still there (its own style's motif).
    if (from != raid::kLairArmory || to == raid::kLairArmory) return;
    const raid::ZoneRules* rules = run.rulesOf(to);
    const GameWorld* w = run.worldOf(to);
    if (!rules || !w || !rules->gigaboss.present) return;
    const int style = arenaStyleOfObject(w->level(), rules->gigaboss.boss);
    if (style >= 0 && style < kRaidArenaStyles) transition_.start(style);
}

void Director::update(GameServices& g, const raid::RaidRun& run, std::weak_ptr<int> life, std::function<const raid::RaidRun*()> runNow, bool live,
                      float dt) {
    transition_.update(dt);
    const int zone = run.focusedZone();
    const raid::EntryFilm* f = run.entryHold(zone);
    holding_ = f != nullptr;
    if (!f) return;
    const uint32_t start = run.tick() - run.entryHoldElapsed(zone);  // the step its hold started at (the same for all of it)
    if (pushedZone_ == zone && pushedStart_ == start) return;          // its film already shown here
    const float at = filmClock(run, zone);
    // After the transition (its closing then its opening), never over it; nothing when there is nearly nothing left to show.
    if (!live || !std::isfinite(at) || at < 0.0f || transition_.active()) return;
    pushedZone_ = zone;
    pushedStart_ = start;
    if (at >= f->seconds - 0.5f) return;
    auto story = film(f->film);
    if (!story) return;
    noteSeen(g, *f);
    FilmPlay play;
    play.keepBelow = true;  // the raid keeps stepping under it (its zone held by the simulation)
    play.locked = true;     // nothing skips it: the whole group waits the same steps
    play.startAt = at;
    const std::string id = f->film;
    play.clock = [life = std::move(life), runNow = std::move(runNow), zone, start, id]() -> float {
        if (life.expired()) return kNaN;
        const raid::RaidRun* r = runNow();
        if (!r) return kNaN;
        const raid::EntryFilm* h = r->entryHold(zone);
        if (!h || id != h->film || r->tick() - r->entryHoldElapsed(zone) != start) return kNaN;  // this hold is over
        return filmClock(*r, zone);
    };
    if (auto s = makeFilmPlay(g, story, std::move(play))) g.app.pushScene(std::move(s));
}

}  // namespace cosmic::arenaentry
