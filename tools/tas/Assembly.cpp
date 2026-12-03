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
void playEntry(Sim& sim, const Course& course, const std::vector<int>& zoneFrom, Entry& e) {
    sim.arena().restore(sim.origin());
    const std::vector<int>& ends = course.sectionEnds();
    int wp = 0;
    for (size_t i = 0; i < e.frames.size(); ++i) {
        sim.arena().step(e.frames[i]);
        if (sim.broken(kAnyDeaths) || clipping(sim.world())) break;
        const Progress pr = sim.measure(wp);
        wp = pr.waypoint;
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
    if (chosen.empty()) return out;

    // Each join played (on every thread): the prefix from the load, then the suffix's inputs.
    std::mutex om;
    std::atomic<size_t> next{0};
    std::atomic<int> exactTried{0}, exactOk{0}, raccordTried{0}, raccordOk{0}, repairTried{0}, repairOk{0};
    const int64_t beatMs = ms(beat);
    auto work = [&](size_t t) {
        Sim& sim = *sims_[t];
        auto at = sim.take();
        uint64_t atSig = 0;
        // `run` played from the load: its own time (never the sum of its sections), the frames to the exit; negative: it
        // does not finish sooner than the run to beat, or Nova goes through a solid.
        auto measured = [&](std::vector<InputFrame>& run) {
            size_t played = 0;
            const float c = sim.playToExit(sim.origin(), run, 0, beat, &played, Sim::kSame);
            atSig = 0;
            if (c < 0.0f || ms(c) >= beatMs) return -1.0f;
            run.resize(played);
            // (never through a solid: a join can put Nova where her own run never was)
            if (sim.clipAt(run) >= 0.0f) return -1.0f;
            return c;
        };
        for (size_t k = next++; k < chosen.size(); k = next++) {
            if (over()) break;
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
                if (run.empty() && o.repair && !over()) {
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
                    const RendezvousResult r = rendezvous(sim, *B.run, *B.track, prefix, ro, over);
                    atSig = 0;  // (the rendez-vous used the world)
                    if (r.finished && ms(r.finish) < beatMs) {
                        run = r.run;
                        clock = measured(run);
                        if (clock >= 0.0f) how = "rendezvous", ++repairOk;
                        else run.clear();
                    }
                }
                if (run.empty()) continue;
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
    const size_t T = static_cast<size_t>(std::max(1, std::min<int>(o.threads, static_cast<int>(chosen.size()))));
    for (size_t t = 0; t < T; ++t) simFor(t);
    std::vector<std::thread> threads;
    for (size_t t = 1; t < T; ++t) threads.emplace_back(work, t);
    work(0);
    for (auto& t : threads) t.join();
    std::stable_sort(out.begin(), out.end(), [](const AssembledRun& a, const AssembledRun& b) { return a.clock < b.clock; });
    {
        std::lock_guard<std::mutex> l(m_);
        stats_.exactTried += exactTried;
        stats_.exactOk += exactOk;
        stats_.raccordTried += raccordTried;
        stats_.raccordOk += raccordOk;
        stats_.repairTried += repairTried;
        stats_.repairOk += repairOk;
        if (!out.empty() && (stats_.assembledMs == 0 || ms(out.front().clock) < stats_.assembledMs)) stats_.assembledMs = ms(out.front().clock);
    }
    return out;
}

}  // namespace cosmic::tas
