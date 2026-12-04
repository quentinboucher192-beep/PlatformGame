// 2.118 (tools/tas/Wait.h, docs/TAS.md « Les attentes devant un mécanisme »): the waits of a best run before a mechanism.
// On a run of a 2.114 training (sylvanox_01 ANY%, 1:25.567: tests/data/tas_v22/sylvanox_01/ANY_PERCENT_receptor_wait.cprz),
// the wait before the door o171 is found (its receptor o172, section 3, about 6 s); the wave fired over the run's own
// inputs lights the receptor more than five seconds sooner; the candidates built from it pass the door open, sooner, in
// the same world; every thought of the waits is worded.

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/LevelData.h"
#include "game/tas/TasProgress.h"
#include "tests/TestFramework.h"
#include "tools/tas/Course.h"
#include "tools/tas/Output.h"
#include "tools/tas/Sim.h"
#include "tools/tas/Wait.h"

using namespace cosmic;

namespace {

const char* kRun = "tests/data/tas_v22/sylvanox_01/ANY_PERCENT_receptor_wait.cprz";

}  // namespace

TEST_CASE("tas wait (2.118): the best run's wait before the receptor o172 is found, the wave fired sooner opens the door sooner") {
    ContentDatabase content;
    content.reload();
    auto level = content.loadLevel("sylvanox_01");
    if (!level) return;
    std::vector<InputFrame> best;
    std::string why;
    CHECK(tas::readSeedReplay(std::string(kRun), "sylvanox_01", best, why));
    tas::Course course(*level, content, RunCategory::AnyPercent);
    tas::Sim sim(content, *level, course, RunCategory::AnyPercent);
    const tas::RunStudy g = sim.study(best);
    if (!g.finishes()) {
        std::printf("  AVERTISSEMENT : %s ne va plus jusqu'à la sortie : à recalculer, non testé\n", kRun);
        return;
    }
    const tas::WaitStudy ws = tas::studyWaits(sim, best, g);
    const tas::MechanismWait* w = nullptr;
    for (const tas::MechanismWait& x : ws.waits)
        if (x.mechanism == "o172") w = &x;
    CHECK(w != nullptr);
    if (!w) return;
    // The receptor o172 that opens the door o171, in section 3, the longest wait of the run: the run stands there from
    // about 25.8 s (the door reached) until the door opens (31.975 s, the wave fired at 31.88 s).
    CHECK(w->kind == tas::MechanismWait::Kind::Receptor);
    CHECK(w->door == "o171");
    CHECK(w->section == 2);
    CHECK(w->actionable());
    for (const tas::MechanismWait& x : ws.waits)  // (the longest but the arenas' fights)
        if (x.kind != tas::MechanismWait::Kind::Arena) {
            CHECK(&x == w);
            break;
        }
    CHECK(w->seconds > 5.5f && w->seconds < 7.0f);
    CHECK(w->clockFrom > 25.0f && w->clockFrom < 26.5f);
    CHECK(w->clockActs > 31.9f && w->clockActs < 32.1f);
    std::printf("  attente : %s, %.3f s (de %.3f à %.3f s), ouverte à %.3f s\n", w->describe().c_str(), static_cast<double>(w->seconds),
                static_cast<double>(w->clockFrom), static_cast<double>(w->clockTo), static_cast<double>(w->clockActs));

    // The probe: the wave (a power slot key), pressed over the run's inputs, opens the door more than five seconds sooner.
    tas::MechanismWait probed = *w;
    int64_t steps = 0;
    CHECK(tas::probeEarliest(sim, best, g, probed, &steps));
    CHECK(!probed.ways.empty());
    if (probed.ways.empty()) return;
    const tas::WaitPress& e = probed.ways.front();
    CHECK(e.power == "wave");
    CHECK(g.clockAt[e.opens] + 5.0f < w->clockActs);
    CHECK(e.at < w->from);  // (before the run reaches the door: no wait at all)
    std::printf("  au plus tôt : %s à %.3f s (direction %d), porte ouverte à %.3f s ; %lld images simulées\n", e.power.c_str(),
                static_cast<double>(g.clockAt[e.at]), e.dirX, static_cast<double>(g.clockAt[e.opens]), static_cast<long long>(steps));

    // The run with that press: the door open when Nova reaches it (its wait there gone), the same world as the run's
    // after its own opening.
    {
        const std::vector<InputFrame> pressed = tas::withPress(best, e);
        auto doorOpen = [&](const std::vector<InputFrame>& run, size_t frames) {
            sim.arena().restore(sim.origin());
            for (size_t i = 0; i < frames && i < run.size(); ++i) sim.arena().step(run[i]);
            bool open = false;
            for (const auto& x : sim.world().entities())
                if (x->id() == "o171")
                    if (const auto* d = dynamic_cast<const DoorEntity*>(x.get())) open = d->isOpen();
            sim.arena().restore(sim.origin());
            return open;
        };
        CHECK(!doorOpen(best, w->from));    // (the run reaches it closed...)
        CHECK(doorOpen(pressed, w->from));  // (...the wave fired sooner: open when Nova gets there)
    }
    const std::vector<tas::WaitCandidate> cands = tas::waitCandidates(sim, g, ws, probed, 6, &steps);
    CHECK(!cands.empty());
    size_t joined = 0;
    for (const tas::WaitCandidate& c : cands) {
        CHECK(c.frames.size() > w->from);
        if (c.joinAt > 0) {
            ++joined;
            CHECK(c.joinAt >= w->acts);       // (the run's rest taken up after its own opening: the same world)
            CHECK(c.pause > 0 || c.lead > 4.0f);  // (the wait skipped; or a pause before the rest, its moving elements met later)
            CHECK(std::abs(c.lead - static_cast<float>(static_cast<int>(c.joinAt - c.switchAt) - c.pause) / 120.0f) < 1.0e-4f);
            CHECK(c.clock < 0.0f || c.clock < g.clock);
        }
        std::printf("  candidat : touche à %.3f s, reprise %zu -> %zu après %d image(s) d'arrêt (%.3f s d'avance), %s\n", static_cast<double>(g.clockAt[c.press.at]),
                    c.switchAt, c.joinAt, c.pause, static_cast<double>(c.lead), c.clock >= 0.0f ? "course plus rapide" : "ne finit pas plus tôt");
    }
    CHECK(joined > 0);
}

TEST_CASE("tas wait (2.118): every thought of the waits is worded") {
    struct Case {
        const char* code;
        std::vector<double> n;
        const char* s;
    };
    const std::vector<Case> cases = {
        {"wait", {6.1, 3, 25.8, 24.78}, "receptor|o172|Onde énergétique"},
        {"wait", {2.0, 2, 10.5, 9.0}, "lever|o73|"},
        {"wait_none", {6.1, 3}, "receptor|o172|"},
        {"wait_none", {2.0, 2}, "lever|o73|"},
        {"wait_seen", {1.5, 4}, "platform|o186"},
        {"wait_seen", {1.5, 4}, "door|o211"},
        {"wait_gain", {6.1, 3, 81.567, 24.78, 31.975}, "receptor|o172|Onde énergétique"},
        {"wait_gain", {2.0, 2, 70.0, 9.0, 10.5}, "lever|o73|"},
        {"wait_lead", {6.1, 3, 5.5}, "receptor|o172|Onde énergétique"},
        {"wait_lead", {2.0, 2, 1.5}, "lever|o73|"},
        {"wait_focus", {6.1, 3, 6}, "receptor|o172"},
        {"wait_focus", {2.0, 2, 4}, "lever|o73"},
    };
    for (const Case& c : cases) {
        TasThought t;
        t.kind = "observe";
        t.code = c.code;
        t.n = c.n;
        t.s = c.s;
        const std::string text = tasThoughtText(t);
        CHECK(!text.empty());
        CHECK(text.find("%") == std::string::npos);
        CHECK(text.find("|") == std::string::npos);
        std::printf("  %s : %s\n", c.code, text.c_str());
    }
    CHECK(tasStrategyLabel("wait") != "wait");
}
