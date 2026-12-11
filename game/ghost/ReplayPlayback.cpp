#include "game/ghost/ReplayPlayback.h"

#include <algorithm>
#include <chrono>

#include "engine/core/Tasks.h"
#include "game/gameplay/InputFrame.h"

namespace cosmic {

namespace {
/// The last steps before a jump's target are also shown to the display update (particles,
/// animations: never the simulation), so the picture arrived at looks like a playback.
constexpr uint32_t kSettleSteps = 45;
constexpr double kHalfMs = 0.0005;
}  // namespace

ReplayPlayback::ReplayPlayback(WorldServices services, LevelData level, const ReplayData& replay, Setup setup)
    : ReplayPlayback(services, std::move(level), replay, std::move(setup), Options{}) {}

ReplayPlayback::ReplayPlayback(WorldServices services, LevelData level, const ReplayData& replay, Setup setup, Options options)
    : services_(services), level_(std::move(level)), replay_(replay), setup_(std::move(setup)), options_(options), shown_(!options.offstage) {
    chrono_.assign(static_cast<size_t>(replay_.inputs.size()) + 1, -1.0f);
    chrono_[0] = 0.0f;
    main_ = makeRun(!shown_);
    main_.world->silent = !shown_;  // the world shown plays its sounds (the copies never do)
    ++generation_;
}

ReplayPlayback::~ReplayPlayback() {
    stopping_.store(true);
    if (spareJob_.valid()) spareJob_.wait();  // they read this playback's level and replay
    if (mainJob_.valid()) mainJob_.wait();
    spares_.clear();
    main_.sim.reset();
    main_.world.reset();
}

void ReplayPlayback::show() {
    if (shown_) return;
    shown_ = true;
    main_.world->setOffstage(false);  // its music and ambience heard, its particles back
    main_.world->silent = seeking();
}

ReplayPlayback::Run ReplayPlayback::makeRun(bool offstage) const {
    // The same start as a run: the level loaded, its seed, then the replay's (ReplaySimulator).
    Run r;
    r.world = std::make_unique<GameWorld>(services_, WorldMode::Play);
    r.world->setTeamSize(replay_.teamSize());       // 2.62: a team replay (format 5)
    r.world->setKeysPerSlot(replay_.keysPerSlot);  // before the start powers are granted
    // 2.126: built off the main thread (or never shown): nothing heard, felt or shown, its music only noted.
    if (offstage) r.world->setOffstage(true);
    r.world->load(level_);
    r.world->seedGameplay(levelSeed(level_.id));
    r.world->silent = true;
    r.sim = std::make_unique<ReplaySimulator>(replay_, *r.world);
    // A run that started elsewhere (a section training): set up as it was, once seeded (the
    // simulator seeds the world again with the same seed: the run's own order).
    if (setup_) setup_(*r.world);
    return r;
}

uint32_t ReplayPlayback::tick() const { return main_.sim->tick(); }
uint32_t ReplayPlayback::totalTicks() const { return main_.sim->totalTicks(); }
bool ReplayPlayback::finished() const { return main_.sim->finished(); }
bool ReplayPlayback::desynced() const { return main_.sim->desynced(); }
uint32_t ReplayPlayback::desyncTick() const { return main_.sim->desyncTick(); }
size_t ReplayPlayback::checksPassed() const { return main_.sim->checksPassed(); }
const InputFrame* ReplayPlayback::currentInput() const { return main_.sim->currentInput(); }
float ReplayPlayback::runTime() const { return main_.world->timer().elapsed(); }

float ReplayPlayback::chronoAt(uint32_t tick) const {
    return tick <= known_ && tick < chrono_.size() ? chrono_[tick] : -1.0f;
}

void ReplayPlayback::note() {
    uint32_t t = main_.sim->tick();
    if (t < chrono_.size()) chrono_[t] = main_.world->timer().elapsed();
    known_ = std::max(known_, t);
}

bool ReplayPlayback::step() {
    bool ok = main_.sim->step();
    if (ok) note();
    return ok;
}

bool ReplayPlayback::takeMain() {
    if (!mainJob_.valid()) return true;
    if (mainJob_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
    std::optional<Run> loaded = task::take(mainJob_, "Rechargement du niveau d'un replay");
    if (!loaded || !*loaded) {
        // Failed (out of memory): the world shown stays where it is, the jump is given up.
        mode_ = Mode::None;
        return true;
    }
    main_ = std::move(*loaded);
    if (shown_) main_.world->setOffstage(false);
    main_.world->silent = true;  // advance() gives it its sounds back once there
    lastResume_ = 0;
    fromTick_ = 0;
    ++generation_;
    return true;
}

void ReplayPlayback::seekTick(uint32_t tick) {
    tick = std::min(tick, totalTicks());
    if (mainJob_.valid()) {
        // The level is being loaded again for a jump back: the new jump starts from it too.
        mode_ = Mode::Tick;
        targetTick_ = tick;
        fromTick_ = 0;
        aged_ = false;
        return;
    }
    if (tick < main_.sim->tick()) {
        // The past: from the nearest point de reprise at or before it, else from the start.
        int best = -1;
        for (size_t i = 0; i < spares_.size(); ++i)
            if (spares_[i].sim->tick() <= tick && !spares_[i].sim->desynced() &&
                (best < 0 || spares_[i].sim->tick() > spares_[static_cast<size_t>(best)].sim->tick()))
                best = static_cast<int>(i);
        if (best >= 0) {
            main_ = std::move(spares_[static_cast<size_t>(best)]);
            spares_.erase(spares_.begin() + best);
            if (shown_ && main_.world->offstage()) main_.world->setOffstage(false);  // a copy loaded out of sight, shown now
        } else if (options_.backgroundSpares) {
            // 2.126: loaded again by a thread of its own; the world shown stays until it is there (advance()).
            mainJob_ = COSMIC_ASYNC([this] { return makeRun(true); });
            mode_ = Mode::Tick;
            targetTick_ = tick;
            fromTick_ = 0;
            aged_ = false;
            return;
        } else {
            main_ = makeRun(!shown_);
        }
        lastResume_ = main_.sim->tick();
        ++generation_;
    }
    mode_ = Mode::Tick;
    targetTick_ = tick;
    fromTick_ = main_.sim->tick();
    aged_ = false;
}

void ReplayPlayback::seekTime(double seconds) {
    seconds = std::max(0.0, seconds);
    if (mainJob_.valid()) {
        // The level is being loaded again: from its start.
        mode_ = Mode::Time;
        targetTime_ = seconds;
        fromTick_ = 0;
        aged_ = false;
        if (known_ > 0 && static_cast<double>(chrono_[known_]) + kHalfMs >= seconds) {
            auto begin = chrono_.begin(), end = chrono_.begin() + static_cast<std::ptrdiff_t>(known_) + 1;
            seekTick(static_cast<uint32_t>(std::lower_bound(begin, end, static_cast<float>(seconds - kHalfMs)) - begin));
        }
        return;
    }
    // Already simulated once: the step is known, the jump is a plain step jump.
    // Half a millisecond of tolerance: a split given in ms lands on the step that made it.
    if (known_ > 0 && static_cast<double>(chrono_[known_]) + kHalfMs >= seconds) {
        auto begin = chrono_.begin(), end = chrono_.begin() + static_cast<std::ptrdiff_t>(known_) + 1;
        auto it = std::lower_bound(begin, end, static_cast<float>(seconds - kHalfMs));
        seekTick(static_cast<uint32_t>(it - begin));
        return;
    }
    // Beyond what was ever simulated: forward from here (every step known shows less).
    mode_ = Mode::Time;
    targetTime_ = seconds;
    fromTick_ = main_.sim->tick();
    aged_ = false;
}

bool ReplayPlayback::arrived() const {
    switch (mode_) {
        case Mode::None: return true;
        case Mode::Tick: return main_.sim->tick() >= targetTick_;
        case Mode::Time: return static_cast<double>(main_.world->timer().elapsed()) + kHalfMs >= targetTime_;
    }
    return true;
}

bool ReplayPlayback::nearTarget() const {
    if (mode_ == Mode::Tick) return main_.sim->tick() + kSettleSteps >= targetTick_;
    if (mode_ == Mode::Time) return static_cast<double>(main_.world->timer().elapsed()) + kSettleSteps * static_cast<double>(kSimDt) >= targetTime_;
    return true;
}

bool ReplayPlayback::advance(int budget) {
    if (mode_ == Mode::None) return true;
    if (!takeMain()) return false;  // the level still being loaded again (a jump back)
    bool done = false;
    while (!(done = arrived()) && budget-- > 0) {
        bool settle = nearTarget();
        if (settle && !aged_) {
            // What the fast-forward emitted was never shown: it goes.
            main_.world->particles().clear();
            aged_ = true;
        }
        main_.world->silent = true;
        bool ok = main_.sim->step();
        if (ok) note();
        if (ok && settle) main_.world->update(kSimDt);
        if (!ok) {
            done = true;
            break;
        }
    }
    if (done) {
        if (!aged_) main_.world->particles().clear();
        main_.world->silent = !shown_;
        mode_ = Mode::None;
    }
    return done;
}

void ReplayPlayback::finishSeek() {
    while (!advance(1 << 20)) {
    }
}

bool ReplayPlayback::advanceFor(double budgetMs) {
    const auto t0 = std::chrono::steady_clock::now();
    while (!advance(30))
        if (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() >= budgetMs) return false;
    return true;
}

float ReplayPlayback::seekProgress() const {
    if (mainJob_.valid()) return 0.0f;  // the level being loaded again
    if (mode_ == Mode::Tick) {
        uint32_t span = targetTick_ > fromTick_ ? targetTick_ - fromTick_ : 1u;
        uint32_t done = main_.sim->tick() > fromTick_ ? main_.sim->tick() - fromTick_ : 0u;
        return std::clamp(static_cast<float>(done) / static_cast<float>(span), 0.0f, 1.0f);
    }
    if (mode_ == Mode::Time) {
        float now = main_.world->timer().elapsed();
        float from = std::max(0.0f, chronoAt(fromTick_));
        double span = targetTime_ - from;
        return span <= 0.0 ? 1.0f : std::clamp(static_cast<float>((now - from) / span), 0.0f, 1.0f);
    }
    return 1.0f;
}

void ReplayPlayback::maintain(int budget) {
    if (mode_ != Mode::None || mainJob_.valid() || main_.sim->desynced()) return;
    const uint32_t now = main_.sim->tick();
    // Copies ahead of the step shown (after a jump back) are of no use any more.
    spares_.erase(std::remove_if(spares_.begin(), spares_.end(), [&](const Run& r) { return r.sim->tick() >= now || r.sim->desynced(); }),
                  spares_.end());
    if (now <= kLags[0]) return;  // near the start, the level loaded again is as quick
    if (options_.backgroundSpares) {
        // 2.126: loaded by a thread of its own, out of sight (the main thread never waits for a level's load).
        if (spareJob_.valid() && spareJob_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            // A copy that failed (out of memory): none this time, the jumps back load the level again.
            Run r = task::take(spareJob_, "Copie d'un replay pour les retours en arrière").value_or(Run{});
            if (r) spares_.push_back(std::move(r));
        }
        if (!spareJob_.valid() && spares_.size() < kLags.size()) {
            // Played there up to about the place it will take (the main thread then only adds what was played meanwhile).
            const uint32_t lag = kLags[std::min(spares_.size(), kLags.size() - 1)];
            const uint32_t target = now > lag ? now - lag : 0u;
            spareJob_ = COSMIC_ASYNC([this, target] {
                Run r = makeRun(true);
                while (r.sim->tick() < target && !stopping_.load())
                    if (!r.sim->step()) break;
                return r;
            });
        }
    } else if (spares_.size() < kLags.size()) {
        spares_.push_back(makeRun(!shown_));  // one load per call at most
    }
    // The nearest one goes to ~0.75 s behind, the next ones further (3 s, 12 s).
    std::sort(spares_.begin(), spares_.end(), [](const Run& a, const Run& b) { return a.sim->tick() > b.sim->tick(); });
    for (size_t i = 0; i < spares_.size() && budget > 0; ++i) {
        uint32_t target = now > kLags[i] ? now - kLags[i] : 0u;
        ReplaySimulator& s = *spares_[i].sim;
        while (s.tick() < target && budget-- > 0)
            if (!s.step()) break;
    }
}

std::vector<uint32_t> ReplayPlayback::resumePoints() const {
    std::vector<uint32_t> out;
    for (const Run& r : spares_) out.push_back(r.sim->tick());
    std::sort(out.begin(), out.end());
    return out;
}

}  // namespace cosmic
