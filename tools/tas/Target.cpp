#include "tools/tas/Target.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <mutex>

#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/LevelData.h"
#include "tools/tas/Search.h"
#include "tools/tas/Sim.h"

namespace cosmic::tas {

namespace {

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s + sep) {
        if (c == sep) {
            const size_t a = cur.find_first_not_of(" \t"), b = cur.find_last_not_of(" \t");
            if (a != std::string::npos) out.push_back(cur.substr(a, b - a + 1));
            cur.clear();
        } else {
            cur += c;
        }
    }
    return out;
}

}  // namespace

int ArenaStudy::rankInWave(const std::string& id) const {
    const Kill* k = kill(id);
    if (!k || k->clock < 0.0f) return 0;
    int rank = 1;
    for (const Kill& o : kills)
        if (o.wave == k->wave && o.id != id && o.clock >= 0.0f && o.clock < k->clock) ++rank;
    return rank;
}

const ArenaStudy::Kill* ArenaStudy::kill(const std::string& id) const {
    for (const Kill& k : kills)
        if (k.id == id) return &k;
    return nullptr;
}

ArenaStudier::ArenaStudier(const ContentDatabase& content, const LevelData& level, RunCategory category)
    : level_(level), course_(std::make_unique<Course>(level, content, category)), sim_(std::make_unique<Sim>(content, level, *course_, category)) {}

ArenaStudier::~ArenaStudier() = default;

ArenaStudy ArenaStudier::study(const std::vector<InputFrame>& run, const std::string& objectId) {
    ArenaStudy out;
    // The arena: the combat zone whose waves (or, without waves, whose box) list the enemy.
    std::vector<std::vector<std::string>> waves;
    for (const LevelObject& o : level_.objects) {
        if (o.type != "combat_zone") continue;
        std::vector<std::vector<std::string>> w;
        for (const std::string& wave : split(o.propStr("waves"), ';'))
            if (auto ids = split(wave, ','); !ids.empty()) w.push_back(ids);
        if (w.empty()) {
            std::vector<std::string> inside;
            for (const LevelObject& e : level_.objects)
                if (e.type == "enemy" && o.rect.contains(e.rect.center())) inside.push_back(e.id);
            if (!inside.empty()) w.push_back(inside);
        }
        bool lists = false;
        for (const auto& wave : w) lists = lists || std::find(wave.begin(), wave.end(), objectId) != wave.end();
        if (lists) {
            out.zone = o.id;
            waves = std::move(w);
            break;
        }
    }
    if (out.zone.empty()) return out;
    for (size_t wv = 0; wv < waves.size(); ++wv)
        for (const std::string& id : waves[wv])
            for (const LevelObject& e : level_.objects)
                if (e.id == id && e.type == "enemy") {
                    ArenaStudy::Kill k;
                    k.id = id;
                    k.kind = e.propStr("enemy", "glowmite");
                    k.x = e.rect.center().x;
                    k.wave = static_cast<int>(wv);
                    out.kills.push_back(std::move(k));
                }
    // The run played from the load: when the arena starts and is cleared, when each enemy falls, and the
    // section it starts in.
    Sim& sim = *sim_;
    sim.arena().restore(sim.origin());
    GameWorld& w = const_cast<GameWorld&>(sim.world());
    auto* zone = dynamic_cast<CombatZoneEntity*>(w.entity(out.zone));
    std::vector<const EnemySpawnEntity*> spawns;
    for (const ArenaStudy::Kill& k : out.kills) spawns.push_back(dynamic_cast<const EnemySpawnEntity*>(w.entity(k.id)));
    const auto& ends = course_->sectionEnds();
    int wp = 0, sectionNow = 0;
    for (size_t i = 0; i < run.size() && zone; ++i) {
        sim.arena().step(run[i]);
        const float clock = sim.world().timer().elapsed();
        if (out.startFrame < 0) {
            wp = sim.measure(wp).waypoint;
            while (static_cast<size_t>(sectionNow) + 1 < ends.size() && wp > ends[static_cast<size_t>(sectionNow)]) ++sectionNow;
            if (zone->started()) out.startFrame = static_cast<int64_t>(i + 1), out.startClock = clock, out.section = sectionNow;
        }
        if (out.startFrame >= 0)
            for (size_t k = 0; k < out.kills.size(); ++k)
                if (out.kills[k].clock < 0.0f && spawns[k] && !spawns[k]->enemyAlive(w)) out.kills[k].clock = clock, out.kills[k].frame = static_cast<int64_t>(i + 1);
        if (zone->cleared()) {
            out.clearFrame = static_cast<int64_t>(i + 1);
            out.clearClock = clock;
            break;
        }
        const WorldState st = sim.world().state();
        if (st == WorldState::Outro || st == WorldState::Completed) break;
    }
    sim.arena().restore(sim.origin());
    std::stable_sort(out.kills.begin(), out.kills.end(), [](const ArenaStudy::Kill& a, const ArenaStudy::Kill& b) {
        if ((a.clock < 0.0f) != (b.clock < 0.0f)) return b.clock < 0.0f;
        return a.clock < b.clock;
    });
    return out;
}

float ArenaStudier::clockAt(const std::vector<InputFrame>& run) {
    Sim& sim = *sim_;
    sim.arena().restore(sim.origin());
    for (const InputFrame& f : run) sim.arena().step(f);
    const float c = sim.world().timer().elapsed();
    sim.arena().restore(sim.origin());
    return c;
}

bool obeys(const ArenaStudy& a, const ArenaStudy& before, const TargetPriority& t) {
    const ArenaStudy::Kill* k = a.kill(t.objectId);
    if (!k) return false;
    int inWave = 0;
    for (const ArenaStudy::Kill& o : a.kills) inWave += o.wave == k->wave ? 1 : 0;
    const int rank = a.rankInWave(t.objectId);
    switch (t.goal) {
        case TargetPriority::Goal::First: return rank == 1;
        case TargetPriority::Goal::Faster: {
            const ArenaStudy::Kill* b = before.kill(t.objectId);
            return k->clock >= 0.0f && (!b || b->clock < 0.0f || k->clock + 1.0e-4f < b->clock);
        }
        default: return rank == 0 || rank == inWave;  // Spare, Avoid: last of its wave
    }
}

TargetOutcome targetSearch(const ContentDatabase& content, const LevelData& level, RunCategory category, const std::vector<InputFrame>& best,
                           const TargetOptions& opt) {
    TargetOutcome out;
    if (opt.targets.empty()) {
        out.why = "no_target";
        return out;
    }
    auto say = [&](const std::string& s) {
        if (opt.log) opt.log(s);
    };
    ArenaStudier studier(content, level, category);
    RunStudy g;
    {
        Course course(level, content, category);
        Sim sim(content, level, course, category);
        g = sim.study(best);
        if (!g.finishes()) {
            out.why = "no_run";
            return out;
        }
        out.bestClock = g.clock;
    }
    // The arena of the targets (the first one's: an advice names one enemy) as the best run fights it.
    const TargetPriority& lead = opt.targets.front();
    out.before = studier.study(best, lead.objectId);
    if (out.before.zone.empty() || out.before.section < 0) {
        out.why = "no_arena";
        return out;
    }
    {
        char line[240];
        std::snprintf(line, sizeof line, "Priorité dans l'arène %s : section %d, de %.3f s à %.3f s sur la meilleure course (%.3f s)", out.before.zone.c_str(),
                      out.before.section + 1, static_cast<double>(out.before.startClock), static_cast<double>(out.before.clearClock),
                      static_cast<double>(out.bestClock));
        say(line);
        std::string order = "  ordre des victoires :";
        for (const ArenaStudy::Kill& k : out.before.kills) {
            std::snprintf(line, sizeof line, " %s (%s, vague %d) %.3f s ;", k.id.c_str(), k.kind.c_str(), k.wave + 1, static_cast<double>(k.clock));
            order += line;
        }
        say(order);
    }
    // The beam over that section, from the best run's state at its start, the rest re-joining the best run.
    SearchOptions so;
    so.category = category;
    so.budgetSeconds = std::max(1.0, opt.budgetSeconds);
    so.threads = std::max(1, opt.threads);
    so.beam = std::max(4, opt.beam);
    so.seed = opt.seed;
    so.seedRun = best;
    so.windowFirst = so.windowLast = out.before.section + 1;
    so.refine = false;  // (the gain is the priority's, not a polish of the run)
    so.splice = false;
    so.targets = opt.targets;
    so.stopRequested = opt.stop;
    so.exploredTotal = opt.explored;
    so.log = opt.log;
    so.onRun = [&](const std::vector<InputFrame>& run, float clock, const std::string&) {
        if (opt.onRun) opt.onRun(run, clock);
    };
    // Each pass's ways through the section: what they do in the arena (the fastest that does what the
    // advice asks is the advice's measure, faster than the best run or not).
    std::mutex m;
    so.onWindowEnd = [&](const std::vector<InputFrame>& run, float finish, bool measured) {
        std::lock_guard<std::mutex> l(m);
        ++out.ways;
        const ArenaStudy a = studier.study(run, lead.objectId);
        if (!a.cleared()) return;
        bool all = true;
        for (const TargetPriority& t : opt.targets) all = all && obeys(a, out.before, t);
        if (!all) return;
        ++out.obeying;
        // (measured first: a finish re-joined to the exit is a fact, an estimate is not)
        // (an arrival that does what it asks, earlier than the best run at the section's end, not re-joined: a lead)
        if (!measured && static_cast<size_t>(out.before.section) < g.ends.size()) {
            const float split = g.clockAt[std::min(g.ends[static_cast<size_t>(out.before.section)], g.clockAt.size() - 1)];
            const float lead = split - studier.clockAt(run);
            if (lead > out.lead + 1.0e-4f && lead >= 0.05f) out.lead = lead, out.leadRun = run, out.leadThrough = static_cast<size_t>(out.before.section) + 1;
        }
        const bool better = !out.obeyed || (measured && !out.obeyedMeasured) || (measured == out.obeyedMeasured && finish < out.obeyedFinish);
        if (better) {
            out.obeyed = true;
            out.obeyedMeasured = measured;
            out.obeyedFinish = finish;
            out.after = a;
        }
    };
    const SearchOutcome r = search(content, level, so);
    out.passes = r.passes;
    out.explored = r.explored;
    if (r.found && r.clock + 1.0e-6f < out.bestClock) {
        out.faster = true;
        out.run = r.inputs;
        out.clock = r.clock;
    }
    {
        char line[300];
        if (out.obeyed)
            std::snprintf(line, sizeof line, "Priorité : %d passe(s), %d chemin(s) par la section dont %d font ce que le conseil demande ; le plus rapide vide l'arène à %.3f s (meilleure course : %.3f s), fin %s %.3f s (meilleure course : %.3f s)",
                          out.passes, out.ways, out.obeying, static_cast<double>(out.after.clearClock), static_cast<double>(out.before.clearClock),
                          out.obeyedMeasured ? "mesurée" : "estimée", static_cast<double>(out.obeyedFinish), static_cast<double>(out.bestClock));
        else
            std::snprintf(line, sizeof line, "Priorité : %d passe(s), %d chemin(s) par la section, aucun ne fait ce que le conseil demande", out.passes, out.ways);
        say(line);
    }
    return out;
}

}  // namespace cosmic::tas
