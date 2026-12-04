#include "tools/tas/Assembly.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <thread>
#include <unordered_map>

#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/LevelZones.h"
#include "game/levels/LevelData.h"
#include "game/player/Player.h"
#include "tools/tas/Course.h"
#include "tools/tas/Rendezvous.h"
#include "tools/tas/Search.h"
#include "tools/tas/Sim.h"
#include "tools/tas/Transposition.h"

namespace cosmic::tas {

namespace {

using Clock = std::chrono::steady_clock;

int64_t ms(float s) { return static_cast<int64_t>(std::llround(static_cast<double>(s) * 1000.0)); }

constexpr int kAnyDeaths = 1 << 30;  // the category's rules as the records read them (a death is allowed in ANY%)
constexpr size_t kKeep = 3;          // per boundary: the earliest runs there, the fastest from there, the fastest section
constexpr size_t kMaxPool = 96;

uint64_t mix(uint64_t h, uint64_t v) { return (h ^ (v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2))) * 0xFF51AFD7ED558CCDull; }

}  // namespace

uint64_t assemblyInputsHash(const std::vector<InputFrame>& run) {
    uint64_t h = 1469598103934665603ull;
    for (const InputFrame& f : run)
        h = (h ^ (f.held + 0x9E37u * f.choice + 0x7Fu * f.flags + (static_cast<uint32_t>(static_cast<uint8_t>(f.moveX)) << 8) +
                  (static_cast<uint32_t>(static_cast<uint8_t>(f.moveY)) << 16))) *
            1099511628211ull;
    return mix(h, run.size());
}

struct Assembly::Entry {
    std::vector<InputFrame> frames;
    std::string source;
    uint64_t hash = 0;
    size_t hintSections = 0;
    float hintClock = 0.0f;
    bool studied = false;
    std::vector<size_t> ends;     // per section reached: the frame index just after its end (the exit's: a whole run)
    std::vector<float> at;        // the clock there
    std::vector<uint64_t> keys;   // per boundary (each section's end but the exit's): the frontier digest there
    float finish = -1.0f;         // its time when it finishes the category
    std::once_flag studyOnce, trackOnce;
    std::unique_ptr<RunStudy> run;            // a whole run's study (the raccords: where Nova was nearest)
    std::unique_ptr<RendezvousTrack> track;   // ... and its track (the rendez-vous)
    /// 2.115 (the joins inside a section): Nova after i frames (i = 0 .. the frames played), as a meeting compares her.
    struct Pt {
        float x = 0.0f, y = 0.0f, vx = 0.0f, vy = 0.0f, clock = 0.0f, energy = 0.0f;
        uint32_t world = 0;  // what the world did (Rendezvous.cpp worldKey: milestones, powers, an arena fought, its enemies left)
        uint8_t cls = 0;     // on the ground, her state's class
        int8_t jumps = 0;    // air jumps left
    };
    std::vector<Pt> trace;
    bool whole(size_t sections) const { return finish >= 0.0f && ends.size() == sections; }
    /// Its time over section s (0-based); negative: not reached.
    float section(size_t s) const {
        if (s >= at.size()) return -1.0f;
        return s == 0 ? at[0] : at[s] - at[s - 1];
    }
};

namespace {

using Entry = Assembly::Entry;

/// Frames [from, to) of a run of the pool.
struct Piece {
    const Entry* e = nullptr;
    size_t from = 0, to = 0;
};

/// The earliest way found to a boundary state: its time (the sections' times added up) and its pieces.
struct Prefix {
    float time = 0.0f;
    std::vector<Piece> pieces;
    uint64_t key = 0;
    uint64_t signature() const {
        uint64_t h = 0xA0761D6478BD642Full;
        for (const Piece& p : pieces) h = mix(mix(mix(h, p.e->hash), p.from), p.to);
        return h;
    }
};

std::vector<InputFrame> inputsOf(const std::vector<Piece>& pieces) {
    std::vector<InputFrame> out;
    uint32_t held = 0;
    for (const Piece& p : pieces)
        for (size_t i = p.from; i < p.to && i < p.e->frames.size(); ++i) {
            InputFrame f = p.e->frames[i];
            if (i == p.from && !out.empty()) {
                // The seam: the presses and releases of the first frame from the keys held before it.
                f.pressed = f.held & ~held;
                f.released = held & ~f.held;
            }
            out.push_back(f);
            held = f.held;
        }
    return out;
}

void appendPiece(std::vector<Piece>& pieces, const Entry* e, size_t from, size_t to) {
    if (!pieces.empty() && pieces.back().e == e && pieces.back().to == from) pieces.back().to = to;
    else pieces.push_back({e, from, to});
}

/// One join to try: a prefix (its pieces, its end at boundary b), then a whole run's suffix from b.
struct Join {
    Prefix prefix;
    const Entry* suffix = nullptr;
    size_t b = 0;            // the boundary (0-based: the end of section b)
    float predicted = 0.0f;  // the prefix's time + the suffix's time from b
    bool exact = false;      // equal frontier digests
    uint64_t id = 0;
};

}  // namespace

Assembly::Assembly(const ContentDatabase& content, const LevelData& level, RunCategory category)
    : content_(content), level_(level), category_(category), course_(std::make_unique<Course>(level, content, category)) {
    sections_ = static_cast<int>(course_->sectionEnds().size());
    stats_.sections = sections_;
    // The zone each boundary's checkpoint opens: the zones before it are behind (never Nova's place, which may still be
    // a few pixels on the leg before when the checkpoint counts as passed).
    LevelZones zones;
    zones.build(level);
    for (size_t s = 0; s + 1 < course_->sectionEnds().size(); ++s) {
        const Waypoint& wp = course_->waypoints()[static_cast<size_t>(course_->sectionEnds()[s])];
        int z = -1;
        for (const LevelObject& o : level.objects)
            if (o.id == wp.objectId) z = zones.count() > 0 ? zones.zoneOf(o.rect.bottomCenter()) : -1;
        zoneFrom_.push_back(z);
    }
}

uint64_t Assembly::boundaryKey(const GameWorld& w, uint32_t held, size_t boundary) const {
    return frontierStateDigest(w, held, boundary < zoneFrom_.size() ? zoneFrom_[boundary] : -1);
}

Assembly::~Assembly() = default;

Sim& Assembly::simFor(size_t t) {
    while (sims_.size() <= t) sims_.push_back(std::make_unique<Sim>(content_, level_, *course_, category_));
    return *sims_[t];
}

bool Assembly::add(const std::vector<InputFrame>& inputs, const std::string& source, size_t sections, float clock) {
    if (inputs.empty() || sections_ <= 0) return false;
    const uint64_t h = assemblyInputsHash(inputs);
    std::lock_guard<std::mutex> l(m_);
    if (known_.count(h)) return false;
    if (sections > 0 && sections < static_cast<size_t>(sections_) && clock > 0.0f) {
        // A partial run: only when it is among the earliest few at its last boundary.
        size_t earlier = 0;
        for (const auto& e : entries_)
            if (e->studied && e->at.size() >= sections && e->at[sections - 1] <= clock) ++earlier;
        if (earlier >= kKeep) return false;
    }
    known_.insert(h);
    auto e = std::make_shared<Entry>();
    e->frames = inputs;
    e->source = source;
    e->hash = h;
    e->hintSections = sections;
    e->hintClock = clock;
    entries_.push_back(std::move(e));
    return true;
}

size_t Assembly::pending() const {
    std::lock_guard<std::mutex> l(m_);
    size_t n = 0;
    for (const auto& e : entries_) n += e->studied ? 0 : 1;
    return n;
}

size_t Assembly::size() const {
    std::lock_guard<std::mutex> l(m_);
    return entries_.size();
}

AssemblyStats Assembly::stats() const {
    std::lock_guard<std::mutex> l(m_);
    return stats_;
}

namespace {

/// Nova inside a solid now (a physics bug a search can find: docs/TAS.md « Jamais à travers un mur »; Sim::clipAt).
bool clipping(const GameWorld& w) {
    const Player& p = w.player();
    if (!p.alive() || p.state() == PlayerState::Hidden) return false;
    return w.physics().firstSolid(p.box.expanded(-0.05f), p.moveOptions()) != nullptr;
}

/// `e` played from the load in `sim`: where it ends each section, the clock and its frontier digest there. A run that goes
/// through a solid keeps only its sections before (never written, never assembled).
/// 2.115: what differs between two states at a boundary (the log of the search from an early way: why a suffix does not
/// play from there) — Nova's place, speed and energy, and each zone's clock (the steps since it woke: what its moving
/// elements do) from the zone the checkpoint opens on.
struct Look {
    Vec2 feet, vel;
    float energy = 0.0f;
    int health = 0;
    std::vector<int> zoneSteps;  // per zone: the steps since it woke (-1: asleep)
};
Look lookAt(const GameWorld& w) {
    Look l;
    const Player& p = w.player();
    l.feet = p.feet(), l.vel = p.vel, l.energy = p.energy, l.health = p.health;
    if (w.ownStreams())
        for (const LevelZones::Zone& z : w.zones().zones) l.zoneSteps.push_back(z.awake ? static_cast<int>(std::lround(static_cast<double>(w.time() - z.wokeAt) * 120.0)) : -1);
    return l;
}
std::string lookDiff(const Look& a, const Look& ref, int zoneFrom) {
    char b[200];
    std::snprintf(b, sizeof b, "Nova à %.0f px et %.0f px/s de son état dans la meilleure course, énergie %+.0f", static_cast<double>((a.feet - ref.feet).length()),
                  static_cast<double>((a.vel - ref.vel).length()), static_cast<double>(a.energy - ref.energy));
    std::string out = b;
    if (a.health != ref.health) out += ", vie " + std::to_string(a.health - ref.health);
    std::string zones;
    for (size_t k = static_cast<size_t>(std::max(0, zoneFrom)); k < a.zoneSteps.size() && k < ref.zoneSteps.size(); ++k) {
        if (a.zoneSteps[k] == ref.zoneSteps[k]) continue;
        if (a.zoneSteps[k] < 0 || ref.zoneSteps[k] < 0) std::snprintf(b, sizeof b, "%szone %zu %s", zones.empty() ? "" : ", ", k, a.zoneSteps[k] < 0 ? "pas encore éveillée" : "déjà éveillée");
        else std::snprintf(b, sizeof b, "%szone %zu %+d image(s)", zones.empty() ? "" : ", ", k, a.zoneSteps[k] - ref.zoneSteps[k]);
        zones += b;
    }
    out += zones.empty() ? std::string(" ; horloges des zones égales") : " ; horloges : " + zones;
    return out;
}

/// The class of Nova's state a meeting compares (Rendezvous.cpp's).
uint8_t stateClass(PlayerState s) {
    switch (s) {
        case PlayerState::Idle:
        case PlayerState::Run: return 0;
        case PlayerState::Slide: return 1;
        case PlayerState::Crouch: return 2;
        case PlayerState::Jump:
        case PlayerState::Fall: return 3;
        case PlayerState::WallSlide: return 4;
        case PlayerState::Dash: return 5;
        default: return static_cast<uint8_t>(10 + static_cast<int>(s));
    }
}

Entry::Pt pointOf(const GameWorld& w, const Progress& pr) {
    const Player& p = w.player();
    Entry::Pt t;
    t.x = p.feet().x, t.y = p.feet().y, t.vx = p.vel.x, t.vy = p.vel.y;
    t.clock = w.timer().elapsed();
    t.energy = p.energy;
    uint64_t h = 1469598103934665603ull;
    for (uint64_t v : {static_cast<uint64_t>(pr.milestones), pr.powerSet, static_cast<uint64_t>(pr.fighting ? 1 : 0), static_cast<uint64_t>(pr.enemiesLeft)})
        h = (h ^ v) * 1099511628211ull;
    t.world = static_cast<uint32_t>(h ^ (h >> 32));
    t.cls = static_cast<uint8_t>((p.grounded() ? 1 : 0) | (stateClass(p.state()) << 1));
    t.jumps = static_cast<int8_t>(p.airJumpsLeft());
    return t;
}

void playEntry(Sim& sim, const Course& course, const std::vector<int>& zoneFrom, Entry& e) {
    sim.arena().restore(sim.origin());
    const std::vector<int>& ends = course.sectionEnds();
    int wp = 0;
    e.trace.clear();
    e.trace.reserve(e.frames.size() + 1);
    e.trace.push_back(pointOf(sim.world(), sim.measure(0)));
    for (size_t i = 0; i < e.frames.size(); ++i) {
        sim.arena().step(e.frames[i]);
        if (sim.broken(kAnyDeaths) || clipping(sim.world())) break;
        const Progress pr = sim.measure(wp);
        wp = pr.waypoint;
        e.trace.push_back(pointOf(sim.world(), pr));
        while (e.ends.size() < ends.size() && pr.waypoint > ends[e.ends.size()]) {
            const size_t s = e.ends.size();
            e.ends.push_back(i + 1);
            e.at.push_back(sim.world().timer().elapsed());
            if (s + 1 < ends.size()) {
                const GameWorld& w = sim.world();
                e.keys.push_back(frontierStateDigest(w, e.frames[i].held, s < zoneFrom.size() ? zoneFrom[s] : -1));
            }
        }
        bool refused = false;
        if (sim.atExit(&refused)) {
            if (e.ends.size() == ends.size()) e.finish = sim.world().timer().elapsed();
            break;
        }
        const WorldState st = sim.world().state();
        if (refused || st == WorldState::Outro || st == WorldState::Completed) break;
    }
    // (a whole run's last end is the exit's: no boundary there)
    if (e.finish < 0.0f && e.ends.size() == ends.size()) {
        e.ends.pop_back();
        e.at.pop_back();
    }
    sim.arena().restore(sim.origin());
}

}  // namespace

void Assembly::study(const AssemblyOptions& o, const std::function<bool()>& stop) {
    std::vector<std::shared_ptr<Entry>> todo;
    {
        std::lock_guard<std::mutex> l(m_);
        for (const auto& e : entries_)
            if (!e->studied) todo.push_back(e);
    }
    if (todo.empty()) return;
    // The whole runs first, then the partial ones furthest along.
    std::stable_sort(todo.begin(), todo.end(), [](const auto& a, const auto& b) { return a->hintSections > b->hintSections; });
    const auto until = Clock::now() + std::chrono::milliseconds(static_cast<int64_t>(o.budgetSeconds * 1000.0));
    std::atomic<size_t> next{0};
    auto work = [&](size_t t) {
        Sim& sim = *sims_[t];
        for (size_t k = next++; k < todo.size(); k = next++) {
            if ((stop && stop()) || Clock::now() >= until) return;
            playEntry(sim, *course_, zoneFrom_, *todo[k]);
            std::lock_guard<std::mutex> l(m_);
            todo[k]->studied = true;
        }
    };
    const size_t T = static_cast<size_t>(std::max(1, o.threads));
    for (size_t t = 0; t < T; ++t) simFor(t);
    std::vector<std::thread> pool;
    for (size_t t = 1; t < T; ++t) pool.emplace_back(work, t);
    work(0);
    for (auto& t : pool) t.join();
}

void Assembly::prune() {
    std::lock_guard<std::mutex> l(m_);
    const size_t S = static_cast<size_t>(sections_);
    std::vector<char> keep(entries_.size(), 0);
    std::vector<size_t> idx;
    auto top = [&](auto value) {
        // (the kKeep best by `value`, negative: not a candidate)
        idx.clear();
        for (size_t i = 0; i < entries_.size(); ++i)
            if (entries_[i]->studied && value(*entries_[i]) >= 0.0f) idx.push_back(i);
        std::stable_sort(idx.begin(), idx.end(), [&](size_t a, size_t b) { return value(*entries_[a]) < value(*entries_[b]); });
        for (size_t k = 0; k < idx.size() && k < kKeep; ++k) keep[idx[k]] = 1;
    };
    for (size_t s = 0; s < S; ++s) {
        top([&](const Entry& e) { return s < e.at.size() ? e.at[s] : -1.0f; });                                   // the earliest there
        top([&](const Entry& e) { return e.section(s); });                                                          // the fastest section
        top([&](const Entry& e) { return e.whole(S) && s < e.at.size() ? e.finish - (s == 0 ? 0.0f : e.at[s - 1]) : -1.0f; });  // the fastest from its start
    }
    top([&](const Entry& e) { return e.whole(S) ? e.finish : -1.0f; });
    std::vector<std::shared_ptr<Entry>> kept;
    for (size_t i = 0; i < entries_.size(); ++i)
        if (!entries_[i]->studied || (keep[i] && !entries_[i]->ends.empty())) kept.push_back(entries_[i]);
    if (kept.size() > kMaxPool) kept.resize(kMaxPool);
    entries_ = std::move(kept);
}

void Assembly::computeStats() {
    std::lock_guard<std::mutex> l(m_);
    AssemblyStats& st = stats_;
    const size_t S = static_cast<size_t>(sections_);
    st.pool = 0;
    st.whole = 0;
    st.sections = sections_;
    st.sectionBestMs.assign(S, 0);
    st.sectionSource.assign(S, std::string());
    st.bestWholeMs = 0;
    std::map<std::pair<size_t, uint64_t>, std::pair<float, float>> states;  // (boundary, key) -> earliest, latest
    for (const auto& e : entries_) {
        if (!e->studied || e->ends.empty()) continue;
        ++st.pool;
        if (e->whole(S)) {
            ++st.whole;
            if (st.bestWholeMs == 0 || ms(e->finish) < st.bestWholeMs) st.bestWholeMs = ms(e->finish);
        }
        for (size_t s = 0; s < S && s < e->at.size(); ++s) {
            const int64_t t = ms(e->section(s));
            if (t > 0 && (st.sectionBestMs[s] == 0 || t < st.sectionBestMs[s])) st.sectionBestMs[s] = t, st.sectionSource[s] = e->source;
        }
        for (size_t b = 0; b < e->keys.size(); ++b) {
            auto [it, fresh] = states.try_emplace({b, e->keys[b]}, std::make_pair(e->at[b], e->at[b]));
            if (!fresh) it->second.first = std::min(it->second.first, e->at[b]), it->second.second = std::max(it->second.second, e->at[b]);
        }
    }
    st.sumOfBestMs = 0;
    for (int64_t t : st.sectionBestMs) {
        if (t <= 0) {
            st.sumOfBestMs = 0;
            break;
        }
        st.sumOfBestMs += t;
    }
    st.sharedStates = 0;
    for (const auto& [k, v] : states) st.sharedStates += v.second - v.first > 0.5f / 120.0f ? 1 : 0;
}

void Assembly::refresh(const AssemblyOptions& o, const std::function<bool()>& stop) {
    std::lock_guard<std::mutex> call(call_);
    study(o, stop);
    prune();
    computeStats();
}

std::vector<AssembledRun> Assembly::assemble(float beat, const AssemblyOptions& o, const std::function<bool()>& stop) {
    std::lock_guard<std::mutex> call(call_);
    const auto began = Clock::now();
    const auto until = began + std::chrono::milliseconds(static_cast<int64_t>(o.budgetSeconds * 1000.0));
    auto over = [&] { return (stop && stop()) || Clock::now() >= until; };
    study(o, stop);
    prune();
    computeStats();
    std::vector<AssembledRun> out;
    const size_t S = static_cast<size_t>(sections_);
    if (S < 2 || over()) return out;
    std::vector<std::shared_ptr<Entry>> pool;
    {
        std::lock_guard<std::mutex> l(m_);
        ++stats_.calls;
        for (const auto& e : entries_)
            if (e->studied && !e->ends.empty()) pool.push_back(e);
    }

    // The dynamic programming over the sections: for each boundary state (its frontier digest), the earliest way there
    // — a run's own prefix, or a chain of sections of several runs that meet in the same states.
    std::vector<std::unordered_map<uint64_t, Prefix>> best(S - 1);
    for (size_t b = 0; b + 1 < S; ++b)
        for (const auto& e : pool) {
            if (b >= e->keys.size()) continue;
            Prefix p;
            p.key = e->keys[b];
            if (b == 0) {
                p.time = e->at[0];
                appendPiece(p.pieces, e.get(), 0, e->ends[0]);
            } else {
                const auto it = best[b - 1].find(e->keys[b - 1]);
                if (it == best[b - 1].end()) continue;  // (cannot happen: its own prefix is there)
                p = it->second;
                p.key = e->keys[b];
                p.time += e->section(b);
                appendPiece(p.pieces, e.get(), e->ends[b - 1], e->ends[b]);
            }
            auto [it, fresh] = best[b].try_emplace(p.key, p);
            if (!fresh && p.time < it->second.time) it->second = std::move(p);
        }

    // 2.115 (docs/TAS.md « La recherche depuis une avance »): the ways to a boundary EARLIER than the pool's fastest whole
    // run there, in another state — its suffix does not play from them (an equal join would have) — to search from their
    // exact end, after the joins. When there are some, the joins (at a checkpoint, inside a section) get the first part of
    // the call's budget only (AssemblyOptions::researchShare is kept for the searches).
    const Entry* ref = nullptr;
    for (const auto& e : pool)
        if (e->whole(S) && (!ref || e->finish < ref->finish)) ref = e.get();
    struct Way {
        const Prefix* p = nullptr;
        size_t b = 0;
        float lead = 0.0f;
        uint64_t id = 0;
    };
    std::vector<Way> ways;
    if (o.research && ref && o.budgetSeconds + 1e-9 >= o.researchMinBudget) {
        std::lock_guard<std::mutex> l(m_);
        for (size_t b = 0; b + 1 < S && b < ref->keys.size(); ++b)
            for (const auto& [k, p] : best[b]) {
                const float lead = ref->at[b] - p.time;
                if (k == ref->keys[b] || lead < o.researchLead) continue;
                const uint64_t id = mix(mix(p.signature(), b), ref->hash);
                if (!researched_.count(id)) ways.push_back({&p, b, lead, id});
            }
        std::stable_sort(ways.begin(), ways.end(), [](const Way& a, const Way& c) { return a.lead > c.lead; });
    }
    const auto joinsUntil =
        ways.empty() ? until : began + std::chrono::milliseconds(static_cast<int64_t>(o.budgetSeconds * 1000.0 * std::clamp(1.0 - o.researchShare, 0.0, 1.0)));
    auto overJoins = [&] { return over() || Clock::now() >= joinsUntil; };

    // The joins: a boundary state's earliest way, then a whole run's suffix from there (its own time from there). Equal
    // states: the run is exactly the sum (« exact »); otherwise a raccord, its time measured.
    std::vector<Join> joins;
    const float target = beat - o.minGain;
    for (size_t b = 0; b + 1 < S; ++b) {
        std::vector<const Prefix*> nodes;
        for (const auto& [k, p] : best[b]) nodes.push_back(&p);
        std::stable_sort(nodes.begin(), nodes.end(), [](const Prefix* a, const Prefix* c) { return a->time < c->time; });
        if (nodes.size() > 8) nodes.resize(8);
        for (const Prefix* p : nodes)
            for (const auto& e : pool) {
                if (!e->whole(S) || b >= e->keys.size()) continue;
                // (the run itself, or its own prefix: nothing new)
                if (p->pieces.size() == 1 && p->pieces.front().e == e.get()) continue;
                Join j;
                j.prefix = *p;
                j.suffix = e.get();
                j.b = b;
                j.exact = e->keys[b] == p->key;
                j.predicted = p->time + (e->finish - e->at[b]);
                if (!(j.predicted < target)) continue;
                j.id = mix(mix(p->signature(), e->hash), b);
                if (j.exact) {
                    // (equal states: the run is known before it is played — joins at other boundaries that give the same inputs, once)
                    std::vector<Piece> pieces = p->pieces;
                    appendPiece(pieces, e.get(), e->ends[b], e->frames.size());
                    j.id = assemblyInputsHash(inputsOf(pieces));
                }
                joins.push_back(std::move(j));
            }
    }
    std::stable_sort(joins.begin(), joins.end(), [](const Join& a, const Join& b) {
        return a.exact != b.exact ? a.exact : a.predicted < b.predicted;
    });
    std::vector<Join> chosen;
    {
        std::lock_guard<std::mutex> l(m_);
        std::unordered_set<uint64_t> seen;
        for (Join& j : joins) {
            if (static_cast<int>(chosen.size()) >= o.maxTries) break;
            if (tried_.count(j.id) || !seen.insert(j.id).second) continue;
            chosen.push_back(std::move(j));
        }
    }

    // Each join played (on every thread): the prefix from the load, then the suffix's inputs.
    std::mutex om;
    std::atomic<size_t> next{0};
    std::atomic<int> exactTried{0}, exactOk{0}, raccordTried{0}, raccordOk{0}, repairTried{0}, repairOk{0};
    const int64_t beatMs = ms(beat);
    // `run` played from the load: its own time (never the sum of its sections), the frames to the exit; negative: it does
    // not finish sooner than the run to beat, or Nova goes through a solid.
    auto fromLoad = [&](Sim& sim, std::vector<InputFrame>& run) {
        size_t played = 0;
        const float c = sim.playToExit(sim.origin(), run, 0, beat, &played, Sim::kSame);
        if (c < 0.0f || ms(c) >= beatMs) return -1.0f;
        run.resize(played);
        // (never through a solid: a join can put Nova where her own run never was)
        if (sim.clipAt(run) >= 0.0f) return -1.0f;
        return c;
    };
    auto work = [&](size_t t) {
        Sim& sim = *sims_[t];
        auto at = sim.take();
        uint64_t atSig = 0;
        auto measured = [&](std::vector<InputFrame>& run) {
            atSig = 0;
            return fromLoad(sim, run);
        };
        for (size_t k = next++; k < chosen.size(); k = next++) {
            if (overJoins()) break;
            const Join& j = chosen[k];
            {
                std::lock_guard<std::mutex> l(m_);
                tried_.insert(j.id);
            }
            Entry& B = *const_cast<Entry*>(j.suffix);
            const std::vector<InputFrame> prefix = inputsOf(j.prefix.pieces);
            if (prefix.empty()) continue;
            const uint32_t held = prefix.back().held;
            std::vector<InputFrame> run;
            std::string how;
            float clock = -1.0f;
            if (j.exact) {
                // Equal states: the prefix, then the suffix exactly as it was played.
                ++exactTried;
                std::vector<Piece> pieces = j.prefix.pieces;
                appendPiece(pieces, j.suffix, B.ends[j.b], B.frames.size());
                run = inputsOf(pieces);
                clock = measured(run);
                if (clock >= 0.0f) how = "exact", ++exactOk;
                else run.clear();  // (what the digest does not see: then as a raccord)
            }
            if (run.empty()) {
                // A raccord: the suffix's inputs from the prefix's end, taken up at its boundary frame (± a few frames, then
                // where Nova was nearest to her state there); the fastest that finishes sooner.
                ++raccordTried;
                std::call_once(B.studyOnce, [&] { B.run = std::make_unique<RunStudy>(sim.study(B.frames)); });
                if (!B.run || !B.run->finishes()) continue;
                if (atSig != j.prefix.signature()) {
                    sim.arena().restore(sim.origin());
                    for (const InputFrame& f : prefix) sim.arena().step(f);
                    sim.arena().save(*at);
                    atSig = j.prefix.signature();
                }
                const size_t center = B.ends[j.b];
                std::vector<size_t> starts;
                for (int d = 0; d <= o.realign; ++d)
                    for (const int x : {static_cast<int>(center) + d, static_cast<int>(center) - d})
                        if (x >= 0 && static_cast<size_t>(x) < B.run->exitAt && std::find(starts.begin(), starts.end(), static_cast<size_t>(x)) == starts.end())
                            starts.push_back(static_cast<size_t>(x));
                {
                    sim.arena().restore(*at);
                    const Player& p = sim.world().player();
                    for (size_t x : B.run->nearest(p.feet(), p.vel, center, 120, 2))
                        if (std::find(starts.begin(), starts.end(), x) == starts.end()) starts.push_back(x);
                }
                float fastest = -1.0f;
                size_t from = 0, length = 0;
                for (size_t s0 : starts) {
                    size_t played = 0;
                    const float c = sim.playToExit(*at, B.frames, s0, fastest >= 0.0f ? fastest : beat, &played, held);
                    if (c >= 0.0f && ms(c) < beatMs && (fastest < 0.0f || c < fastest)) fastest = c, from = s0, length = played;
                }
                if (fastest >= 0.0f) {
                    run = prefix;
                    std::vector<InputFrame> tail(B.frames.begin() + static_cast<std::ptrdiff_t>(from), B.frames.begin() + static_cast<std::ptrdiff_t>(from + length));
                    tail.front().pressed = tail.front().held & ~held;
                    tail.front().released = held & ~tail.front().held;
                    run.insert(run.end(), tail.begin(), tail.end());
                    clock = measured(run);
                    if (clock >= 0.0f) how = "raccord", ++raccordOk;
                    else run.clear();
                }
                if (run.empty() && o.repair && !overJoins()) {
                    // It leaves the suffix's path: a short rendez-vous toward the suffix's run, then its rest.
                    ++repairTried;
                    std::call_once(B.trackOnce, [&] { B.track = std::make_unique<RendezvousTrack>(rendezvousTrack(sim, *B.run)); });
                    RendezvousOptions ro;
                    ro.horizon = o.repairHorizon;
                    ro.beam = 12;
                    ro.moves = 8;
                    ro.window = 3.0f;
                    ro.splices = 3;
                    ro.settle = 2;
                    ro.phase = false;
                    ro.table = true;
                    ro.seed = o.seed * 7919u + j.id;
                    const RendezvousResult r = rendezvous(sim, *B.run, *B.track, prefix, ro, overJoins);
                    atSig = 0;  // (the rendez-vous used the world)
                    if (r.finished && ms(r.finish) < beatMs) {
                        run = r.run;
                        clock = measured(run);
                        if (clock >= 0.0f) how = "rendezvous", ++repairOk;
                        else run.clear();
                    }
                }
                if (run.empty()) {
                    if (o.searchLog) {
                        // (2.115, the detailed log: what differs at the boundary between the prefix's end and the suffix there)
                        sim.arena().restore(sim.origin());
                        for (const InputFrame& f : prefix) sim.arena().step(f);
                        const Look a = lookAt(sim.world());
                        sim.arena().restore(sim.origin());
                        for (size_t i = 0; i < B.ends[j.b] && i < B.frames.size(); ++i) sim.arena().step(B.frames[i]);
                        const Look there = lookAt(sim.world());
                        atSig = 0;
                        char line[200];
                        std::snprintf(line, sizeof line, "raccord sans course après la section %zu (%s + %s, prévu %.3f s) : ", j.b + 1, j.prefix.pieces.back().e->source.c_str(),
                                      B.source.c_str(), static_cast<double>(j.predicted));
                        o.searchLog(line + lookDiff(a, there, j.b < zoneFrom_.size() ? zoneFrom_[j.b] : -1));
                    }
                    continue;
                }
            }
            AssembledRun a;
            a.inputs = std::move(run);
            a.clock = clock;
            a.predicted = j.predicted;
            a.how = how;
            // Where it changes runs (after which section), and the runs it is made of.
            for (size_t i = 0; i < j.prefix.pieces.size(); ++i) {
                const Piece& p = j.prefix.pieces[i];
                a.sources.push_back(p.e->source);
                if (i > 0)
                    for (size_t s = 0; s < p.e->ends.size(); ++s)
                        if (p.e->ends[s] == p.from) a.joins.push_back(static_cast<int>(s) + 1);
            }
            if (j.prefix.pieces.back().e != j.suffix) {
                a.joins.push_back(static_cast<int>(j.b) + 1);
                a.sources.push_back(j.suffix->source);
            }
            std::lock_guard<std::mutex> l(om);
            out.push_back(std::move(a));
        }
        sim.give(std::move(at));
        sim.arena().restore(sim.origin());
    };
    if (!chosen.empty()) {
        const size_t T = static_cast<size_t>(std::max(1, std::min<int>(o.threads, static_cast<int>(chosen.size()))));
        for (size_t t = 0; t < T; ++t) simFor(t);
        std::vector<std::thread> threads;
        for (size_t t = 1; t < T; ++t) threads.emplace_back(work, t);
        work(0);
        for (auto& t : threads) t.join();
    }

    // 2.115 (docs/TAS.md « Les jointures en cours de section »): a run of the pool AHEAD of one of the fastest whole runs
    // where Nova is in nearly the state she has there in that run, then its rest.
    int midFound = 0;
    std::atomic<int> midTried{0}, midOk{0};
    if (o.midJoins && !overJoins()) {
        struct Mid {
            const Entry* P = nullptr;
            const Prefix* chain = nullptr;  // the earliest way to P's state at its boundary `b` (none: P from the load)
            size_t b = 0;
            size_t i = 0;                   // P's frames to i
            const Entry* R = nullptr;
            size_t j = 0;                   // R's frames from j
            float time = 0.0f;              // the prefix's time at i
            float predicted = 0.0f;
            uint64_t id = 0;
        };
        std::vector<Mid> mids;
        std::vector<const Entry*> suffixes;
        for (const auto& e : pool)
            if (e->whole(S) && e->trace.size() > 2) suffixes.push_back(e.get());
        std::stable_sort(suffixes.begin(), suffixes.end(), [](const Entry* a, const Entry* c) { return a->finish < c->finish; });
        if (suffixes.size() > static_cast<size_t>(std::max(0, o.midSuffixes))) suffixes.resize(static_cast<size_t>(std::max(0, o.midSuffixes)));
        constexpr float kCell = 8.0f;
        auto cellOf = [&](float x, float y) {
            return (static_cast<uint64_t>(static_cast<uint32_t>(static_cast<int32_t>(std::floor(x / kCell)))) << 32) |
                   static_cast<uint32_t>(static_cast<int32_t>(std::floor(y / kCell)));
        };
        const int reach = static_cast<int>(std::ceil(o.midPos / kCell));
        for (const Entry* R : suffixes) {
            // R's frames by place.
            std::unordered_map<uint64_t, std::vector<uint32_t>> grid;
            const size_t rEnd = std::min(R->trace.size() - 1, R->frames.size());
            for (size_t j = 1; j < rEnd; ++j) grid[cellOf(R->trace[j].x, R->trace[j].y)].push_back(static_cast<uint32_t>(j));
            for (const auto& Pp : pool) {
                const Entry* P = Pp.get();
                if (P == R || P->trace.size() < 2) continue;
                // From where P's inputs leave R's (before, the same frames: no gain).
                size_t i0 = 0;
                while (i0 < P->frames.size() && i0 < R->frames.size() && P->frames[i0].held == R->frames[i0].held && P->frames[i0].moveX == R->frames[i0].moveX &&
                       P->frames[i0].moveY == R->frames[i0].moveY && P->frames[i0].choice == R->frames[i0].choice)
                    ++i0;
                // The earliest way to P's state at each of its boundaries (the dynamic programming's).
                std::vector<const Prefix*> chainAt(P->keys.size(), nullptr);
                for (size_t b = 0; b < P->keys.size() && b < best.size(); ++b) {
                    const auto it = best[b].find(P->keys[b]);
                    if (it != best[b].end() && it->second.time + 1e-4f < P->at[b]) chainAt[b] = &it->second;
                }
                std::vector<Mid> here;
                size_t b = 0;  // P's boundaries passed (frames before i)
                bool passed = false;
                for (size_t i = std::max<size_t>(1, i0 + 1); i < P->trace.size(); ++i) {
                    while (b < P->keys.size() && P->ends[b] <= i) passed = true, ++b;
                    const Entry::Pt& a = P->trace[i];
                    const size_t lb = passed ? b - 1 : 0;
                    const Prefix* chain = passed ? chainAt[lb] : nullptr;
                    const float time = chain ? chain->time + (a.clock - P->at[lb]) : a.clock;
                    if (time >= R->finish) break;
                    const auto [cx, cy] = std::make_pair(static_cast<int32_t>(std::floor(a.x / kCell)), static_cast<int32_t>(std::floor(a.y / kCell)));
                    for (int dx = -reach; dx <= reach; ++dx)
                        for (int dy = -reach; dy <= reach; ++dy) {
                            const auto it = grid.find((static_cast<uint64_t>(static_cast<uint32_t>(cx + dx)) << 32) | static_cast<uint32_t>(cy + dy));
                            if (it == grid.end()) continue;
                            for (uint32_t j : it->second) {
                                const Entry::Pt& r = R->trace[j];
                                if (r.clock - time < o.minGain || std::abs(r.x - a.x) > o.midPos || std::abs(r.y - a.y) > o.midPos) continue;
                                if (r.cls != a.cls || r.jumps != a.jumps || r.world != a.world || a.energy + 1e-3f < r.energy) continue;
                                if (std::abs(r.vx - a.vx) > o.midVelX || std::abs(r.vy - a.vy) > o.midVelY) continue;
                                const float predicted = time + (R->finish - r.clock);
                                if (!(predicted < target)) continue;
                                Mid m;
                                m.P = P, m.chain = chain, m.b = lb, m.i = i, m.R = R, m.j = j, m.time = time, m.predicted = predicted;
                                // (one per stretch of P: the best of frames closer than a quarter of a second)
                                if (!here.empty() && i < here.back().i + 30) {
                                    if (predicted < here.back().predicted) here.back() = m;
                                } else {
                                    here.push_back(m);
                                }
                            }
                        }
                }
                std::stable_sort(here.begin(), here.end(), [](const Mid& x, const Mid& y) { return x.predicted < y.predicted; });
                if (here.size() > 3) here.resize(3);
                for (Mid& m : here) {
                    m.id = mix(mix(mix(mix(m.chain ? m.chain->signature() : 0x5EEDull, P->hash), m.i), R->hash), m.j);
                    mids.push_back(m);
                }
            }
        }
        std::stable_sort(mids.begin(), mids.end(), [](const Mid& x, const Mid& y) { return x.predicted < y.predicted; });
        midFound = static_cast<int>(mids.size());
        std::vector<Mid> picked;
        {
            std::lock_guard<std::mutex> l(m_);
            for (const Mid& m : mids) {
                if (static_cast<int>(picked.size()) >= o.midMax) break;
                if (tried_.insert(m.id).second) picked.push_back(m);
            }
        }
        std::atomic<size_t> nextMid{0};
        auto midWork = [&](size_t t) {
            Sim& sim = *sims_[t];
            auto at = sim.take();
            for (size_t k = nextMid++; k < picked.size(); k = nextMid++) {
                if (overJoins()) break;
                const Mid& m = picked[k];
                ++midTried;
                std::vector<Piece> pieces;
                if (m.chain) {
                    pieces = m.chain->pieces;
                    appendPiece(pieces, m.P, m.P->ends[m.b], m.i);
                } else {
                    appendPiece(pieces, m.P, 0, m.i);
                }
                const std::vector<InputFrame> prefix = inputsOf(pieces);
                if (prefix.empty()) continue;
                const uint32_t held = prefix.back().held;
                sim.arena().restore(sim.origin());
                for (const InputFrame& f : prefix) sim.arena().step(f);
                sim.arena().save(*at);
                float fastest = -1.0f;
                size_t from = 0, length = 0;
                for (const int d : {0, 1, -1, 2, -2}) {
                    const long x = static_cast<long>(m.j) + d;
                    if (x < 1 || static_cast<size_t>(x) >= m.R->frames.size()) continue;
                    size_t played = 0;
                    const float c = sim.playToExit(*at, m.R->frames, static_cast<size_t>(x), fastest >= 0.0f ? fastest : beat, &played, held);
                    if (c >= 0.0f && ms(c) < beatMs && (fastest < 0.0f || c < fastest)) fastest = c, from = static_cast<size_t>(x), length = played;
                }
                if (fastest < 0.0f) continue;
                std::vector<InputFrame> run = prefix;
                std::vector<InputFrame> tail(m.R->frames.begin() + static_cast<std::ptrdiff_t>(from), m.R->frames.begin() + static_cast<std::ptrdiff_t>(from + length));
                tail.front().pressed = tail.front().held & ~held;
                tail.front().released = held & ~tail.front().held;
                run.insert(run.end(), tail.begin(), tail.end());
                const float clock = fromLoad(sim, run);
                if (clock < 0.0f) continue;
                ++midOk;
                AssembledRun a;
                a.inputs = std::move(run);
                a.clock = clock;
                a.predicted = m.predicted;
                a.how = "mid";
                for (size_t i = 0; i < pieces.size(); ++i) {
                    const Piece& p = pieces[i];
                    a.sources.push_back(p.e->source);
                    if (i > 0)
                        for (size_t s = 0; s < p.e->ends.size(); ++s)
                            if (p.e->ends[s] == p.from) a.joins.push_back(static_cast<int>(s) + 1);
                }
                // (the join inside the section after the prefix's last checkpoint: its number, 1-based)
                size_t inSection = 0;
                while (inSection < m.P->ends.size() && m.P->ends[inSection] <= m.i) ++inSection;
                a.joins.push_back(static_cast<int>(inSection) + 1);
                a.sources.push_back(m.R->source);
                std::lock_guard<std::mutex> l(om);
                out.push_back(std::move(a));
            }
            sim.give(std::move(at));
            sim.arena().restore(sim.origin());
        };
        if (!picked.empty()) {
            const size_t T = static_cast<size_t>(std::max(1, std::min<int>(o.threads, static_cast<int>(picked.size()))));
            for (size_t t = 0; t < T; ++t) simFor(t);
            std::vector<std::thread> threads;
            for (size_t t = 1; t < T; ++t) threads.emplace_back(midWork, t);
            midWork(0);
            for (auto& t : threads) t.join();
        }
        if (o.log && !picked.empty()) {
            char line[300];
            std::snprintf(line, sizeof line, "Jointures en cours de section : %d trouvée(s) (états proches, gain prévu), %d essayée(s), %d plus rapide(s)", midFound,
                          midTried.load(), midOk.load());
            o.log(line);
        }
    }

    // 2.115 (docs/TAS.md « La recherche depuis une avance »): each way (the largest leads first) searched from its exact
    // end: the next section, no later than the best run's split at its end (branch-and-bound by that split), each arrival
    // re-joined into that run (Search.cpp: its rest, realigned) and, while it keeps a lead, the section after. What the
    // joins leave of the call's budget; only in the calls long enough (the end of a round's).
    int researchTried = 0, researchAhead = 0, researchOk = 0;
    int64_t researchExplored = 0;
    if (!ways.empty() && !over()) {
        for (const Way& w : ways) {
            if (researchTried >= o.researchMax || over()) break;
            const double left = std::chrono::duration<double>(until - Clock::now()).count();
            if (left < o.researchLeast) break;
            // (its next section must fit: about researchPace s of search per second of it on the best run; else it waits
            // for a longer call, not marked as searched)
            const double need = o.researchPace * std::max(0.0f, ref->section(w.b + 1));
            if (left < need) continue;
            {
                std::lock_guard<std::mutex> l(m_);
                if (!researched_.insert(w.id).second) continue;
            }
            ++researchTried;
            const auto t0 = Clock::now();
            SearchOptions so;
            so.category = category_;
            so.threads = std::max(1, o.threads);
            so.beam = std::max(4, o.researchBeam);
            so.seed = o.seed * 104729u + w.id;
            so.budgetSeconds = std::min(left, std::max(o.researchSeconds, need));
            so.seedRun = ref->frames;
            so.startRun = inputsOf(w.p->pieces);
            so.splice = false;
            so.refine = false;
            so.boundRule = 0;  // (Pruner::Rule::Split: a state that cannot reach the next checkpoint by the best run's split there is dropped)
            so.lastSection = static_cast<int>(w.b) + 1 + std::max(1, o.researchDepth);  // (the budget over these sections only)
            std::atomic<bool> halt{false}, done{false};
            so.stopRequested = &halt;
            std::mutex rm;
            std::vector<std::pair<std::vector<InputFrame>, float>> faster;
            struct Arrived {
                std::vector<InputFrame> run;
                size_t sections = 0;
                float clock = 0.0f;
            };
            std::vector<Arrived> arrived;
            size_t searched = 0;
            float reached = -1.0f, refThere = -1.0f;  // the first section's winner at its end, the best run there
            so.keepOn = [&](size_t s, float clock) {
                ++searched;
                const float split = s < ref->at.size() ? ref->at[s] : -1.0f;
                if (searched == 1) reached = clock, refThere = split;
                return split > 0.0f && clock + o.researchLead <= split && static_cast<int>(searched) < o.researchDepth;
            };
            so.onRun = [&](const std::vector<InputFrame>& run, float clock, const std::string&) {
                std::lock_guard<std::mutex> l(rm);
                faster.emplace_back(run, clock);
            };
            so.onArrival = [&](const std::vector<InputFrame>& run, size_t sections, float clock, float, const std::string&) {
                std::lock_guard<std::mutex> l(rm);
                arrived.push_back({run, sections, clock});
            };
            if (o.searchLog) so.log = o.searchLog;
            // (the log: what differs at the boundary between the way's end and the best run there)
            std::string diff;
            if (o.log) {
                Sim& sim = simFor(0);
                sim.arena().restore(sim.origin());
                for (const InputFrame& f : so.startRun) sim.arena().step(f);
                const Look a = lookAt(sim.world());
                sim.arena().restore(sim.origin());
                for (size_t i = 0; i < ref->ends[w.b] && i < ref->frames.size(); ++i) sim.arena().step(ref->frames[i]);
                const Look there = lookAt(sim.world());
                sim.arena().restore(sim.origin());
                diff = lookDiff(a, there, w.b < zoneFrom_.size() ? zoneFrom_[w.b] : -1);
            }
            std::thread watch([&] {
                while (!done.load()) {
                    if (over()) halt = true;
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                }
            });
            const SearchOutcome r = search(content_, level_, so);
            done = true;
            watch.join();
            researchExplored += r.explored;
            const bool ahead = reached >= 0.0f && refThere > 0.0f && reached <= refThere + 1e-4f;
            if (ahead) ++researchAhead;
            // Its faster runs, played again from the load (never through a solid).
            float bestHere = -1.0f;
            for (auto& [run, clock] : faster) {
                if (ms(clock) >= beatMs) continue;
                std::vector<InputFrame> got = run;
                const float c = fromLoad(simFor(0), got);
                if (c < 0.0f) continue;
                ++researchOk;
                bestHere = bestHere < 0.0f ? c : std::min(bestHere, c);
                AssembledRun a;
                a.inputs = std::move(got);
                a.clock = c;
                a.predicted = w.p->time + (ref->finish - ref->at[w.b]);
                a.how = "research";
                for (size_t i = 0; i < w.p->pieces.size(); ++i) {
                    const Piece& p = w.p->pieces[i];
                    a.sources.push_back(p.e->source);
                    if (i > 0)
                        for (size_t k = 0; k < p.e->ends.size(); ++k)
                            if (p.e->ends[k] == p.from) a.joins.push_back(static_cast<int>(k) + 1);
                }
                a.joins.push_back(static_cast<int>(w.b) + 1);
                a.sources.push_back(ref->source);
                out.push_back(std::move(a));
            }
            if (!ahead && reached < 0.0f && w.b + 2 == S && bestHere > 0.0f) ++researchAhead;  // (the last section: the exit reached sooner)
            // Its arrivals that did not re-join, and its early ones: the pool's (the next calls join them).
            for (const Arrived& x : arrived) add(x.run, "research", x.sections, x.clock);
            for (const auto& e : r.early) add(e.run, "research", e.sections, e.clock);
            if (o.log) {
                char there[96], found[64], line[400];
                if (reached < 0.0f) std::snprintf(there, sizeof there, "%s", w.b + 2 == S && !faster.empty() ? "jusqu'à la sortie" : "non atteinte");
                else std::snprintf(there, sizeof there, "atteinte %s de %.3f s", ahead ? "avec une avance" : "avec un retard", static_cast<double>(std::abs(refThere - reached)));
                if (bestHere > 0.0f) std::snprintf(found, sizeof found, "course plus rapide : %.3f s", static_cast<double>(bestHere));
                else std::snprintf(found, sizeof found, "rien de plus rapide");
                std::snprintf(line, sizeof line, "Recherche depuis l'avance : %.3f s d'avance à la fin de la section %zu (%s) ; section %zu %s ; %s ; %lld essais en %.1f s",
                              static_cast<double>(w.lead), w.b + 1, w.p->pieces.back().e->source.c_str(), w.b + 2, there, found, static_cast<long long>(r.explored),
                              std::chrono::duration<double>(Clock::now() - t0).count());
                o.log(std::string(line) + " ; au point de passage : " + diff);
            }
        }
    }

    std::stable_sort(out.begin(), out.end(), [](const AssembledRun& a, const AssembledRun& b) { return a.clock < b.clock; });
    {
        std::lock_guard<std::mutex> l(m_);
        stats_.exactTried += exactTried;
        stats_.exactOk += exactOk;
        stats_.raccordTried += raccordTried;
        stats_.raccordOk += raccordOk;
        stats_.repairTried += repairTried;
        stats_.repairOk += repairOk;
        stats_.researchTried += researchTried;
        stats_.researchAhead += researchAhead;
        stats_.researchOk += researchOk;
        stats_.researchExplored += researchExplored;
        stats_.midFound += midFound;
        stats_.midTried += midTried;
        stats_.midOk += midOk;
        if (!out.empty() && (stats_.assembledMs == 0 || ms(out.front().clock) < stats_.assembledMs)) stats_.assembledMs = ms(out.front().clock);
    }
    return out;
}

}  // namespace cosmic::tas
