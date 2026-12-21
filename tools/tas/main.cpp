// cosmic_tas — the search of the machine's runs (docs/TAS.md). Offline: on our machines, or
// installed next to the game and launched by it for an administrator (ADMINISTRATION › TAS);
// never by itself on a player's computer, never on Cosmic Online.
//
//   cosmic_tas <levelId> <category> [--budget minutes] [--seed-replay file] [--threads n]
//              [--beam n] [--seed n] [--out folder] [--keep-seed-sections n] [--save-partial file]
//              [--until-stopped] [--round minutes] [--progress file] [--stop-file file]
//              [--stop-on-stdin] [--user-dir folder] [--server url] [--guide replay [--guide-name player]]...
//              [--portfolio] [--arms beam,explore,timing,refine] [--slice seconds] [--no-bnb] [--bound-slack s]
//              [--phase] [--phase-source replay]... [--phase-budget minutes] [--phase-wait s] [--phase-keep n]
//              [--realign replay [--realign-through n] [--realign-source replay]... [--realign-out file]]
//              [--branch replay [--branch-through n] [--branch-out folder] [--branch-share f]] [--no-assembly] [--assemble replay]...
//
// <category>: ANY_PERCENT, HUNDRED_PERCENT, NO_DEATH, NO_DAMAGE (or ANY%, 100%...). The run found
// is verified by the normal replay playback, then written next to the levels:
// data/tas/<levelId>/<CATEGORY>.json and .cprz (--out: another folder). When the file already
// holds a faster run of the same level and simulation, it is kept.
//
// A training (docs/TAS.md « Entraînement depuis ADMINISTRATION »: the game launches it as a child
// process on an administrator's computer): --until-stopped searches in rounds of --round minutes,
// each one from the best run so far, until it is stopped; --progress rewrites a small JSON file
// (game/tas/TasProgress.h) about every half second; it stops cleanly when --stop-file appears or,
// with --stop-on-stdin, when its standard input reads « stop » or closes (the game closed, even
// by a crash): the search ends with the best run it has, verified and written before it exits.
//
// Every faster whole run the search holds is verified AT ONCE, on a thread of its own, while the
// search goes on (docs/TAS.md « Vérification au fil de l'eau »): written as soon as it passes,
// never before. --guide (several): players' runs of this very version of the level that guide
// the search (docs/TAS.md « Les guides »); the run written says which (guidedBy).
//
// The phase realignment (docs/TAS.md « Le réalignement de phase »): --realign continues a replay's
// early arrival with the other runs' next sections after the waits that put the moving elements back
// in phase; --phase does it at every round (the best run, the guides, the --phase-source files read
// again, the round's early arrivals). --branch commits to a replay's first sections and trains the
// rest as a line of its own (its best kept in its own file), given back to the best run's rounds.

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

#include "engine/core/FileUtil.h"
#include "engine/core/Log.h"
#include "engine/core/Paths.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/levels/LevelData.h"
#include "game/online/LevelFingerprint.h"
#include "game/online/Replay.h"
#include "game/tas/TasCurve.h"
#include "game/player/Player.h"
#include "game/powers/Power.h"
#include "game/tas/TasFile.h"
#include "game/tas/TasProgress.h"
#include "game/tas/TasVerify.h"
#include "tools/tas/Branch.h"
#include "tools/tas/Course.h"
#include "game/tas/TasMemoryFile.h"
#include "tools/tas/Advice.h"
#include "tools/tas/Allocation.h"
#include "tools/tas/Assembly.h"
#include "tools/tas/Bound.h"
#include "tools/tas/Target.h"
#include "tools/tas/Director.h"
#include "tools/tas/Memory.h"
#include "tools/tas/Output.h"
#include "tools/tas/Phase.h"
#include "tools/tas/Rendezvous.h"
#include "tools/tas/Portfolio.h"
#include "tools/tas/Search.h"
#include "tools/tas/Sim.h"
#include "tools/tas/Map.h"
#include "tools/tas/Trajectory.h"
#include "tools/tas/Arena.h"
#include "tools/tas/Platform.h"
#include "tools/tas/Route.h"
#include "tools/tas/Wait.h"
#include "tools/tas/ValueTrain.h"

using namespace cosmic;

namespace {

bool parseCategory(std::string s, RunCategory& out) {
    if (categoryFromId(s, out)) return true;
    for (RunCategory c : kAllCategories)
        if (s == categoryLabel(c)) {
            out = c;
            return true;
        }
    if (s == "ANY" || s == "any") return out = RunCategory::AnyPercent, true;
    if (s == "100" || s == "100%") return out = RunCategory::HundredPercent, true;
    return false;
}

int usage() {
    std::fprintf(stderr,
                 "Usage : cosmic_tas <niveau> <catégorie> [--budget minutes] [--seed-replay fichier] [--threads n] [--beam n] [--seed n] [--out dossier] [--no-planner]\n"
                 "        [--until-stopped] [--round minutes] [--progress fichier] [--stop-file fichier] [--stop-on-stdin] [--user-dir dossier] [--server url]\n"
                 "        [--advice fichier] [--no-assembly] [--research] [--no-research] [--mid-joins] [--assemble replay]... [--assembly-dump dossier]\n"
                 "        [--no-waits] [--waits-report [--waits-out dossier]] [--no-arena] [--arena-report replay...] [--arena-search replay]\n"
                 "        [--platforms] [--platform-rounds] [--platform-report replay... [--platform-joins] [--platform-plans]]\n"
                 "        [--routes] [--no-routes] [--route-report replay... [--route-plans]]\n"
                 "        [--guide replay.cprz [--guide-name joueur]]...\n"
                 "        [--phase] [--phase-source replay]... [--phase-budget minutes] [--realign replay [--realign-through n] [--realign-source replay]... [--realign-out fichier]]\n"
                 "        [--branch replay [--branch-through n] [--branch-out dossier] [--branch-share f]]\n"
                 "  catégorie : ANY_PERCENT, HUNDRED_PERCENT, NO_DEATH, NO_DAMAGE\n");
    return 2;
}

int64_t clockMs(float seconds) { return static_cast<int64_t>(std::llround(static_cast<double>(seconds) * 1000.0)); }

/// The progress of a training (--progress), its stop (--stop-file, --stop-on-stdin): a thread
/// writes the file about every half second; the search reads stop.
struct Training {
    std::atomic<bool> stop{false};
    std::atomic<int64_t> explored{0};
    std::atomic<int64_t> candidateMs{0};  // the search's best clock, not verified yet
    std::mutex m, writeMutex;
    std::condition_variable cv;
    TasProgress p;  // under m (explored, candidateMs and elapsedMs filled at each write)
    fs::path progressFile, stopFile;
    std::chrono::steady_clock::time_point began = std::chrono::steady_clock::now();
    bool done = false;
    std::thread writer;
    // The attempts counted in windows (TasProgress::windows): the counter under its own lock (the
    // search's threads add to it), the window's start and number under m.
    std::mutex statsMutex;
    TasAttemptStats stats;
    int64_t windowStart = 0, windowId = 0;

    int64_t elapsed() const { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - began).count(); }
    void attempts(const tas::AttemptNote* notes, size_t n, const tas::Crossing* crossings, size_t nc) {
        const int64_t at = elapsed();
        std::lock_guard<std::mutex> l(statsMutex);
        for (size_t i = 0; i < n; ++i) {
            const tas::AttemptNote& a = notes[i];
            if (a.finished) stats.addFinished(clockMs(a.clock), at);
            else stats.addStopped(a.section, static_cast<int>(std::lround(a.route * 1000.0f)), a.broke);
        }
        for (size_t i = 0; i < nc; ++i) stats.addCrossing(crossings[i].checkpoint, clockMs(crossings[i].clock), at);
    }
    /// The window under way closed into the progress file's list (when it counted anything).
    void closeWindow() {
        TasAttemptWindow w;
        bool any = false;
        int64_t from = 0, now = 0;
        {
            std::lock_guard<std::mutex> l(m);
            now = elapsed();
            from = std::min(windowStart, now);
        }
        {
            std::lock_guard<std::mutex> s(statsMutex);
            any = !stats.empty();
            if (any) w = stats.take(from, now);
        }
        std::lock_guard<std::mutex> l(m);
        if (any && w.attempts > 0) {
            w.id = ++windowId;
            w.startMs = from;
            w.endMs = now;
            w.round = p.round;
            w.section = std::min(p.section, w.sections);
            w.focusFirst = p.focusFirst;
            w.focusLast = p.focusLast;
            p.windows.push_back(std::move(w));
            if (p.windows.size() > TasProgress::kMaxWindows) p.windows.erase(p.windows.begin());
        }
        windowStart = now;
    }
    /// A new stage of the search (a section, or the refinement): its attempts in a window of their own.
    void stage(int section, int sections) {
        closeWindow();
        {
            std::lock_guard<std::mutex> s(statsMutex);
            stats.setSections(sections);
        }
        std::lock_guard<std::mutex> l(m);
        p.sections = std::clamp(sections, 0, TasAttemptWindow::kMaxSections);
        p.section = std::clamp(section, 0, p.sections);
    }

    /// Called at each write (under m): the essayeurs and the memory of the TAS's mind.
    std::function<void(TasProgress&)> refresh;
    /// 2.104: called by the writer before each write, outside m (the advice file polled).
    std::function<void()> tick;
    /// The writer thread runs from begin(): `refresh` and `tick` are installed under m (never while it reads them).
    /// `more` runs after what was there.
    void addRefresh(std::function<void(TasProgress&)> more) {
        std::lock_guard<std::mutex> l(m);
        refresh = [prev = std::move(refresh), more = std::move(more)](TasProgress& p) {
            if (prev) prev(p);
            more(p);
        };
    }
    void setTick(std::function<void()> t) {
        std::lock_guard<std::mutex> l(m);
        tick = std::move(t);
    }
    /// A thought of the TAS's mind, kept in the file (the last TasThought::kMax).
    void thought(const tas::Thought& t) {
        std::lock_guard<std::mutex> l(m);
        TasThought x;
        x.atMs = elapsed();
        x.kind = t.kind;
        x.code = t.code;
        x.n = t.n;
        if (x.n.size() > TasThought::kNumbers) x.n.resize(TasThought::kNumbers);
        x.s = t.s;
        tas::pushThought(p.thoughts, std::move(x));  // (2.113: the trajectories' chatter leaves first)
    }

    void write() {
        if (progressFile.empty()) return;
        TasProgress copy;
        {
            std::lock_guard<std::mutex> l(m);
            if (refresh) refresh(p);
            p.elapsedMs = elapsed();
            p.explored = explored.load();
            const int64_t c = candidateMs.load();
            p.candidateMs = c > 0 && (p.bestMs == 0 || c < p.bestMs) ? c : 0;
            ++p.sequence;
            copy = p;
        }
        // One writer at a time (the thread and the search's log share the file's temporary copy).
        std::lock_guard<std::mutex> w(writeMutex);
        FileUtil::writeTextAtomic(progressFile, copy.toJson().dump() + "\n");
    }
    template <class F>
    void edit(F f) {
        {
            std::lock_guard<std::mutex> l(m);
            f(p);
        }
        write();
    }
    void begin(bool stopOnStdin) {
        if (stopOnStdin) {
            // « stop », or the end of the input (the game closed, crashed, or stopped us): stop.
            std::thread([this] {
                std::string line;
                while (std::getline(std::cin, line))
                    if (line.rfind("stop", 0) == 0) break;
                stop = true;
            }).detach();
        }
        writer = std::thread([this] {
            std::unique_lock<std::mutex> l(m);
            while (!done) {
                l.unlock();
                std::error_code ec;
                if (!stopFile.empty() && fs::exists(stopFile, ec)) stop = true;
                bool due = false;
                {
                    std::lock_guard<std::mutex> w(m);
                    due = elapsed() - windowStart >= TasProgress::kWindowMs;
                }
                if (due) closeWindow();
                std::function<void()> t;
                {
                    std::lock_guard<std::mutex> g(m);
                    t = tick;
                }
                if (t) t();
                write();
                l.lock();
                cv.wait_for(l, std::chrono::milliseconds(500), [this] { return done; });
            }
        });
    }
    void end() {
        {
            std::lock_guard<std::mutex> l(m);
            done = true;
        }
        cv.notify_all();
        if (writer.joinable()) writer.join();
        closeWindow();
        write();
    }
};

/// The runs to verify (docs/TAS.md « Vérification au fil de l'eau »): the search hands each faster
/// whole run over (SearchOptions::onRun) and goes on; a thread verifies the fastest one waiting
/// (a slower one waiting is dropped) with `check`, which writes it when it passes.
struct Verifier {
    struct Job {
        std::vector<InputFrame> run;
        int64_t clockMs = 0;
        std::string source;
    };
    std::function<void(const Job&)> check;
    std::mutex m;
    std::condition_variable cv;
    std::optional<Job> pending;
    bool busy = false, quit = false;
    std::thread thread;

    void submit(const std::vector<InputFrame>& run, int64_t clockMs, const std::string& source) {
        {
            std::lock_guard<std::mutex> l(m);
            if (pending && pending->clockMs <= clockMs) return;
            pending = Job{run, clockMs, source};
        }
        cv.notify_all();
    }
    /// Until nothing waits and nothing is being verified.
    void drain() {
        std::unique_lock<std::mutex> l(m);
        cv.wait(l, [this] { return !pending && !busy; });
    }
    void start() {
        thread = std::thread([this] {
            std::unique_lock<std::mutex> l(m);
            while (true) {
                cv.wait(l, [this] { return quit || pending; });
                if (!pending) break;
                Job j = std::move(*pending);
                pending.reset();
                busy = true;
                l.unlock();
                check(j);
                l.lock();
                busy = false;
                cv.notify_all();
            }
        });
    }
    void stop() {
        drain();
        {
            std::lock_guard<std::mutex> l(m);
            quit = true;
        }
        cv.notify_all();
        if (thread.joinable()) thread.join();
    }
};

/// The splits of a verified run at the level's checkpoints (CP1 first: `cps`, their object ids),
/// 0 where it did not reach one (the first time it reached each).
std::vector<int64_t> splitsAt(const std::vector<TasSplit>& splits, const std::vector<std::string>& cps) {
    std::vector<int64_t> out(cps.size(), 0);
    for (const TasSplit& s : splits)
        for (size_t k = 0; k < cps.size(); ++k)
            if (cps[k] == s.checkpoint && out[k] == 0) out[k] = s.timeMs;
    return out;
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    if (args.size() < 2) return usage();
    auto value = [&](const char* f, const char* def) -> std::string {
        for (size_t i = 2; i + 1 < args.size(); ++i)
            if (args[i] == f) return args[i + 1];
        return def;
    };
    auto flag = [&](const char* f) { return std::find(args.begin() + 2, args.end(), std::string(f)) != args.end(); };
    const std::string levelId = args[0];
    RunCategory category;
    if (!parseCategory(args[1], category)) return usage();

    Paths::init(value("--user-dir", ""));
    Log::setMinLevel(LogLevel::Error);

    // A training (--progress, --stop-file, --stop-on-stdin, --until-stopped): its file says
    // where it is from the start, a failure included.
    Training training;
    training.progressFile = value("--progress", "").empty() ? fs::path() : Paths::fromUtf8(value("--progress", ""));
    training.stopFile = value("--stop-file", "").empty() ? fs::path() : Paths::fromUtf8(value("--stop-file", ""));
    const bool untilStopped = flag("--until-stopped");
    training.p.levelId = levelId;
    training.p.category = category;
    training.begin(flag("--stop-on-stdin"));
    auto say = [&](const std::string& line) {
        std::printf("%s\n", line.c_str());
        std::fflush(stdout);
        training.edit([&](TasProgress& p) { p.message = line; });
    };
    auto finish = [&](TasPhase phase, const std::string& line, int code) {
        if (!line.empty()) std::printf("%s\n", line.c_str());
        training.edit([&](TasProgress& p) {
            p.phase = phase;
            if (!line.empty()) p.message = line;
        });
        training.end();
        SDL_Quit();
        return code;
    };

    ContentDatabase content;
    content.reload();
    // --server: the level as the game plays it on this computer (the online revisions it downloaded).
    applyOnlineRevisions(content, Paths::userDir(), value("--server", ""));
    const LevelEntry* entry = content.level(levelId);
    if (!entry || entry->source != ContentSource::Builtin) return finish(TasPhase::Failed, "Niveau inconnu ou pas un niveau du jeu : " + levelId, 2);
    std::string err;
    auto level = content.loadLevel(levelId, &err);
    if (!level) return finish(TasPhase::Failed, "Niveau illisible : " + err, 2);
    LevelFingerprints fingerprints;
    const LevelFingerprint* fp = fingerprints.get(content, levelId);
    if (!fp) return finish(TasPhase::Failed, "Pas d'empreinte de classement pour " + levelId, 2);

    tas::SearchOptions opt;
    opt.category = category;
    const double roundSeconds = std::max(0.1, std::atof(value("--round", "10").c_str())) * 60.0;
    opt.budgetSeconds = untilStopped ? roundSeconds : std::max(0.1, std::atof(value("--budget", "30").c_str())) * 60.0;
    opt.threads = std::clamp(std::atoi(value("--threads", "2").c_str()), 1, 64);
    int allThreads = opt.threads;  // (a round with an advice worker running takes one less; 2.109: changed live)
    std::atomic<int> wantThreads{opt.threads};
    std::atomic<bool> threadsBreak{false};  // the round under way ended by « − / + essayeurs » (its section not done)
    opt.beam = std::clamp(std::atoi(value("--beam", "24").c_str()), 4, 4096);
    opt.planner = !flag("--no-planner");
    opt.phaseLeads = !flag("--no-phase-leads");
    opt.transpositions = !flag("--no-tt");  // 2.111: the transposition table (Transposition.h)
    opt.floor2111 = flag("--floor-2111");   // 2.111.1: the floors of 2.111 (the A/B of « Le plancher »)
    // 2.113: a boss's wounds counted by its phase (Course::bossByPhase); --boss-hp: by its whole health, as before (the A/B).
    if (flag("--boss-hp")) tas::Course::bossByPhase = false;
    opt.chargeMoves = !flag("--no-charge-moves");  // 2.113: the moves that charge a power by holding its key (the A/B)
    // 2.119: the arena planner (Arena.h; the A/B: --no-arena), for every search of the process.
    tas::SearchOptions::arenaPlansByDefault = !flag("--no-arena") && !flag("--no-arena-plans");
    tas::SearchOptions::arenaMovesByDefault = !flag("--no-arena") && !flag("--no-arena-moves");
    opt.arenaPlans = tas::SearchOptions::arenaPlansByDefault.load();
    opt.arenaMoves = tas::SearchOptions::arenaMovesByDefault.load();
    // 2.120: the boarding planner (Platform.h), for every search of the process: off by default (the A/B of docs/TAS.md),
    // --platforms turns it on (--platform-rounds too, with the round on a passage), --no-platforms keeps it off.
    tas::SearchOptions::platformPlansByDefault = (flag("--platforms") || flag("--platform-rounds")) && !flag("--no-platforms");
    opt.platformPlans = tas::SearchOptions::platformPlansByDefault.load();
    // 2.123: the route graph (Route.h), for every search of the process (the beam's leads) and a training's round on the
    // section where its itinerary, played in the real game, beats the best run: on by default (the A/B of docs/TAS.md: B
    // ahead on average on both levels), --no-routes turns it off.
    constexpr bool kRoutesByDefault = true;
    tas::SearchOptions::routePlansByDefault = kRoutesByDefault ? !flag("--no-routes") : (flag("--routes") && !flag("--no-routes"));
    opt.routePlans = tas::SearchOptions::routePlansByDefault.load();
    opt.wholeRoundSections = flag("--whole-round-sections");  // 2.113: the first phase's sections may take the rest of the round (measured, off)
    // 2.113: in a training with the portfolio, --first-refine <s>: the first run found refined that long, then the round ends
    // and the next ones improve it section by section (-1, the default: to the round's end).
    opt.firstRefineSeconds = untilStopped && (flag("--portfolio") || !value("--arms", "").empty()) ? std::atof(value("--first-refine", "-1").c_str()) : -1.0;
    const uint64_t baseSeed = static_cast<uint64_t>(std::strtoull(value("--seed", "1").c_str(), nullptr, 10));
    opt.seed = baseSeed;
    opt.log = [&](const std::string& s) { say(s); };
    opt.stopRequested = &training.stop;
    opt.exploredTotal = &training.explored;
    opt.onBest = [&](float clock) {
        const int64_t c = clockMs(clock);
        int64_t old = training.candidateMs.load();
        while ((old == 0 || c < old) && !training.candidateMs.compare_exchange_weak(old, c)) {
        }
    };
    // The attempts counted for the training's windows (only when someone reads the progress), with
    // the level's checkpoints they reach (CP1 first: the course's order, the level's labels).
    if (!training.progressFile.empty()) {
        opt.onAttempts = [&](const tas::AttemptNote* notes, size_t n, const tas::Crossing* crossings, size_t nc) { training.attempts(notes, n, crossings, nc); };
        opt.onStage = [&](int section, int sections) { training.stage(section, sections); };
    }
    training.p.threads = opt.threads;
    // The portfolio of strategies (docs/TAS.md « Le portefeuille »): --portfolio (all the arms) or
    // --arms a,b (only those), --slice <s> (a slice's length), --no-bnb, --bound-slack <s>.
    std::unique_ptr<tas::Portfolio> portfolio;
    if (flag("--portfolio") || !value("--arms", "").empty()) {
        portfolio = std::make_unique<tas::Portfolio>(content, *level, category, opt.threads, baseSeed);
        portfolio->sliceSeconds = std::clamp(std::atof(value("--slice", "45").c_str()), 5.0, 600.0);
        portfolio->branchAndBound = !flag("--no-bnb");
        portfolio->boundSlack = static_cast<float>(std::max(0.0, std::atof(value("--bound-slack", "0").c_str())));
        // 2.111 (Bound.h Pruner::Rule): --split-bound the split alone (before 2.111), --finish-bound the finish alone; else both.
        portfolio->boundRule = flag("--split-bound") ? 0 : flag("--finish-bound") ? 1 : 2;
        std::vector<std::string> arms;
        for (std::string rest = value("--arms", ""); !rest.empty();) {
            const size_t c = rest.find(',');
            arms.push_back(rest.substr(0, c));
            rest = c == std::string::npos ? std::string() : rest.substr(c + 1);
        }
        portfolio->only(arms);
        opt.portfolio = portfolio.get();
    }
    // The TAS's mind (docs/TAS.md « L'IA du TAS »): --director (with the portfolio) plans the
    // slices on the cores and says why; --memory <file> (by default <user dir>/tas/memory.json,
    // --no-memory: none) keeps the configurations already solved, for every level.
    std::shared_ptr<tas::TrajectoryMemory> memory;
    std::shared_ptr<tas::Director> director;
    // 2.104 (docs/TAS.md « Conseiller l'IA »): --advice <file> (written by the game): the
    // administrator's advice, polled by the progress writer, tested on a core of their own.
    std::shared_ptr<tas::AdviceBoard> adviceBoard;
    std::shared_ptr<tas::AdviceArm> adviceArm;
    if (portfolio) {
        portfolio->trajectory().options().level = levelId;
        portfolio->trajectory().options().category = category;
        portfolio->trajectory().options().backKeys = flag("--back-keys");  // (2.116: a power fired turned back — measured, off by default)
        if (!flag("--no-memory")) {
            const std::string mf = value("--memory", "");
            const fs::path memoryFile = mf.empty() ? Paths::userDir() / "tas" / "memory.json" : Paths::fromUtf8(mf);
            memory = std::make_shared<tas::TrajectoryMemory>(memoryFile);
            memory->load();
            portfolio->trajectory().options().memory = memory.get();
            // 2.104: the run a configuration is learned on, kept once (its replay: the memory's « Configurations
            // mémorisées » play it), next to the memory's file.
            auto runsMutex = std::make_shared<std::mutex>();
            const std::string levelHash = fp->hash;
            portfolio->trajectory().options().saveRun = [memoryFile, runsMutex, levelId, levelHash](const std::vector<InputFrame>& run) -> uint64_t {
                const uint64_t h = tasInputsHash(run, run.size());
                const fs::path file = tasMemoryRunFile(memoryFile, h);
                std::lock_guard<std::mutex> l(*runsMutex);
                std::error_code ec;
                if (fs::exists(file, ec)) return h;
                fs::create_directories(file.parent_path(), ec);
                ReplayData d;
                d.levelId = levelId;
                d.levelHash = levelHash;
                d.attemptId = makeUuidV4();
                d.seed = levelSeed(levelId);
                d.keysPerSlot = true;
                d.inputs = run;
                d.frames.push_back(ReplayFrame{});
                return FileUtil::writeBinary(file, d.encode()) ? h : 0;
            };
        }
        if (flag("--director")) {
            director = std::make_shared<tas::Director>(*portfolio, opt.threads);
            opt.director = director.get();
            director->sink = [&training](const tas::Thought& t) { training.thought(t); };
            training.edit([](TasProgress& p) { p.director = true; });
            if (const std::string af = value("--advice", ""); !af.empty()) {
                adviceBoard = std::make_shared<tas::AdviceBoard>(Paths::fromUtf8(af));
                adviceBoard->think = [director](const tas::Thought& t) { director->think(t); };
                adviceArm = std::make_shared<tas::AdviceArm>(*adviceBoard, portfolio->trajectory().options(), memory.get());
                // 2.104: « Oublier… » (the game's file), an improvement applied (its usage resolved: the run's alarm off).
                adviceBoard->forget = [memory](uint64_t key) {
                    if (memory) memory->forget(key);
                };
                // 2.106 (docs/TAS.md « Une configuration améliorée »): an attempt that gives no faster verified run
                // is counted on the usage; the third training without a gain gives it up (« essayée 3 fois sans
                // gain »: the alarm off, said in a thought).
                auto failed = [memory, levelId, category, director](const TasAdvice& a) {
                    const int tries = memory->tried(a.config, levelId, category, a.startFrame);
                    if (tries >= TasMemoryUsage::kMaxTries)
                        director->think(tas::Thought{"observe", "improve_given_up", {static_cast<double>(memory->numberOf(a.config)), static_cast<double>(tries)}, {}});
                };
                adviceBoard->onDone = [memory, levelId, category, failed](const TasAdvice& a, const TasAdviceState& st) {
                    // A faster run found: its verdict decides (onVerdict). Nothing at that place (no spot in that
                    // configuration on the run any more, no earlier join: « nothing »): the alarm off. An earlier join
                    // that does not carry to the exit (its lead offered for a branch), or its minutes spent first: a
                    // failed attempt, tried again next time until the third.
                    if (!memory || a.kind != TasAdvice::Kind::Apply) return;
                    if (st.foundMs > 0) return;
                    if (st.leadFrames <= 0 && st.why != "time") memory->resolve(a.config, levelId, category, a.startFrame, "nothing");
                    else failed(a);
                };
                adviceBoard->onVerdict = [memory, levelId, category, failed](const TasAdvice& a, const TasAdviceState& st) {
                    // The faster run kept (verified, written): the run updated. Refused or beaten: a failed attempt.
                    if (!memory || a.kind != TasAdvice::Kind::Apply) return;
                    if (st.verdict == "kept") memory->resolve(a.config, levelId, category, a.startFrame, "applied");
                    else failed(a);
                };
                adviceBoard->retry = [memory](const TasAdvice& a) {
                    // « Réessayer » (the game's file): the usage's count reset, the training told before it writes.
                    RunCategory c = RunCategory::AnyPercent;
                    if (memory && categoryFromId(a.category, c)) memory->retry(a.config, a.level, c, a.startFrame);
                };
                // 2.109: « − / + essayeurs »: the round under way ends (what it found kept: its runs verified, its
                // candidate), the next one runs on the essayeurs wanted.
                adviceBoard->onThreads = [&wantThreads, &threadsBreak, adviceBoard](int n) {
                    n = std::clamp(n, 1, 64);
                    if (wantThreads.exchange(n) == n) return;  // (already asked)
                    threadsBreak = true;
                    adviceBoard->roundBreak = true;
                };
                portfolio->setAdvice(adviceArm.get());
                director->advice = adviceBoard.get();
                training.setTick([adviceBoard, adviceArm] {
                    adviceBoard->poll();
                    adviceArm->tick();  // (2.106: a Target advice's worker started, counted, ended)
                });
            }
            training.addRefresh([director, memory, adviceBoard, levelId](TasProgress& p) {
                p.workers.clear();
                for (const tas::WorkerState& w : director->workers()) {
                    TasWorker x{w.arm, w.first, w.last, w.attempts};
                    if (w.live) {
                        // What it plays now (2.104: the map's « Essais en cours »).
                        x.live = true;
                        x.clockMs = static_cast<int64_t>(std::llround(static_cast<double>(w.now.clock) * 1000.0));
                        x.x = static_cast<int>(std::lround(w.now.feet.x));
                        x.y = static_cast<int>(std::lround(w.now.feet.y));
                        x.trying = tas::tasManeuverOf(w.now.m, w.now.power);
                        x.pathStep = w.now.step;
                        for (size_t k = 0; k < w.now.path.size() && k < TasAnchor::kPathMax; ++k) {
                            x.path.push_back(static_cast<int>(std::lround(w.now.path[k].x)));
                            x.path.push_back(static_cast<int>(std::lround(w.now.path[k].y)));
                        }
                        x.advice = w.now.advice;
                    }
                    p.workers.push_back(std::move(x));
                }
                if (adviceBoard) p.advice = adviceBoard->states();
                if (memory) {
                    auto entry = [](const tas::Remembered& r) {
                        TasMemoryEntry e;
                        e.rise = r.config.rise;
                        e.riseAt = r.config.riseAt;
                        e.gap = r.config.gap;
                        e.speed = r.config.speed;
                        e.powers = r.config.powers;
                        e.leadFrames = r.leadFrames;
                        e.uses = r.uses;
                        e.gainMs = r.gainMs;
                        e.level = r.level;
                        if (r.placed) {
                            e.placed = true;
                            e.x = static_cast<int>(std::lround(r.x));
                            e.y = static_cast<int>(std::lround(r.y));
                            e.clockMs = static_cast<int64_t>(std::llround(static_cast<double>(r.clock) * 1000.0));
                            e.maneuver = tas::tasManeuverOf(r.maneuver, r.power);
                        }
                        return e;
                    };
                    p.memorySize = static_cast<int64_t>(memory->size());
                    p.memoryTop.clear();
                    for (const tas::Remembered& r : memory->top(TasMemoryEntry::kMax)) p.memoryTop.push_back(entry(r));
                    // 2.104: those learned in this level, where (its map's « Apprentissages »).
                    p.memoryHere.clear();
                    for (const tas::Remembered& r : memory->here(levelId, TasMemoryEntry::kMaxHere)) p.memoryHere.push_back(entry(r));
                }
            });
            char line[160];
            std::snprintf(line, sizeof line, "IA du TAS : le directeur sur %d cœur(s), mémoire %s (%zu configuration(s))", opt.threads, memory ? "oui" : "non",
                          memory ? memory->size() : size_t(0));
            say(line);
        }
    }
    // An early arrival of the trajectories that does not carry to the exit (Slice::onLead): the
    // director commits a branch to it at the next round (the largest lead; the branch's own
    // trajectories then find the next ones again from it, the memory helping).
    struct PendingLead {
        std::vector<InputFrame> prefix;
        size_t through = 0;
        float lead = 0.0f;
    };
    std::mutex leadMutex;
    std::optional<PendingLead> pendingLead;
    // 2.106 (docs/TAS.md « Concentrer les essayeurs »): the first section improvement that does not carry to the
    // exit ends the round under way, so that the branch the director commits to it — the essayeurs carrying that
    // improved state through the next sections to the finish — starts at once, not a round later.
    std::atomic<bool> leadBreak{false};      // (the round's end without an advice board)
    std::atomic<bool> leadCanBranch{false};  // a branch can be committed now (set at each round's start)
    bool leadSaid = false;
    opt.onLead = [&](const std::vector<InputFrame>& prefix, size_t through, float lead, const std::string&) {
        std::lock_guard<std::mutex> l(leadMutex);
        if (!pendingLead || lead > pendingLead->lead + 1.0e-4f || (std::abs(lead - pendingLead->lead) <= 1.0e-4f && through > pendingLead->through))
            pendingLead = PendingLead{prefix, through, lead};
        if (director && leadCanBranch.load() && !leadSaid && lead >= 0.05f) {
            leadSaid = true;
            director->think(tas::Thought{"decide", "focus_lead", {static_cast<double>(through), static_cast<double>(lead)}, {}});
            if (adviceBoard) adviceBoard->roundBreak = true;
            else leadBreak = true;
        }
    };
    // The splits of a run at each checkpoint (the log: where a faster run gains).
    auto splitsLine = [&](const std::vector<InputFrame>& run) {
        tas::Course course(*level, content, category);
        tas::Sim sim(content, *level, course, category);
        const tas::RunStudy g = sim.study(run);
        std::string line = "Temps aux points de passage :";
        for (size_t s = 0; s < g.ends.size(); ++s) {
            char b[48];
            if (s + 1 < course.sectionEnds().size()) std::snprintf(b, sizeof b, " CP%zu %.3f", s + 1, static_cast<double>(g.splitAt(s)));
            else std::snprintf(b, sizeof b, " fin %.3f", static_cast<double>(g.splitAt(s)));
            line += b;
        }
        return line;
    };
    // What each arm of the portfolio was given and found (the progress file, the curve's panel).
    auto strategiesNow = [&] {
        std::vector<TasStrategy> out;
        if (!portfolio) return out;
        const auto gains = portfolio->gains();
        for (const auto& a : portfolio->bandit().arms()) {
            if (a.cpu <= 0.0 && std::none_of(gains.begin(), gains.end(), [&](const tas::FoundGain& g) { return g.arm == a.id; })) continue;
            if (out.size() >= TasStrategy::kMax) break;
            TasStrategy t;
            t.id = a.id;
            t.timeMs = static_cast<int64_t>(a.cpu * 1000.0);
            for (const tas::FoundGain& g : gains)
                if (g.arm == a.id) ++t.wins, t.gainMs += std::max<int64_t>(0, clockMs(g.from) - clockMs(g.to));
            out.push_back(std::move(t));
        }
        return out;
    };
    if (std::string seed = value("--seed-replay", ""); !seed.empty()) {
        std::string why;
        if (!tas::readSeedReplay(seed, levelId, opt.seedRun, why)) return finish(TasPhase::Failed, "Course de départ refusée : " + why, 2);
    }
    opt.keepSeedSections = std::max(0, std::atoi(value("--keep-seed-sections", "0").c_str()));
    // --guide <replay> [--guide-name <player>], several: players' runs that guide the search, each an
    // exact replay of this very version of the level and of the simulation (refused otherwise).
    struct GuideArg {
        std::string file, player;
    };
    std::vector<GuideArg> guideArgs;
    for (size_t i = 2; i + 1 < args.size(); ++i) {
        if (args[i] == "--guide") guideArgs.push_back({args[i + 1], ""});
        else if (args[i] == "--guide-name" && !guideArgs.empty()) guideArgs.back().player = args[i + 1];
    }
    if (guideArgs.size() > TasGuide::kMax) return finish(TasPhase::Failed, "Trop de guides (" + std::to_string(TasGuide::kMax) + " au plus)", 2);
    std::vector<std::vector<InputFrame>> guideRuns;
    std::vector<std::string> guideIds;
    std::vector<GuideArg> exactArgs;
    std::vector<std::vector<int64_t>> exactSplits;  // their checkpoint times as recorded (when they no longer replay to the end)
    // A run of an older version of the level (its inputs no longer play the same): its ROUTE only,
    // never its inputs (docs/TAS.md « Le tracé d'une ancienne version »).
    struct RouteArg {
        std::string player, id;
        std::vector<int64_t> splits;
    };
    std::vector<RouteArg> routeArgs;
    for (const GuideArg& g : guideArgs) {
        std::vector<InputFrame> in;
        std::string id, why;
        if (!tas::readGuideReplay(g.file, levelId, fp->hash, in, id, why)) {
            std::vector<tas::RouteHint> route;
            std::vector<int64_t> splits;
            std::string whyRoute;
            if (!tas::readRouteReplay(g.file, levelId, route, splits, whyRoute)) return finish(TasPhase::Failed, "Guide refusé (" + g.file + ") : " + why, 2);
            say("Guide " + (g.player.empty() ? g.file : g.player) + " : " + why + " ; son tracé seulement guide la recherche (" + std::to_string(route.size()) +
                " positions)");
            opt.routeHints.insert(opt.routeHints.end(), route.begin(), route.end());
            routeArgs.push_back({g.player.empty() ? std::string("?") : g.player, Paths::toUtf8(Paths::fromUtf8(g.file).stem()), std::move(splits)});
            continue;
        }
        // Its recorded route too: where its inputs stop playing the same (a run recorded before a
        // change of the simulation's details that the fingerprint does not see), it still says the way.
        {
            std::vector<tas::RouteHint> route;
            std::vector<int64_t> splits;
            std::string whyRoute;
            if (tas::readRouteReplay(g.file, levelId, route, splits, whyRoute)) opt.routeHints.insert(opt.routeHints.end(), route.begin(), route.end());
            exactSplits.push_back(std::move(splits));
        }
        guideRuns.push_back(std::move(in));
        guideIds.push_back(id.empty() ? Paths::toUtf8(Paths::fromUtf8(g.file).stem()) : id);
        exactArgs.push_back(g);
    }
    // --save-partial <file>: the run so far after each section, as a replay of its inputs (to start
    // a later search from it with --seed-replay; never a run of the machine by itself).
    if (std::string partial = value("--save-partial", ""); !partial.empty()) {
        const std::string hash = fp->hash;
        opt.onSection = [partial, hash, levelId](const std::vector<InputFrame>& run) {
            ReplayData d;
            d.levelId = levelId;
            d.levelHash = hash;
            d.attemptId = makeUuidV4();
            d.seed = levelSeed(levelId);
            d.keysPerSlot = true;
            d.inputs = run;
            d.frames.push_back(ReplayFrame{});
            FileUtil::writeBinary(Paths::fromUtf8(partial), d.encode());
        };
    }
    // A training: the run so far after each section of a round (a level whose first run takes
    // longer than a round goes on from it in the next round, instead of starting again).
    std::vector<InputFrame> partialRun;
    int partialSections = 0;
    {
        auto save = opt.onSection;
        opt.onSection = [save, &partialRun, &partialSections](const std::vector<InputFrame>& run) {
            partialRun = run;
            ++partialSections;
            if (save) save(run);
        };
    }
    const fs::path root = value("--out", "").empty() ? tasRoot() : Paths::fromUtf8(value("--out", ""));
    {
        char line[240];
        if (untilStopped)
            std::snprintf(line, sizeof line, "%s : %s, %s, jusqu'à l'arrêt (tours de %.1f min), %d fils", tas::toolVersion().c_str(), levelId.c_str(),
                          categoryLabel(category), roundSeconds / 60.0, opt.threads);
        else
            std::snprintf(line, sizeof line, "%s : %s, %s, budget %.1f min, %d fils", tas::toolVersion().c_str(), levelId.c_str(), categoryLabel(category),
                          opt.budgetSeconds / 60.0, opt.threads);
        say(line);
    }

    // --study <replay> [<from s> <to s>]: where Nova is in a run every 0.25 s of the clock (and its
    // energy, health), its section ends (measurements: where a run waits), then nothing else.
    for (size_t i = 2; i + 1 < args.size(); ++i)
        if (args[i] == "--study") {
            std::vector<InputFrame> r;
            std::string why;
            if (!tas::readSeedReplay(args[i + 1], levelId, r, why)) return finish(TasPhase::Failed, "Course illisible : " + why, 2);
            const double from = i + 2 < args.size() ? std::atof(args[i + 2].c_str()) : 0.0;
            const double to = i + 3 < args.size() ? std::atof(args[i + 3].c_str()) : 1e9;
            tas::Course course(*level, content, category);
            tas::Sim sim(content, *level, course, category);
            const tas::RunStudy g = sim.study(r);
            for (size_t s = 0; s < g.ends.size(); ++s) std::printf("fin de la section %zu : image %zu, %.3f s\n", s + 1, g.ends[s], static_cast<double>(g.splitAt(s)));
            sim.arena().restore(sim.origin());
            double next = from;
            for (size_t k = 0; k < r.size() && k <= g.exitAt; ++k) {
                const double c = sim.world().timer().elapsed();
                if (c >= next && c <= to) {
                    const Player& p = sim.world().player();
                    std::string powers;
                    for (const auto& pw : p.powers()) powers += (powers.empty() ? "" : ",") + pw->id();
                    std::printf("%8.3f s  image %6zu  pieds (%6.0f, %5.0f)  vitesse (%5.0f, %5.0f)  énergie %5.1f  santé %d  pouvoirs %s\n", c, k,
                                static_cast<double>(p.feet().x), static_cast<double>(p.feet().y), static_cast<double>(p.vel.x), static_cast<double>(p.vel.y),
                                static_cast<double>(p.energy), p.health, powers.c_str());
                    next = c + 0.25;
                }
                sim.arena().step(r[k]);
            }
            return finish(TasPhase::Stopped, "", 0);
        }
    // 2.119 (tools/tas/Arena.h, docs/TAS.md « Le planificateur d'arène »): --arena-report <replay>... — the arenas each
    // run fights (when their doors close and open, the order of the kills, where the time goes: the pauses between the
    // waves, the stretches without a blow, without a key that strikes, short of energy), then the fight controller from
    // the frame each arena's doors close (each policy: the clock at the clear), then nothing else.
    if (flag("--arena-report")) {
        tas::Course course(*level, content, category);
        tas::Sim sim(content, *level, course, category);
        tas::ArenaPlanner planner;
        for (size_t i = 2; i + 1 < args.size(); ++i) {
            if (args[i] != "--arena-report") continue;
            std::vector<InputFrame> r;
            std::string why;
            if (args[i + 1].rfind("--", 0) == 0) continue;
            if (!tas::readSeedReplay(args[i + 1], levelId, r, why)) return finish(TasPhase::Failed, "Course illisible : " + why, 2);
            const tas::RunStudy g = sim.study(r);
            std::printf("%s : %s\n", args[i + 1].c_str(), g.finishes() ? (std::to_string(clockMs(g.clock)) + " ms").c_str() : "ne finit pas");
            const auto t0 = std::chrono::steady_clock::now();
            const std::vector<tas::ArenaFight> fights = tas::studyArenas(sim, r);
            std::printf("  (%zu arène(s), étudiées en %.2f s)\n", fights.size(), std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            for (const tas::ArenaFight& f : fights) {
                std::printf("  %s\n", tas::describeFight(f).c_str());
                // The controller from the frame the doors closed: each policy's plan.
                sim.arena().restore(sim.origin());
                for (size_t k = 0; k < f.lockFrame && k < r.size(); ++k) sim.arena().step(r[k]);
                auto from = sim.take();
                sim.arena().save(*from);
                tas::ArenaPlanOptions po;
                po.horizon = std::max(2400, static_cast<int>(std::lround((f.cleared() ? f.seconds() : 30.0f) * 120.0f * 2.0f)));
                po.category = category;
                po.deaths = sim.world().stats().deaths;
                po.damage = sim.world().stats().damageTaken;
                for (const tas::FightPolicy& p : tas::fightPolicies()) {
                    sim.arena().restore(*from);
                    int64_t steps = 0;
                    const auto p0 = std::chrono::steady_clock::now();
                    const tas::ArenaPlan plan = planner.play(sim.arena(), f.lockFrame > 0 && f.lockFrame <= r.size() ? r[f.lockFrame - 1].held : 0u, p, po, &steps);
                    const double ms = std::chrono::duration<double>(std::chrono::steady_clock::now() - p0).count() * 1000.0;
                    if (plan.frames.empty())
                        std::printf("    plan « %s »%s%s : mort ou catégorie perdue (%lld images, %.0f ms)\n", p.name(), p.dashTravel ? "" : " sans dash",
                                    p.reserve > 0.0f ? " (réserve)" : "", static_cast<long long>(steps), ms);
                    else if (plan.cleared)
                        std::printf("    plan « %s »%s%s : arène vidée en %.3f s (à %.3f s), %d cœur(s) perdu(s) (%lld images, %.0f ms)\n", p.name(),
                                    p.dashTravel ? "" : " sans dash", p.reserve > 0.0f ? " (réserve)" : "", static_cast<double>(plan.clock - f.lockClock),
                                    static_cast<double>(plan.clock), plan.hearts, static_cast<long long>(steps), ms);
                    else
                        std::printf("    plan « %s »%s%s : %d ennemi(s) debout (%.0f PV) après %.3f s, %d cœur(s) perdu(s)%s (%.0f ms)\n", p.name(),
                                    p.dashTravel ? "" : " sans dash", p.reserve > 0.0f ? " (réserve)" : "", plan.left, static_cast<double>(plan.hpLeft),
                                    static_cast<double>(plan.clock - f.lockClock), plan.hearts, plan.cut ? ", coupé avant sa mort" : "", ms);
                    // (the plan's own fight, studied like a run's: where its time goes; --arena-verbose)
                    if (flag("--arena-verbose") && !plan.frames.empty()) {
                        std::vector<InputFrame> whole(r.begin(), r.begin() + static_cast<std::ptrdiff_t>(std::min(f.lockFrame, r.size())));
                        whole.insert(whole.end(), plan.frames.begin(), plan.frames.end());
                        for (const tas::ArenaFight& pf : tas::studyArenas(sim, whole))
                            if (pf.zone == f.zone) std::printf("      %s\n", tas::describeFight(pf).c_str());
                    }
                }
                sim.give(std::move(from));
            }
        }
        return finish(TasPhase::Stopped, "", 0);
    }
    // 2.123 (tools/tas/Route.h, docs/TAS.md « Le graphe de routes »): --route-report <replay>... — each section of each run
    // against the route graph built from the run's world at the section's start: the fastest itinerary to its end with what
    // Nova carries, the ways through other floors, the run's own floors and moves (its double jumps); with --route-plans,
    // the route planner's plan along the fastest itinerary (and the second way), and the planner's own, played in the real
    // game from the run's state at the section's start: when each reaches the section's end. Then nothing else.
    // --route-survey: the same without a run — each section's graph built from the level as it loads (its doors as placed,
    // the start's powers), from the checkpoint before it (the start) to its end: whether the graph has an itinerary, and how
    // many through other floors (choosing a level with routes to try).
    if (flag("--route-survey")) {
        tas::Course course(*level, content, category);
        tas::Sim sim(content, *level, course, category);
        sim.arena().restore(sim.origin());
        const auto& wps = course.waypoints();
        int found = 0, several = 0;
        for (size_t s = 0; s < course.sectionEnds().size(); ++s) {
            const int target = course.sectionEnds()[s];
            const Vec2 from = s == 0 ? sim.world().player().feet() : wps[static_cast<size_t>(course.sectionEnds()[s - 1])].feet;
            const Rect goal = tas::waypointBox(sim.world(), course, target);
            tas::RouteGraph g;
            tas::RouteGraph::Options o;
            o.x0 = std::min(from.x, goal.x) - 640.0f;
            o.x1 = std::max(from.x, goal.right()) + 640.0f;
            for (int open = 0; open < 2; ++open) {
                o.openDoors = open == 1;
                g.build(sim.world(), content, o);
                const std::vector<tas::RouteGraph::Itinerary> its = g.alternatives(g.locate(from), goal, g.carried(sim.world().player()), 12, tas::RouteStudy::kRatio);
                if (its.empty() && !open) continue;
                std::printf("  section %zu : %s%zu itinéraire(s) par d'autres sols à 50 %%%s%s (%d places, %zu mouvements, %.0f ms)\n", s + 1, open ? "portes ouvertes, " : "", its.size(),
                            its.empty() ? "" : (", le plus rapide " + std::to_string(its.front().seconds()) + " s").c_str(),
                            its.size() > 1 ? (", le 2e " + std::to_string(its[1].seconds()) + " s").c_str() : "", g.size(), g.edgeCount(), g.stats().ms);
                found += its.empty() ? 0 : 1;
                several += its.size() > 1 ? 1 : 0;
                break;
            }
        }
        std::printf("%s : %zu sections, %d avec un itinéraire, %d avec plusieurs\n", levelId.c_str(), course.sectionEnds().size(), found, several);
        return finish(TasPhase::Stopped, "", 0);
    }
    if (flag("--route-report")) {
        tas::Course course(*level, content, category);
        tas::Sim sim(content, *level, course, category);
        for (size_t i = 2; i + 1 < args.size(); ++i) {
            if (args[i] != "--route-report" || args[i + 1].rfind("--", 0) == 0) continue;
            std::vector<InputFrame> r;
            std::string why;
            if (!tas::readSeedReplay(args[i + 1], levelId, r, why)) return finish(TasPhase::Failed, "Course illisible : " + why, 2);
            const tas::RunStudy g = sim.study(r);
            const tas::RouteStudy rs = tas::studyRoutes(sim, g, content);
            std::printf("course %s : %s ; graphe des routes de ses %zu sections en %.1f s\n", args[i + 1].c_str(), g.finishes() ? formatRunTime(clockMs(g.clock)).c_str() : "ne finit pas",
                        rs.sections.size(), rs.ms / 1000.0);
            for (const tas::RouteSection& s : rs.sections) std::printf("  %s\n", tas::describeRouteSection(s).c_str());
            // The run's first double jump (and when the double jump was first available: from the start, cfg.airJumps).
            {
                sim.arena().restore(sim.origin());
                int last = -1;
                bool wasGrounded = true;
                for (size_t k = 0; k < g.exitAt && k < r.size(); ++k) {
                    const Player::Motion mo = sim.world().player().motion();
                    if (!mo.grounded && !wasGrounded && last >= 0 && mo.airJumpsLeft < last && mo.state != PlayerState::WallSlide) {
                        std::printf("  premier double saut de la course : %.3f s (image %zu, pieds (%.0f, %.0f))\n", static_cast<double>(g.clockAt[k]), k,
                                    static_cast<double>(sim.world().player().feet().x), static_cast<double>(sim.world().player().feet().y));
                        break;
                    }
                    last = mo.airJumpsLeft;
                    wasGrounded = mo.grounded;
                    sim.arena().step(r[k]);
                }
                std::printf("  sauts en l'air de Nova dès le départ : %d\n", sim.world().player().airJumpCount());
            }
            // --route-trace <x0> <x1>: the run frame by frame while Nova's feet are in [x0, x1] (how it moves there).
            if (const float x0 = std::stof(value("--route-trace", "-1")); x0 >= 0.0f) {
                const auto it = std::find(args.begin(), args.end(), std::string("--route-trace"));
                const float x1 = it + 2 < args.end() ? std::stof(*(it + 2)) : x0 + 200.0f;
                sim.arena().restore(sim.origin());
                for (size_t k = 0; k < g.exitAt && k < r.size(); ++k) {
                    const Player& pl = sim.world().player();
                    const Player::Motion mo = pl.motion();
                    if (pl.feet().x >= x0 && pl.feet().x <= x1)
                        std::printf("    image %zu (%.3f s) : pieds (%.1f, %.1f) vitesse (%.0f, %.0f) état %d sauts %d touches %x\n", k, static_cast<double>(g.clockAt[k]),
                                    static_cast<double>(pl.feet().x), static_cast<double>(pl.feet().y), static_cast<double>(pl.vel.x), static_cast<double>(pl.vel.y),
                                    static_cast<int>(mo.state), mo.airJumpsLeft, r[k].held);
                    sim.arena().step(r[k]);
                }
            }
            if (!flag("--route-plans")) continue;
            tas::Planner planner(course, &content);
            tas::RoutePlanner along(course);
            for (const tas::RouteSection& s : rs.sections) {
                if (!s.found) continue;
                size_t f0 = g.sectionStart(static_cast<size_t>(s.section));
                sim.arena().restore(sim.origin());
                for (size_t k = 0; k < f0; ++k) sim.arena().step(r[k]);
                // (the run's own frames while Nova is not in control: the intro, a cinematic)
                auto control = [&] {
                    const PlayerState st = sim.world().player().state();
                    return !sim.world().cinematic().active() && sim.world().state() == WorldState::Playing && !sim.world().powerOffer() && st != PlayerState::Hidden &&
                           st != PlayerState::Respawn && st != PlayerState::Dead;
                };
                while (f0 < r.size() && !control())
                    sim.arena().step(r[f0++]);
                auto from = sim.take();
                sim.arena().save(*from);
                const tas::Progress here = sim.measure(0);
                const int target = course.sectionEnds()[static_cast<size_t>(s.section)];
                const uint32_t held = f0 > 0 ? r[f0 - 1].held : 0u;
                // When a plan's frames, played in the real game from `from`, end the section (negative: never).
                auto play = [&](const std::vector<InputFrame>& frames, float* furthest) {
                    sim.arena().restore(*from);
                    int wp = here.waypoint;
                    float best = 0.0f;
                    // (then a few frames more, the direction held: the copy's arrival is a step before the game's)
                    InputFrame tail;
                    if (!frames.empty()) tail.held = frames.back().held & ~tas::keyBit(Action::Jump), tail.moveX = frames.back().moveX;
                    for (size_t k = 0; k < frames.size() + 30; ++k) {
                        InputFrame f = k < frames.size() ? frames[k] : tail;
                        if (k == frames.size() && k > 0) f.pressed = 0, f.released = frames.back().held & ~tail.held;
                        else if (k > frames.size()) f.pressed = f.released = 0;
                        sim.arena().step(f);
                        if (sim.broken(here.deaths)) break;
                        const tas::Progress pr = sim.measure(wp);
                        wp = pr.waypoint;
                        best = std::max(best, pr.potential);
                        if (pr.waypoint > target) return sim.world().timer().elapsed();
                    }
                    if (furthest) *furthest = best;
                    return -1.0f;
                };
                const float runEnd = s.clockFrom + s.runSeconds;
                std::printf("  section %d (la course la finit à %.3f s) :\n", s.section + 1, static_cast<double>(runEnd));
                sim.arena().restore(*from);
                std::shared_ptr<const tas::RouteGraph> graph = tas::routeGraphFor(sim.world(), course, content, s.section, s.mechanism);
                const Rect goal = tas::waypointBox(sim.world(), course, target);
                const std::vector<tas::RouteGraph::Itinerary> alts =
                    graph->alternatives(graph->locate(sim.world().player().feet()), goal, graph->carried(sim.world().player()), 3, tas::RouteStudy::kRatio);
                for (size_t a = 0; a < alts.size(); ++a) {
                    std::printf("    itinéraire %zu : %s\n", a + 1, tas::describeItinerary(*graph, alts[a]).c_str());
                    sim.arena().restore(*from);
                    const auto p0 = std::chrono::steady_clock::now();
                    const tas::Plan pl = along.along(sim.world(), *graph, alts[a], target, held, opt.plannerBudget);
                    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - p0).count();
                    float furthest = 0.0f;
                    const float at = play(pl.frames, &furthest);
                    std::string floors;
                    for (size_t k = 0; k < alts[a].segments.size(); ++k) floors += (k ? "-" : "") + std::to_string(alts[a].segments[k]);
                    std::printf("    itinéraire %zu (%s, le graphe %.3f s) : plan de %zu images%s, %s (%.0f ms)\n", a + 1, floors.c_str(), static_cast<double>(alts[a].seconds()),
                                pl.frames.size(), pl.arrives ? " (arrive dans la copie)" : "",
                                at >= 0.0f ? ("fin de section à " + std::to_string(at) + " s (" + std::to_string(runEnd - at) + " s d'avance)").c_str()
                                           : ("ne la finit pas (progression " + std::to_string(static_cast<int>(furthest)) + ")").c_str(),
                                ms);
                }
                sim.arena().restore(*from);
                for (const tas::Plan& pl : planner.propose(sim.world(), target, held, opt.plannerBudget)) {
                    float furthest = 0.0f;
                    const float at = play(pl.frames, &furthest);
                    std::printf("    planificateur : plan de %zu images, %s\n", pl.frames.size(),
                                at >= 0.0f ? ("fin de section à " + std::to_string(at) + " s (" + std::to_string(runEnd - at) + " s d'avance)").c_str()
                                           : ("ne la finit pas (progression " + std::to_string(static_cast<int>(furthest)) + ")").c_str());
                    break;
                }
                sim.give(std::move(from));
            }
        }
        return finish(TasPhase::Stopped, "", 0);
    }
    // 2.120 (tools/tas/Platform.h, docs/TAS.md « Les plateformes et l'horloge des zones »): --platform-report <replay>... —
    // where each run spends its time among each zone's moving platforms (the passage, waiting, fallen and climbing back,
    // riding; each boarding with its zone's clock and the platform's phase), then, with two runs or more, every raccord at
    // a checkpoint of an earlier run's arrival with a later run's rest: whether it finishes sooner, what differs (Nova, the
    // zones' clocks, against each cycle's period) and whether a pause that puts the cycles back in phase saves it; then
    // nothing else.
    if (flag("--platform-report")) {
        tas::Course course(*level, content, category);
        tas::Sim sim(content, *level, course, category);
        std::vector<std::vector<InputFrame>> runs;
        for (size_t i = 2; i + 1 < args.size(); ++i) {
            if (args[i] != "--platform-report" || args[i + 1].rfind("--", 0) == 0) continue;
            std::vector<InputFrame> r;
            std::string why;
            if (!tas::readSeedReplay(args[i + 1], levelId, r, why)) return finish(TasPhase::Failed, "Course illisible : " + why, 2);
            const auto t0 = std::chrono::steady_clock::now();
            const tas::PlatformStudy ps = tas::studyPlatforms(sim, r);
            float waiting = 0.0f, fallen = 0.0f, riding = 0.0f, seconds = 0.0f, stalled = 0.0f;
            for (const tas::PlatformPassage& p : ps.passages) waiting += p.waiting, fallen += p.fallen, riding += p.riding, seconds += p.seconds, stalled += p.stalled;
            std::printf("course %zu, %s : %s ; plateformes : %zu passage(s), %.3f s, dont %.3f s à attendre, %.3f s tombée ou à remonter, %.3f s portée, %.3f s sans "
                        "avancer ; perdu %.3f s (étudiée en %.2f s)\n",
                        runs.size() + 1, args[i + 1].c_str(), ps.clock >= 0.0f ? formatRunTime(clockMs(ps.clock)).c_str() : "ne finit pas", ps.passages.size(),
                        static_cast<double>(seconds), static_cast<double>(waiting), static_cast<double>(fallen), static_cast<double>(riding), static_cast<double>(stalled),
                        static_cast<double>(ps.lost()), std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            for (const tas::PlatformPassage& p : ps.passages) std::printf("  %s\n", tas::describePassage(p).c_str());
            // --platform-plans: from the run's state before each passage where it loses time, the planner's plans (as the
            // search asks them: toward the section's end, the copy around Nova) and the boarding planner's (the copy around
            // the platforms), played in the real world: when each gets as far along the route as the run at the passage's end.
            if (flag("--platform-plans")) {
                const tas::RunStudy g = sim.study(r);
                tas::Planner planner(course, &content);
                tas::BoardingPlanner boarding(course);
                for (const tas::PlatformPassage& p : ps.passages) {
                    if (p.lost() < 0.25f) continue;
                    // The run's progress at the passage's end (where it is past the platforms).
                    sim.arena().restore(sim.origin());
                    int wp = 0;
                    float target = 0.0f;
                    std::vector<float> prog;
                    for (size_t k = 0; k <= p.to && k < r.size(); ++k) {
                        const tas::Progress pr = sim.measure(wp);
                        wp = pr.waypoint;
                        prog.push_back(pr.potential);
                        target = std::max(target, pr.potential);
                        sim.arena().step(r[k]);
                    }
                    const float runAt = g.clockAt[std::min(p.to, g.clockAt.size() - 1)];
                    size_t firstLoss = p.from;
                    {
                        float furthest = prog[p.from];
                        for (size_t k = p.from; k < p.to; ++k) {
                            furthest = std::max(furthest, prog[k]);
                            if (prog[k] < furthest - tas::PlatformPassage::kFallPx) {
                                firstLoss = k > 60 ? k - 60 : 0;
                                break;
                            }
                        }
                    }
                    std::printf("  plans pour la zone %d (le passage fini à %.3f s, progression %.0f) :\n", p.zone, static_cast<double>(runAt), static_cast<double>(target));
                    for (const size_t s0 : {p.from > 120 ? p.from - 120 : size_t{0}, p.from, firstLoss}) {
                        sim.arena().restore(sim.origin());
                        int w0 = 0;
                        for (size_t k = 0; k < s0; ++k) {
                            sim.arena().step(r[k]);
                        }
                        const tas::Progress here = sim.measure(0);
                        w0 = here.waypoint;
                        int section = 0;
                        while (static_cast<size_t>(section) + 1 < course.sectionEnds().size() && course.sectionEnds()[static_cast<size_t>(section)] < w0) ++section;
                        const int goal = course.sectionEnds()[static_cast<size_t>(section)];
                        auto from = sim.take();
                        sim.arena().save(*from);
                        const uint32_t held = s0 > 0 ? r[s0 - 1].held : 0u;
                        for (int kind = 0; kind < 4; ++kind) {
                            sim.arena().restore(*from);
                            tas::PlanBudget b;
                            if (kind >= 2) b.still = 2;  // (bodies standing still kept in the plan's beam)
                            if (kind == 3) b.avoidBeams = true;  // (a laser's beam ends a body of the copy)
                            std::vector<tas::Plan> plans;
                            const auto p0 = std::chrono::steady_clock::now();
                            if (kind == 0) {
                                plans = planner.propose(sim.world(), goal, held, b);
                            } else {
                                const tas::PlatformArea* area = boarding.areaNear(sim.world(), 2000.0f);
                                if (area) plans = boarding.propose(sim.world(), *area, goal, held, b);
                            }
                            const double ms = std::chrono::duration<double>(std::chrono::steady_clock::now() - p0).count() * 1000.0;
                            for (const tas::Plan& pl : plans) {
                                sim.arena().restore(*from);
                                int pw = w0;
                                float best = 0.0f, at = -1.0f, err = 0.0f;
                                bool dead = false;
                                for (size_t k = 0; k < pl.frames.size(); ++k) {
                                    sim.arena().step(pl.frames[k]);
                                    if (sim.broken(here.deaths)) {
                                        dead = true;
                                        break;
                                    }
                                    const tas::Progress pr = sim.measure(pw);
                                    pw = pr.waypoint;
                                    best = std::max(best, pr.potential);
                                    if (k < pl.feet.size()) err = std::max(err, (sim.world().player().feet() - pl.feet[k]).length());
                                    if (at < 0.0f && pr.potential >= target) {
                                        at = sim.world().timer().elapsed();
                                        break;
                                    }
                                }
                                std::printf("    depuis %.3f s, %s : %zu images%s, %s ; écart copie / jeu jusqu'à %.0f px (%.0f ms)\n", static_cast<double>(g.clockAt[s0]),
                                            kind == 0 ? "planificateur" : kind == 1 ? "plan d'embarquement" : kind == 2 ? "plan d'embarquement (debout gardé)" : "plan d'embarquement (debout gardé, lasers évités)", pl.frames.size(),
                                            pl.arrives ? " (arrive dans la copie)" : "",
                                            at >= 0.0f ? ("passé à " + std::to_string(at) + " s (" + std::to_string(runAt - at) + " s d'avance)").c_str()
                                                       : (dead ? "mort" : ("pas passé (progression " + std::to_string(static_cast<int>(best)) + ")").c_str()),
                                            static_cast<double>(err), ms);
                            }
                            if (plans.empty())
                                std::printf("    depuis %.3f s, %s : aucun plan\n", static_cast<double>(g.clockAt[s0]),
                                            kind == 0 ? "planificateur" : kind == 1 ? "plan d'embarquement" : kind == 2 ? "plan d'embarquement (debout gardé)" : "plan d'embarquement (debout gardé, lasers évités)");
                        }
                        sim.give(std::move(from));
                    }
                }
            }
            runs.push_back(std::move(r));
        }
        if (runs.size() >= 2 && flag("--platform-joins")) {
            const auto t0 = std::chrono::steady_clock::now();
            int64_t steps = 0;
            const std::vector<tas::ClockJoin> joins = tas::clockJoins(sim, runs, {}, &steps);
            int joined = 0, clockOnly = 0, novaOnly = 0, both = 0, neither = 0, pausedOk = 0, clockLeads = 0;
            for (const tas::ClockJoin& j : joins) {
                std::printf("  %s\n", tas::describeJoin(j).c_str());
                if (j.joined >= 0.0f) ++joined;
                else if (j.clockDiffers() && !j.novaDiffers()) ++clockOnly;
                else if (!j.clockDiffers() && j.novaDiffers()) ++novaOnly;
                else if (j.clockDiffers()) ++both;
                else ++neither;
                if (j.joined < 0.0f && j.paused >= 0.0f) ++pausedOk;
                if (j.clockDiffers()) ++clockLeads;
            }
            std::printf("Raccords : %zu essayés, %d finissent plus tôt ; sans course : %d par les horloges seules, %d par Nova seule, %d par les deux, %d sans écart vu ; "
                        "%d avec des horloges différentes ; %d sauvés par une pause (%lld images, %.1f s)\n",
                        joins.size(), joined, clockOnly, novaOnly, both, neither, clockLeads, pausedOk, static_cast<long long>(steps),
                        std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        }
        return finish(TasPhase::Stopped, "", 0);
    }
    // 2.119: --arena-search <replay> [--arena-zone <object>]: the search of the section where the replay's arena is fought
    // (its first one, or that one), from the frame its doors close, for --budget minutes on --threads (--no-arena,
    // --no-arena-plans, --no-arena-moves: the A/B of each part): the clock at the section's end, the arena's time, then
    // nothing else. A measure of the arena planner alone (no best run to follow: the replay's frames before the doors).
    if (flag("--arena-search")) {
        std::vector<InputFrame> r;
        std::string why;
        if (!tas::readSeedReplay(value("--arena-search", ""), levelId, r, why)) return finish(TasPhase::Failed, "Course illisible : " + why, 2);
        tas::Course course(*level, content, category);
        tas::Sim sim(content, *level, course, category);
        const std::vector<tas::ArenaFight> fights = tas::studyArenas(sim, r);
        const std::string zone = value("--arena-zone", "");
        const tas::ArenaFight* f = nullptr;
        for (const tas::ArenaFight& x : fights)
            if (!f && x.lockFrame > 0 && (zone.empty() || x.zone == zone)) f = &x;
        if (!f) return finish(TasPhase::Failed, "Aucune arène dans cette course", 2);
        std::printf("course : %s\n", tas::describeFight(*f).c_str());
        tas::SearchOptions so = opt;
        so.seedRun.clear();
        so.guides.clear();
        so.refine = false;
        so.splice = false;
        so.startRun.assign(r.begin(), r.begin() + static_cast<std::ptrdiff_t>(f->lockFrame));
        so.lastSection = f->section + 1;
        so.keepOn = [](size_t, float) { return false; };
        std::vector<InputFrame> got;
        so.onSection = [&got](const std::vector<InputFrame>& run) { got = run; };
        so.onRun = nullptr;
        so.onBest = nullptr;
        so.log = [](const std::string& s) { std::printf("%s\n", s.c_str()); };
        const auto t0 = std::chrono::steady_clock::now();
        const tas::SearchOutcome out = tas::search(content, *level, so);
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        if (got.size() <= so.startRun.size()) return finish(TasPhase::Stopped, "Recherche d'arène : la section n'est pas finie", 0);
        const tas::RunStudy g = sim.study(got);
        const float end = g.ends.size() > static_cast<size_t>(f->section) ? g.splitAt(static_cast<size_t>(f->section)) : -1.0f;
        for (const tas::ArenaFight& x : tas::studyArenas(sim, got))
            if (x.zone == f->zone) std::printf("trouvée : %s\n", tas::describeFight(x).c_str());
        char line[300];
        std::snprintf(line, sizeof line, "Recherche d'arène : fin de la section %d à %.3f s (la course : %.3f s), %lld essais en %.1f s ; arène : %lld appels, %lld plans, %lld gardés, source %s",
                      f->section + 1, static_cast<double>(end), static_cast<double>(g.splitAt(static_cast<size_t>(f->section))), static_cast<long long>(out.explored), took,
                      static_cast<long long>(out.arena.calls), static_cast<long long>(out.arena.plans), static_cast<long long>(out.arena.kept),
                      out.bestSource.c_str());
        if (const tas::RunStudy rg = sim.study(r); rg.ends.size() > static_cast<size_t>(f->section))
            std::snprintf(line, sizeof line,
                          "Recherche d'arène : fin de la section %d à %.3f s (la course : %.3f s), %lld essais en %.1f s ; arène : %lld appels, %lld plans (%lld la vident), %lld gardés",
                          f->section + 1, static_cast<double>(end), static_cast<double>(rg.splitAt(static_cast<size_t>(f->section))),
                          static_cast<long long>(out.explored), took, static_cast<long long>(out.arena.calls), static_cast<long long>(out.arena.plans),
                          static_cast<long long>(out.arena.clearing), static_cast<long long>(out.arena.kept));
        return finish(TasPhase::Stopped, line, 0);
    }
    // --probe <waypoint> <y>: the distances to a waypoint along a line of the level (a check of the
    // route the search follows), then nothing else.
    for (size_t i = 2; i + 2 < args.size(); ++i)
        if (args[i] == "--probe") {
            tas::Course course(*level, content, category);
            const int wp = std::atoi(args[i + 1].c_str());
            const float y = static_cast<float>(std::atof(args[i + 2].c_str()));
            const auto& w = course.waypoints()[static_cast<size_t>(std::clamp(wp, 0, static_cast<int>(course.waypoints().size()) - 1))];
            std::printf("repère %d (%s) en (%.0f, %.0f), %.0f px depuis le précédent, cumul %.0f\n", wp, w.objectId.c_str(), static_cast<double>(w.feet.x),
                        static_cast<double>(w.feet.y), static_cast<double>(w.fromPrev), static_cast<double>(w.cumulative));
            for (float x = level->bounds.x; x < level->bounds.right(); x += 64.0f)
                std::printf("  x %5.0f : %.0f\n", static_cast<double>(x), static_cast<double>(course.distanceTo(wp, {x, y})));
            return finish(TasPhase::Stopped, "", 0);
        }
    // The TAS's network (docs/TAS.md « Le réseau de neurones »): its files for the pair (--value-dir: elsewhere);
    // --train-value / --value-eval: trained or measured offline, then nothing else.
    const tas::ValueSystem::Setup valueSetup{&content, &*level, category, levelId, fp->hash,
                                             value("--value-dir", "").empty() ? tas::ValueSystem::dirFor(Paths::userDir()) : Paths::fromUtf8(value("--value-dir", "")),
                                             baseSeed, say};
    if (flag("--train-value") || !value("--value-eval", "").empty()) return finish(TasPhase::Stopped, "", tas::valueCommand(args, valueSetup));

    // The level's sections (the windows of a training's rounds) and checkpoints (the attempts that
    // reach each one: the clouds of the training curve), CP1 first, named as the level names them.
    tas::WindowPlanner planner;
    std::vector<std::string> cpIds;  // the level's checkpoints (CP1 first), for the splits
    {
        tas::Course course(*level, content, category);
        for (const tas::Waypoint& w : course.waypoints())
            if (w.kind == tas::Waypoint::Kind::Checkpoint && cpIds.size() < static_cast<size_t>(TasAttemptWindow::kMaxSections)) cpIds.push_back(w.objectId);
    }
    if (untilStopped || !training.progressFile.empty()) {
        tas::Course course(*level, content, category);
        // 2.106 (docs/TAS.md « Le front »): every essayeur on the earliest section that still has potential (the
        // default); --rotate-windows: the windows rotating over the level as before (to compare).
        planner = tas::WindowPlanner(static_cast<int>(course.sectionEnds().size()),
                                     flag("--rotate-windows") ? tas::WindowPlanner::Mode::Rotate : tas::WindowPlanner::Mode::Frontier);
        std::vector<TasCheckpoint> cps;
        for (const tas::Waypoint& w : course.waypoints()) {
            if (w.kind != tas::Waypoint::Kind::Checkpoint || cps.size() >= static_cast<size_t>(TasAttemptWindow::kMaxSections)) continue;
            TasCheckpoint c;
            c.id = w.objectId;
            for (const LevelObject& o : level->objects)
                if (o.id == w.objectId) c.label = o.propStr("label");
            cps.push_back(std::move(c));
        }
        {
            std::lock_guard<std::mutex> s(training.statsMutex);
            training.stats.setCheckpoints(static_cast<int>(cps.size()));
        }
        training.edit([&](TasProgress& p) { p.checkpoints = std::move(cps); });
    }

    // The guides measured: their time when they finish the category (verified as a run would be)
    // and their splits — the references of the curve's checkpoints — and said on the run written.
    std::vector<TasGuide> guidedBy;
    {
        std::vector<TasProgress::Reference> refs;
        for (size_t k = 0; k < guideRuns.size(); ++k) {
            const tas::Verified gv = tas::recordAndVerify(content, *level, *fp, category, guideRuns[k], 0);
            TasProgress::Reference r;
            r.player = exactArgs[k].player.empty() ? std::string("?") : exactArgs[k].player;
            if (gv.ok) {
                r.timeMs = gv.record.timeMs;
                r.splits = splitsAt(gv.record.splits, cpIds);
                say("Guide " + std::to_string(k + 1) + " (" + r.player + ") : " + formatRunTime(r.timeMs));
            } else {
                // It no longer plays to the end today: its times as recorded, said as another version's.
                say("Guide " + std::to_string(k + 1) + " (" + r.player + ") : ne termine pas la catégorie aujourd'hui (" + gv.why +
                    "), ses entrées utilisées jusqu'où elles vont, son tracé au-delà");
                r.oldVersion = true;
                r.splits.assign(cpIds.size(), 0);
                for (size_t c = 0; c < exactSplits[k].size() && c < cpIds.size(); ++c) r.splits[c] = exactSplits[k][c];
                for (size_t c = 1; c < r.splits.size(); ++c)
                    if (r.splits[c] > 0 && r.splits[c] < r.splits[c - 1]) r.splits[c] = 0;
            }
            guidedBy.push_back({r.player, r.timeMs, guideIds[k]});
            refs.push_back(std::move(r));
        }
        // The routes of older versions: their checkpoint times as they were (said: another version).
        for (RouteArg& a : routeArgs) {
            TasProgress::Reference r;
            r.player = a.player;
            r.oldVersion = true;
            r.splits.assign(cpIds.size(), 0);
            for (size_t k = 0; k < a.splits.size() && k < cpIds.size(); ++k) r.splits[k] = a.splits[k];
            for (size_t k = 1; k < r.splits.size(); ++k)
                if (r.splits[k] > 0 && r.splits[k] < r.splits[k - 1]) r.splits[k] = 0;
            TasGuide g{a.player, 0, a.id};
            g.routeOnly = true;
            guidedBy.push_back(g);
            refs.push_back(std::move(r));
        }
        training.edit([&](TasProgress& p) { p.guides = std::move(refs); });
    }
    opt.guides = guideRuns;

    // The run to beat: the seed run, verified as a run of the machine (its exact time), when it is one.
    std::vector<InputFrame> best;
    int64_t bestMs = 0;
    std::mutex keepMutex;  // best, bestMs, improvements: the verifier's thread writes them
    std::vector<InputFrame> seedRun;  // 2.104: the run the training started from, verified (the map, a splice advice)
    std::vector<int64_t> seedSplitsMs;  // 2.109: its clock at each checkpoint (the section bests' first times)
    if (!opt.seedRun.empty()) {
        training.edit([](TasProgress& p) { p.phase = TasPhase::Verifying; });
        const tas::Verified sv = tas::recordAndVerify(content, *level, *fp, category, opt.seedRun, 0);
        std::vector<int64_t> splits;
        if (sv.ok) {
            best = opt.seedRun;
            seedRun = opt.seedRun;
            bestMs = sv.record.timeMs;
            splits = splitsAt(sv.record.splits, cpIds);
            for (const auto& sp : sv.record.splits) seedSplitsMs.push_back(sp.timeMs);
            say("Course de départ vérifiée : " + formatRunTime(bestMs));
            if (portfolio) say(splitsLine(best));
        } else {
            say("Course de départ non vérifiée (" + sv.why + ") : la recherche part d'elle sans la garder");
        }
        training.edit([&](TasProgress& p) {
            p.seedMs = bestMs;
            p.seedSplits = splits;
            p.bestMs = bestMs;
            p.bestSplits = splits;
            p.bestElapsedMs = training.elapsed();
            p.bestExplored = training.explored.load();
        });
    }

    // 2.104 (docs/TAS.md « Une configuration améliorée »): the configurations of the memory improved
    // since this pair's best run used them — the run « améliorable » — applied first, each at its place
    // (the best run up to there, the new maneuver, then the best run's rest re-joined, or a branch
    // from its lead), on the advice's core; verified like any other run.
    if (memory && adviceBoard && !best.empty()) {
        int applying = 0;
        for (const tas::Remembered& r : memory->all()) {
            for (const TasMemoryUsage& u : r.usages) {
                if (u.level != levelId || u.category != category || !u.resolved.empty() || u.lead >= r.leadFrames) continue;
                if (u.hash != tasInputsHash(best, static_cast<size_t>(u.end))) continue;  // (another run: not this one)
                adviceBoard->addApply(r.config.key, u.frame, memory->numberOf(r.config.key), static_cast<int64_t>(r.leadFrames - u.lead) * 1000 / 120);
                ++applying;
            }
        }
        if (applying > 0) say("Configurations améliorées à appliquer d'abord : " + std::to_string(applying));
    }

    // Round after round (a single one without --until-stopped), each from the best run so far.
    const fs::path file = tasFilePath(levelId, category, root);
    const int64_t seedMs = bestMs;
    int round = 0, improvements = 0;
    std::string lastWhy;
    std::atomic<int64_t> bestAtomic{bestMs};  // read by the search's threads (onRun)
    bool writeFailed = false;
    // 2.109 (docs/TAS.md « Meilleure course »): the leading candidate — the run the essayeurs compute that gives the
    // earliest finish (an arrival at a section's end not re-joined: its estimate; a lead of the trajectories or of an
    // advice; a whole run verified: its time) — and the best time of each section (the theoretical potential). Its
    // replay (inputs and way) written next to the progress file by the map's thread when it changes.
    struct CandidateBox {
        std::mutex m;
        std::vector<InputFrame> run;
        TasCandidate info;
        bool dirty = false;
        std::vector<TasSectionBest> bests;
        bool bestsDirty = false;
    } cand;
    std::atomic<int> roundNow{0};
    auto offerCandidate = [&](const std::vector<InputFrame>& run, size_t sections, float clock, float estimate, bool verified, const std::string& source) {
        if (run.empty() || !(estimate > 0.0f) || estimate > 1.0e5f) return;
        const int64_t est = clockMs(estimate);
        if (!verified && bestAtomic.load() > 0 && est > bestAtomic.load()) return;  // (behind the best run: not ahead of anything)
        std::lock_guard<std::mutex> l(cand.m);
        if (cand.info.seq > 0) {
            // (earlier finish; the same, verified; or the same line further on, as early: it progresses)
            const bool extends = run.size() > cand.run.size() && std::equal(cand.run.begin(), cand.run.end(), run.begin()) && est <= cand.info.estimateMs + 50;
            const bool better = est < cand.info.estimateMs || (verified && !cand.info.verified && est <= cand.info.estimateMs) || extends;
            if (!better || (run == cand.run && verified == cand.info.verified)) return;
        }
        cand.run = run;
        TasCandidate& k = cand.info;
        ++k.seq;
        k.sections = static_cast<int>(sections);
        k.clockMs = clock > 0.0f ? clockMs(clock) : 0;
        k.estimateMs = est;
        k.verified = verified;
        k.source = source;
        k.at = tasIsoUtc(tasNowMs());
        k.splits.clear();
        cand.dirty = true;
    };
    // 2.114 (docs/TAS.md « L'assemblage des meilleures sections », tools/tas/Assembly.h): the runs the training plays —
    // the seed run, the guides, the memory's runs of this pair, every run verified, the branch's, the arrivals of the
    // search and its early arrivals (whole or through their first sections) — in a pool; after each round, and when a
    // section's best time improves (at most once a minute, on one thread), the fastest run made of their sections is
    // assembled (equal states at a boundary, or a raccord), played from the load, then verified like any run (source
    // « assembly »). --no-assembly: off (A/B).
    const bool assemblyOn = !flag("--no-assembly");
    const bool researchOn = flag("--research");  // 2.115 (docs/TAS.md « La recherche depuis une avance »): off by default in a training (no gain measured for its cost)
    const bool midJoinsOn = flag("--mid-joins");  // 2.115 (docs/TAS.md « Les jointures en cours de section »): off by default (nothing converted)
    tas::Assembly assembly(content, *level, category);
    // 2.115: --assembly-dump <folder>: each run the pool takes, written there as a replay of its inputs (« NNNN_source_sections.cprz »),
    // to study the pool again with --assemble (docs/TAS.md « Mesure de l'assemblage par recherche »).
    const std::string assemblyDump = value("--assembly-dump", "");
    std::atomic<int> dumped{0};
    auto pool = [&, hash = fp->hash](const std::vector<InputFrame>& run, const std::string& source, size_t sections, float clock) {
        if (!assemblyOn || !assembly.add(run, source, sections, clock) || assemblyDump.empty()) return;
        ReplayData d;
        d.levelId = levelId;
        d.levelHash = hash;
        d.attemptId = makeUuidV4();
        d.seed = levelSeed(levelId);
        d.keysPerSlot = true;
        d.inputs = run;
        d.frames.push_back(ReplayFrame{});
        char name[96];
        std::snprintf(name, sizeof name, "%04d_%s_%zu.cprz", dumped++, source.c_str(), sections);
        std::error_code ec;
        fs::create_directories(Paths::fromUtf8(assemblyDump), ec);
        FileUtil::writeBinary(Paths::fromUtf8(assemblyDump) / name, d.encode());
    };
    struct AssemblyRunner {
        std::mutex m;
        std::condition_variable cv;
        bool want = false, busy = false, quit = false;
        int threads = 1;
        double budget = 10.0;
        std::thread t;
    } assemblyRunner;
    std::atomic<int64_t> assemblyPokedAt{-60000};
    // A call of the assembly asked (the largest of the threads and budgets asked meanwhile).
    auto pokeAssembly = [&](int threads, double budget) {
        if (!assemblyOn) return;
        std::lock_guard<std::mutex> l(assemblyRunner.m);
        assemblyRunner.threads = assemblyRunner.want ? std::max(assemblyRunner.threads, threads) : threads;
        assemblyRunner.budget = assemblyRunner.want ? std::max(assemblyRunner.budget, budget) : budget;
        assemblyRunner.want = true;
        assemblyRunner.cv.notify_all();
    };
    // ... during a round: one thread, a short budget, at most once a minute.
    auto pokeAssemblySoon = [&] {
        const int64_t now = training.elapsed();
        int64_t last = assemblyPokedAt.load();
        if (now - last < 60000 || !assemblyPokedAt.compare_exchange_strong(last, now)) return;
        pokeAssembly(1, 10.0);
    };
    if (assemblyOn) {
        if (!opt.seedRun.empty()) pool(opt.seedRun, "seed", 0, 0.0f);
        for (const auto& g : guideRuns) pool(g, "guide", 0, 0.0f);
        if (memory) {
            // The runs the memory's configurations of this pair were learned on (memory_runs/), the latest 16.
            const std::string mf = value("--memory", "");
            const fs::path memoryFile = mf.empty() ? Paths::userDir() / "tas" / "memory.json" : Paths::fromUtf8(mf);
            std::vector<uint64_t> seen;
            std::vector<tas::Remembered> here = memory->all();
            std::stable_sort(here.begin(), here.end(), [](const tas::Remembered& a, const tas::Remembered& b) { return a.learnedAt > b.learnedAt; });
            for (const tas::Remembered& r : here) {
                if (r.level != levelId || r.category != category || r.runHash == 0 || seen.size() >= 16) continue;
                if (std::find(seen.begin(), seen.end(), r.runHash) != seen.end()) continue;
                seen.push_back(r.runHash);
                std::vector<InputFrame> run;
                std::string why;
                if (tas::readSeedReplay(Paths::toUtf8(tasMemoryRunFile(memoryFile, r.runHash)), levelId, run, why)) pool(run, "memory", 0, 0.0f);
            }
        }
        training.edit([](TasProgress& p) { p.assembly.on = true; });
    }
    auto sectionTime = [&](size_t s, float seconds, const std::string& source) {
        if (!(seconds > 0.0f) || s >= 64) return;
        const int64_t ms = clockMs(seconds);
        {
            std::lock_guard<std::mutex> l(cand.m);
            if (cand.bests.size() <= s) cand.bests.resize(s + 1);
            TasSectionBest& b = cand.bests[s];
            if (b.ms > 0 && ms >= b.ms) return;
            b.ms = ms;
            b.source = source;
            b.round = roundNow.load();
            cand.bestsDirty = true;
        }
        if (roundNow.load() > 0) pokeAssemblySoon();  // (a section's best improved: the assembly, soon)
    };
    opt.onArrival = [&](const std::vector<InputFrame>& run, size_t sections, float clock, float finish, const std::string& source) {
        offerCandidate(run, sections, clock, finish, false, source);
        pool(run, "arrival", sections, clock);
    };
    opt.onSectionTime = sectionTime;
    // The best run the training starts from (verified: it is the TAS or the run so far's best): the first candidate.
    if (!best.empty() && bestMs > 0) {
        offerCandidate(best, 0, static_cast<float>(bestMs) / 1000.0f, static_cast<float>(bestMs) / 1000.0f, true, "best");
        int64_t prev = 0;
        for (size_t k = 0; k <= seedSplitsMs.size(); ++k) {
            const int64_t at = k < seedSplitsMs.size() ? seedSplitsMs[k] : bestMs;
            if (at > prev) sectionTime(k, static_cast<float>(at - prev) / 1000.0f, "best");
            prev = at;
        }
    }
    {
        // A lead of the trajectories, of an advice: as far as its sections, ahead of the best run there.
        auto lead = opt.onLead;
        opt.onLead = [&, lead](const std::vector<InputFrame>& prefix, size_t through, float ahead, const std::string& how) {
            if (lead) lead(prefix, through, ahead, how);
            const int64_t b = bestAtomic.load();
            if (b > 0) offerCandidate(prefix, through, 0.0f, static_cast<float>(b) / 1000.0f - ahead, false, how.rfind("conseil", 0) == 0 ? "advice" : "trajectory");
            // (2.114: an early arrival that does not carry to the exit: a prefix for the assembly, its clock there estimated)
            float at = 0.0f;
            {
                std::lock_guard<std::mutex> l(training.m);
                if (through >= 1 && through - 1 < training.p.bestSplits.size()) at = static_cast<float>(training.p.bestSplits[through - 1]) / 1000.0f - ahead;
            }
            pool(prefix, "lead", through, at);
        };
    }
    // The TAS's network (docs/TAS.md « Le réseau de neurones »): --value guides the beam with it (order, moves; never a
    // pruning) and learns online, --value-learn only learns, --no-value-learn keeps it as it is; its line in the
    // progress file whenever the pair has one.
    const std::unique_ptr<tas::ValueSystem> valueSys =
        tas::attachValue(opt, valueSetup, flag("--value"), (flag("--value") || flag("--value-learn")) && !flag("--no-value-learn"));
    if (valueSys) training.addRefresh([vs = valueSys.get()](TasProgress& p) { p.value = tas::valueStatusOf(*vs); });
    // A run verified (by the normal replay playback) and, when faster than the best, written —
    // never before its verification. On the verifier's thread (or after it has drained).
    auto keep = [&](const Verifier::Job& job) {
        training.edit([](TasProgress& p) { p.verifying = true; });
        const tas::Verified v = tas::recordAndVerify(content, *level, *fp, category, job.run, training.explored.load());
        std::lock_guard<std::mutex> l(keepMutex);
        auto done = [&] {
            // The candidate dealt with: shown no more unless a faster one waits.
            int64_t c = job.clockMs;
            training.candidateMs.compare_exchange_strong(c, 0);
            training.edit([](TasProgress& p) { p.verifying = false; });
        };
        if (!v.ok) {
            lastWhy = v.why;
            say("Course refusée à la vérification : " + v.why + ". Rien n'est écrit.");
            if (adviceBoard) adviceBoard->verdict(job.source, job.clockMs, "refused");
            return done();
        }
        // (2.114: a whole run verified, kept or beaten: the assembly's pool)
        pool(job.run, job.source.empty() ? std::string("verified") : job.source, v.record.splits.size() + 1, static_cast<float>(v.record.timeMs) / 1000.0f);
        if (bestMs > 0 && v.record.timeMs >= bestMs) {
            if (adviceBoard) adviceBoard->verdict(job.source, job.clockMs, "beaten");
            return done();
        }
        {
            // Never through a wall: a run where Nova is inside a solid (a physics bug) is not written.
            tas::Course ccourse(*level, content, category);
            tas::Sim csim(content, *level, ccourse, category);
            if (const float at = csim.clipAt(job.run); at >= 0.0f) {
                char why[240];
                std::snprintf(why, sizeof why, "Course refusée : Nova passe à travers un solide à %.3f s (%s), en (%.1f, %.1f) tuiles. Rien n'est écrit.",
                              static_cast<double>(at), formatRunTime(v.record.timeMs).c_str(), static_cast<double>(csim.clipPos.x / 16.0f),
                              static_cast<double>(csim.clipPos.y / 16.0f));
                say(why);
                if (director) director->think(tas::Thought{"verify", "clip", {static_cast<double>(at), static_cast<double>(v.record.timeMs) / 1000.0}, job.source});
                if (adviceBoard) adviceBoard->verdict(job.source, job.clockMs, "refused");
                return done();
            }
        }
        char line[300];
        std::snprintf(line, sizeof line, "Vérifiée par la lecture normale des replays : %s (%lld ms), morts %d, dégâts %d, collectibles %d/%d, %lld essais simulés.",
                      formatRunTime(v.record.timeMs).c_str(), static_cast<long long>(v.record.timeMs), v.record.deaths, v.record.damageTaken,
                      v.record.collectibles, v.record.totalCollectibles, static_cast<long long>(v.record.explored));
        say(line);
        if (director) director->think(tas::Thought{"verify", "verified", {static_cast<double>(v.record.timeMs) / 1000.0}, job.source});
        {
            // 2.109: a whole run verified: a candidate at its time, and the time of each of its sections.
            const size_t n = v.record.splits.size() + 1;
            offerCandidate(job.run, n, static_cast<float>(v.record.timeMs) / 1000.0f, static_cast<float>(v.record.timeMs) / 1000.0f, true, job.source);
            int64_t prev = 0;
            for (size_t k = 0; k < n; ++k) {
                const int64_t at = k < v.record.splits.size() ? v.record.splits[k].timeMs : v.record.timeMs;
                if (at > prev) sectionTime(k, static_cast<float>(at - prev) / 1000.0f, job.source);
                prev = at;
            }
        }
        best = job.run;
        bestMs = v.record.timeMs;
        bestAtomic = bestMs;
        if (valueSys) valueSys->setBest(best), valueSys->offerWhole(best);  // (a verified run: the network learns its every state)
        if (seedMs > 0) ++improvements;  // faster than the run it started from
        // A faster run of the same level and simulation already in the file is kept.
        if (auto old = readTasFile(file); old && old->levelHash == fp->hash && old->simVersion == kSimulationVersion && old->timeMs <= v.record.timeMs) {
            say("Le fichier garde sa course, plus rapide ou égale (" + formatRunTime(old->timeMs) + ").");
        } else {
            TasRecord r = v.record;
            r.guidedBy = guidedBy;
            if (!FileUtil::writeBinary(tasReplayPath(r, root), v.bytes) || !writeTasFile(file, r)) {
                writeFailed = true;
                training.stop = true;
                say("Écriture impossible dans " + Paths::toUtf8(file.parent_path()));
                return done();
            }
            say("Écrit : " + Paths::toUtf8(file));
        }
        if (adviceBoard) adviceBoard->verdict(job.source, job.clockMs, "kept");
        const std::vector<int64_t> splits = splitsAt(v.record.splits, cpIds);
        training.edit([&](TasProgress& p) {
            p.bestMs = bestMs;
            p.bestSplits = splits;
            p.bestSource = job.source;
            p.improvements = improvements;
            p.bestElapsedMs = training.elapsed();
            p.bestExplored = training.explored.load();
        });
        done();
    };
    Verifier verifier;
    verifier.check = keep;
    verifier.start();
    if (adviceArm) {
        // 2.106 (docs/TAS.md « Priorités dans une arène »): what a Target advice's worker needs — the best run
        // verified now, the verification of a faster run (like any other: source « advice »), the log.
        tas::AdviceArm::TargetEnv env;
        env.content = &content;
        env.level = &*level;
        env.category = category;
        env.best = [&] {
            std::lock_guard<std::mutex> l(keepMutex);
            return best;
        };
        env.submit = [&](const std::vector<InputFrame>& run, float clock) {
            const int64_t c = clockMs(clock), b = bestAtomic.load();
            if (b > 0 && c >= b) return;
            verifier.submit(run, c, "advice");
        };
        env.log = [&](const std::string& line) { say(line); };
        env.stopped = [&] { return training.stop.load(); };
        env.onLead = [&](const std::vector<InputFrame>& prefix, size_t through, float lead, const std::string& how) {
            if (opt.onLead) opt.onLead(prefix, through, lead, how);
        };
        env.seed = baseSeed;
        env.beam = opt.beam;
        adviceArm->setTargetEnv(std::move(env));
    }
    // 2.104 (docs/TAS.md « La carte du TAS »): the map of the training on a thread of its own — the
    // best run studied when it changes (its census, its path in the runs' file), the spots searched
    // put in the progress file every second.
    std::atomic<bool> mapDone{false};
    std::thread mapThread;
    // 2.109: the candidate written when it changed — played from the load (its way every 4 steps, its checkpoints),
    // its replay next to the progress file (written whole, then renamed), its facts in the progress file.
    std::unique_ptr<tas::Course> candCourse;
    std::unique_ptr<tas::Sim> candSim;
    auto writeCandidate = [&] {
        std::vector<InputFrame> run;
        TasCandidate info;
        std::vector<TasSectionBest> bests;
        bool runChanged = false, bestsChanged = false;
        {
            std::lock_guard<std::mutex> l(cand.m);
            if (cand.dirty) run = cand.run, info = cand.info, runChanged = true, cand.dirty = false;
            if (cand.bestsDirty) bests = cand.bests, bestsChanged = true, cand.bestsDirty = false;
        }
        if (runChanged && !run.empty()) {
            if (!candSim) {
                candCourse = std::make_unique<tas::Course>(*level, content, category);
                candSim = std::make_unique<tas::Sim>(content, *level, *candCourse, category);
            }
            tas::Sim& sim = *candSim;
            const tas::RunStudy g = sim.study(run);
            const size_t cps = candCourse->sectionEnds().empty() ? 0 : candCourse->sectionEnds().size() - 1;
            info.splits.clear();
            for (size_t k = 0; k < g.ends.size() && k < cps; ++k) info.splits.push_back(clockMs(g.clockAt[std::min(g.ends[k], g.clockAt.size() - 1)]));
            ReplayData d;
            d.levelId = levelId;
            d.levelHash = fp->hash;
            d.attemptId = makeUuidV4();
            d.seed = levelSeed(levelId);
            d.keysPerSlot = true;
            d.inputs = run;
            sim.arena().restore(sim.origin());
            for (size_t i = 0; i <= run.size(); ++i) {
                if (i % 4 == 0) {
                    const Player& pl = sim.world().player();
                    ReplayFrame f;
                    f.x = pl.feet().x, f.y = pl.feet().y;
                    f.state = static_cast<uint8_t>(pl.state());
                    f.health = static_cast<uint8_t>(std::clamp(pl.health, 0, 255));
                    d.frames.push_back(f);
                }
                if (i < run.size()) sim.arena().step(run[i]);
            }
            const float end = sim.world().timer().elapsed();
            sim.arena().restore(sim.origin());
            d.durationMs = static_cast<uint32_t>(clockMs(end));
            if (info.clockMs <= 0) info.clockMs = clockMs(end);
            info.sections = std::max<int>(info.sections, static_cast<int>(g.ends.size()));
            const fs::path file = tasCandidateFileFor(training.progressFile), tmp = file.string() + ".tmp";
            std::error_code ec;
            if (FileUtil::writeBinary(tmp, d.encode())) fs::rename(tmp, file, ec);
            info.leadMs = bestAtomic.load() > 0 ? bestAtomic.load() - info.estimateMs : 0;
        }
        if (runChanged || bestsChanged) {
            std::lock_guard<std::mutex> l(training.m);
            if (runChanged) training.p.candidate = info;
            if (bestsChanged) training.p.sectionBests = bests;
        }
    };
    if (portfolio && !training.progressFile.empty()) {
        mapThread = std::thread([&] {
            tas::MapExport map(content, *level, category, portfolio->trajectory().options());
            if (!seedRun.empty()) map.setStart(seedRun, seedMs);
            int64_t runsSeq = 0;
            const fs::path runsFile = tasRunsFileFor(training.progressFile);
            while (!mapDone.load()) {
                std::vector<InputFrame> b;
                int64_t bm = 0;
                {
                    std::lock_guard<std::mutex> l(keepMutex);
                    b = best;
                    bm = bestMs;
                }
                if (!b.empty() && map.setBest(b, bm)) FileUtil::writeTextAtomic(runsFile, map.runs(++runsSeq).toJson().dump() + "\n");
                std::vector<tas::TrajectorySpot> reports = portfolio->trajectory().spotsSnapshot();
                if (adviceArm) {
                    const std::vector<tas::TrajectorySpot> more = adviceArm->spots();
                    reports.insert(reports.end(), more.begin(), more.end());
                }
                TasProgress m;
                map.fill(m, reports);
                {
                    std::lock_guard<std::mutex> l(training.m);
                    training.p.anchors = std::move(m.anchors);
                    training.p.spots = std::move(m.spots);
                    training.p.sectionSpots = std::move(m.sectionSpots);
                    training.p.runsSequence = runsSeq;
                }
                writeCandidate();
                for (int k = 0; k < 10 && !mapDone.load(); ++k) std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        });
    }
    struct MapStop {
        std::atomic<bool>& done;
        std::thread& t;
        ~MapStop() {
            done = true;
            if (t.joinable()) t.join();
        }
    } mapStop{mapDone, mapThread};
    opt.roundEnd = adviceBoard ? &adviceBoard->roundBreak : &leadBreak;
    int focusAdvice = 0;      // 2.106: an advice « Concentrer les essayeurs ici » taken by this round (its id)
    int64_t focusFrom = 0;    // ...and the best time then
    int spliceAdvice = 0;     // an advice « raccorder la course de départ » taken by this round (its id)
    int64_t spliceFrom = 0;   // ...and the best time then
    opt.onRun = [&](const std::vector<InputFrame>& run, float clock, const std::string& source) {
        const int64_t c = clockMs(clock), b = bestAtomic.load();
        if (b > 0 && c >= b) return;
        verifier.submit(run, c, source);
    };
    // A run's inputs as a replay of this level (--realign-out).
    auto writeInputs = [&](const std::string& path, const std::vector<InputFrame>& run) {
        ReplayData d;
        d.levelId = levelId;
        d.levelHash = fp->hash;
        d.attemptId = makeUuidV4();
        d.seed = levelSeed(levelId);
        d.keysPerSlot = true;
        d.inputs = run;
        d.frames.push_back(ReplayFrame{});
        return FileUtil::writeBinary(Paths::fromUtf8(path), d.encode());
    };
    // The phase realignment (docs/TAS.md « Le réalignement de phase »): runs whose arrival at a
    // section's end is EARLIER than another's are continued with the other runs' next sections,
    // after the waits that put the world back in phase; a faster run is verified and written like
    // any other. The sources: the best run, the guides of this version, every --phase-source
    // replay (read again at each round: another training's best file, a branch's...).
    tas::PhaseOptions po;
    po.maxWait = static_cast<float>(std::clamp(std::atof(value("--phase-wait", "8").c_str()), 0.1, 30.0));
    po.keep = std::clamp(std::atoi(value("--phase-keep", "3").c_str()), 1, 16);
    po.minWait = static_cast<float>(std::clamp(std::atof(value("--phase-min-wait", "0.5").c_str()), 0.0, 30.0));
    if (flag("--phase-trace")) po.trace = [&](const std::string& line) { say(line); };
    const auto elements = tas::periodicElements(*level);
    std::vector<std::string> phaseFiles;
    for (size_t i = 2; i + 1 < args.size(); ++i)
        if (args[i] == "--phase-source") phaseFiles.push_back(args[i + 1]);
    struct PhaseSrc {
        std::vector<InputFrame> run;
        std::string name;
    };
    // `runs` realigned: the leads given (none: every lead among them), until `budget` seconds.
    auto realignRuns = [&](const std::vector<PhaseSrc>& runs, std::vector<tas::PhaseLead> leads, double budget) {
        tas::Course course(*level, content, category);
        // One Sim per thread of the search (the leads are realigned in parallel).
        std::vector<std::unique_ptr<tas::Sim>> own;
        for (int t = 0; t < std::max(1, opt.threads); ++t) own.push_back(std::make_unique<tas::Sim>(content, *level, course, category));
        std::vector<tas::Sim*> sims;
        for (auto& s : own) sims.push_back(s.get());
        tas::Sim& sim = *own.front();
        std::vector<tas::RunStudy> studies;
        for (const PhaseSrc& r : runs) studies.push_back(sim.study(r.run));
        std::vector<const tas::RunStudy*> sources;
        for (const tas::RunStudy& g : studies) sources.push_back(&g);
        if (leads.empty()) leads = tas::phaseLeads(sources, course.sectionEnds().size(), 0.1f);
        for (tas::PhaseLead& l : leads)
            if (l.lead <= 0.0f && l.through > 0)  // (a lead given: its advance on the sources that finish, for the log)
                for (const tas::RunStudy* g : sources)
                    if (g->finishes() && l.through <= g->ends.size() && l.through <= studies[l.source].ends.size())
                        l.lead = std::max(l.lead, g->splitAt(l.through - 1) - studies[l.source].splitAt(l.through - 1));
        if (leads.empty()) {
            say("Réalignement de phase : aucune arrivée en avance à garder");
            return tas::PhaseSplice{};
        }
        const auto t0 = std::chrono::steady_clock::now();
        const auto until = t0 + std::chrono::milliseconds(static_cast<int64_t>(budget * 1000.0));
        auto over = [&] { return training.stop.load() || std::chrono::steady_clock::now() >= until; };
        const tas::PhaseSplice ps = tas::phaseSplice(sims, sources, elements, leads, po, over, [&](const tas::PhaseLead& l, const tas::PhaseRun& r) {
            training.explored += r.tried;
            char line[300];
            std::snprintf(line, sizeof line, "Réalignement après la section %zu (%s, %.3f s au chrono, %.3f s d'avance) : %s, %lld essais", l.through,
                          runs[l.source].name.c_str(), static_cast<double>(studies[l.source].splitAt(l.through - 1)), static_cast<double>(l.lead),
                          r.found ? formatRunTime(clockMs(r.clock)).c_str() : "aucune course", static_cast<long long>(r.tried));
            say(line);
            for (size_t k = 0; k < r.sections.size(); ++k) {
                const tas::PhaseSection& p = r.sections[k];
                std::snprintf(line, sizeof line, "  section %zu : %s, attente %.3f s (%d endroit(s)), arrivée %.3f s (la source : %.3f s), période rencontrée %.2f s",
                              l.through + k + 1, runs[static_cast<size_t>(p.source)].name.c_str(), p.wait / 120.0, p.waits, static_cast<double>(p.arrival),
                              static_cast<double>(p.sourceArrival), static_cast<double>(p.periodMet));
                say(line);
            }
            if (r.found) opt.onRun(r.run, r.clock, "phase");
        });
        char line[200];
        std::snprintf(line, sizeof line, "Réalignement de phase : %d avance(s) réalignée(s) en %.0f s, la plus rapide %s", ps.leads,
                      std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(),
                      ps.run.found ? formatRunTime(clockMs(ps.run.clock)).c_str() : "aucune");
        say(line);
        verifier.drain();
        return ps;
    };
    // The sources of a round's phase splice: the best run, the exact guides, the --phase-source files now.
    auto phaseSources = [&](const std::vector<PhaseSrc>& more) {
        std::vector<PhaseSrc> runs;
        if (!best.empty()) runs.push_back({best, "la meilleure course"});
        for (size_t k = 0; k < guideRuns.size(); ++k) runs.push_back({guideRuns[k], "le guide " + std::to_string(k + 1)});
        for (const std::string& f : phaseFiles) {
            std::vector<InputFrame> r;
            std::string why;
            if (tas::readSeedReplay(f, levelId, r, why)) runs.push_back({std::move(r), Paths::toUtf8(Paths::fromUtf8(f).filename())});
        }
        for (const PhaseSrc& m : more) runs.push_back(m);
        return runs;
    };
    // --realign <replay>: that replay's first sections (through each of its sections in turn, or
    // --realign-through <n>) kept, the rest realigned on the sources; --realign-out <file>: the
    // fastest run found, faster than the best or not (a branch can start from it).
    if (std::string ra = value("--realign", ""); !ra.empty()) {
        std::vector<InputFrame> lead;
        std::string why;
        if (!tas::readSeedReplay(ra, levelId, lead, why)) return finish(TasPhase::Failed, "Course à réaligner refusée : " + why, 2);
        std::vector<PhaseSrc> runs = phaseSources({});
        runs.push_back({lead, "la course réalignée"});
        for (size_t i = 2; i + 1 < args.size(); ++i)
            if (args[i] == "--realign-source") {
                std::vector<InputFrame> r;
                if (!tas::readSeedReplay(args[i + 1], levelId, r, why)) return finish(TasPhase::Failed, "Source refusée (" + args[i + 1] + ") : " + why, 2);
                runs.push_back({std::move(r), Paths::toUtf8(Paths::fromUtf8(args[i + 1]).filename())});
            }
        size_t reached = 0;
        {
            tas::Course course(*level, content, category);
            tas::Sim sim(content, *level, course, category);
            tas::throughSections(sim, lead, reached);
        }
        const size_t sections = tas::Course(*level, content, category).sectionEnds().size();
        std::vector<tas::PhaseLead> leads;
        const size_t leadIndex = runs.size() - 1 - static_cast<size_t>(std::count(args.begin(), args.end(), std::string("--realign-source")));
        if (const int n = std::atoi(value("--realign-through", "0").c_str()); n > 0) leads.push_back({leadIndex, static_cast<size_t>(n), 0.0f});
        else
            for (size_t n = 1; n <= reached && n < sections; ++n) leads.push_back({leadIndex, n, 0.0f});
        const tas::PhaseSplice ps = realignRuns(runs, leads, 1.0e9);
        if (const std::string outFile = value("--realign-out", ""); !outFile.empty()) {
            if (ps.run.found) {
                writeInputs(outFile, ps.run.run);
            } else if (ps.furthest.partialSections > 0) {
                // Nothing finished: the way realigned the furthest (a branch can start from it).
                writeInputs(outFile, ps.furthest.partial);
                char line[200];
                std::snprintf(line, sizeof line, "Réalignement : aucune course entière ; la plus avancée, jusqu'à la fin de la section %zu (%.3f s au chrono), écrite dans %s",
                              ps.furthest.partialSections, static_cast<double>(ps.furthest.partialClock), outFile.c_str());
                say(line);
            }
        }
        if (!untilStopped) {
            verifier.stop();
            if (writeFailed) return finish(TasPhase::Failed, "Écriture impossible dans " + Paths::toUtf8(file.parent_path()), 1);
            return finish(TasPhase::Stopped, ps.run.found ? "Réalignement : " + formatRunTime(clockMs(ps.run.clock)) : std::string("Réalignement : aucune course"), 0);
        }
    }
    // 2.118 (tools/tas/Wait.h, docs/TAS.md « Les attentes devant un mécanisme »): where the best run waits before a
    // mechanism (a receptor, a lever, a door, a moving platform), the earliest frames where the key that opens it does,
    // and the candidates built from them: a faster one verified at once (source "wait"), the others the ways through the
    // section that a round searches from (SearchOptions::waitLeads). --no-waits: off (the A/B), --waits: on.
    const bool waitsOn = flag("--waits") || !flag("--no-waits");
    constexpr float kWaitFocus = 1.0f;  // s: a shorter wait is said, never given a round
    constexpr int kWaitRounds = 2;      // rounds given to the same wait (its mechanism in its section) at most
    struct WaitPlan {
        int section = -1;  // 0-based: the section the leads start in (the press's)
        std::string key, what;
        float seconds = 0.0f;
        std::vector<tas::SearchOptions::WaitLead> leads;
        std::string source = "wait";  // 2.119: "arena": a round on an arena (planArenas), its fight planned
        float planSeconds = -1.0f;    // 2.119: an arena: the fight planned clears it in this long
    };
    auto waitKind = [](tas::MechanismWait::Kind k) -> std::string {
        switch (k) {
            case tas::MechanismWait::Kind::Receptor: return "receptor";
            case tas::MechanismWait::Kind::Lever: return "lever";
            case tas::MechanismWait::Kind::Arena: return "arena";
            case tas::MechanismWait::Kind::Platform: return "platform";
            default: return "door";
        }
    };
    // The waits of `run`, said (the log, the director's thoughts); the longest one a key acts on (and `skip` does not
    // refuse) probed and its candidates made; `out`: a folder to write each candidate in (empty: none).
    auto planWaits = [&](tas::Sim& sim, const std::vector<InputFrame>& run, const std::function<bool(const std::string&)>& skip,
                         const std::string& out) -> std::optional<WaitPlan> {
        const auto t0 = std::chrono::steady_clock::now();
        const tas::RunStudy g = sim.study(run);
        if (!g.finishes()) return std::nullopt;
        tas::WaitStudy ws = tas::studyWaits(sim, run, g);
        std::optional<WaitPlan> plan;
        int64_t steps = 0;
        int seen = 0;
        auto sectionOf = [&](size_t f) {
            int s = 0;
            while (static_cast<size_t>(s) < g.ends.size() && g.ends[static_cast<size_t>(s)] <= f) ++s;
            return std::min(s, std::max(0, static_cast<int>(g.ends.size()) - 1));
        };
        auto clockOf = [&](size_t f) { return static_cast<double>(g.clockAt[std::min(f, g.clockAt.size() - 1)]); };
        for (tas::MechanismWait& w : ws.waits) {
            if (w.kind == tas::MechanismWait::Kind::Arena) continue;  // (a fight, not a wait: the course measures it)
            char line[400];
            std::snprintf(line, sizeof line, "Attente : la meilleure course attend %.3f s (de %.3f à %.3f s, section %d, x %.0f) : %s, ouvert à %.3f s", static_cast<double>(w.seconds),
                          static_cast<double>(w.clockFrom), static_cast<double>(w.clockTo), w.section + 1, static_cast<double>(w.feet.x), w.describe().c_str(),
                          static_cast<double>(w.clockActs));
            say(line);
            const std::string what = waitKind(w.kind) + "|" + w.mechanism;
            if (!w.actionable()) {
                if (director && w.seconds >= kWaitFocus && seen++ < 3)
                    director->think(tas::Thought{"observe", "wait_seen", {static_cast<double>(w.seconds), static_cast<double>(w.section + 1)}, what});
                continue;
            }
            if (plan || w.seconds < kWaitFocus || skip(w.key())) continue;
            tas::probeEarliest(sim, run, g, w, &steps);
            if (w.ways.empty()) {
                say("  aucune touche ne l'ouvre plus tôt");
                if (director) director->think(tas::Thought{"observe", "wait_none", {static_cast<double>(w.seconds), static_cast<double>(w.section + 1)}, what});
                continue;
            }
            for (const tas::WaitPress& p : w.ways) {
                std::snprintf(line, sizeof line, "  plus tôt : %s (touche %d) à %.3f s (image %zu), direction (%d, %d), tenue %d image(s) : ouvert à %.3f s",
                              p.power.empty() ? "Interagir" : p.power.c_str(), p.key, clockOf(p.at), p.at, p.dirX, p.dirY, p.hold, clockOf(p.opens));
                say(line);
            }
            const tas::WaitPress& e = w.ways.front();
            const PowerDefinition* pd = e.power.empty() ? nullptr : content.power(e.power);
            const std::string said = what + "|" + (pd ? pd->name : e.power);
            if (director)
                director->think(tas::Thought{"observe", "wait", {static_cast<double>(w.seconds), static_cast<double>(w.section + 1), static_cast<double>(w.clockFrom), clockOf(e.at)}, said});
            const std::vector<tas::WaitCandidate> cands = tas::waitCandidates(sim, g, ws, w, 10, &steps);
            WaitPlan p;
            p.key = w.key();
            p.what = what;
            p.seconds = w.seconds;
            p.section = sectionOf(std::min(e.at, w.from));
            float lead = 0.0f;
            bool gained = false;
            for (size_t k = 0; k < cands.size(); ++k) {
                const tas::WaitCandidate& c = cands[k];
                if (c.joinAt > 0)
                    std::snprintf(line, sizeof line,
                                  "  candidat %zu : la touche à %.3f s, la suite reprise à l'image %zu de la meilleure course depuis l'image %zu après %.3f s d'arrêt (%.3f s d'avance) : %s",
                                  k + 1, clockOf(c.press.at), c.joinAt, c.switchAt, c.pause / 120.0, static_cast<double>(c.lead),
                                  c.clock >= 0.0f ? ("finit en " + formatRunTime(clockMs(c.clock))).c_str() : "ne finit pas plus tôt");
                else
                    std::snprintf(line, sizeof line, "  candidat %zu : la touche à %.3f s, puis les entrées de la meilleure course (la section %d cherchée depuis ses états)", k + 1,
                                  clockOf(c.press.at), p.section + 1);
                say(line);
                if (c.joinAt > 0 && c.clock < 0.0f) {
                    // How far its lead carries: each checkpoint it reaches, against the best run there.
                    const tas::RunStudy cg = sim.study(c.frames);
                    std::string at;
                    for (size_t s = 0; s < cg.ends.size() && s < g.ends.size(); ++s)
                        if (cg.splitAt(s) >= 0.0f && static_cast<int>(s) >= p.section) {
                            char b[64];
                            std::snprintf(b, sizeof b, "%sCP%zu %.3f s (%+.3f)", at.empty() ? "" : ", ", s + 1, static_cast<double>(cg.splitAt(s)),
                                          static_cast<double>(cg.splitAt(s) - g.splitAt(s)));
                            at += b;
                        }
                    say("    points de passage atteints : " + (at.empty() ? std::string("aucun après la section ") + std::to_string(p.section + 1) : at));
                }
                if (!out.empty()) writeInputs(out + "/wait_" + std::to_string(k + 1) + ".cprz", c.frames);
                if (c.clock >= 0.0f) {
                    gained = true;
                    verifier.submit(c.frames, clockMs(c.clock), "wait");
                    if (director)
                        director->think(tas::Thought{"gain", "wait_gain",
                                                     {static_cast<double>(w.seconds), static_cast<double>(w.section + 1), static_cast<double>(c.clock),
                                                      clockOf(c.press.at), static_cast<double>(w.clockActs)},
                                                     said});
                } else if (c.joinAt > 0) {
                    lead = std::max(lead, c.lead);
                    pool(c.frames, "wait", 0, 0.0f);  // (the assembly: its sections, from a state the best run never had)
                }
                p.leads.push_back({p.section, c.frames});
            }
            if (!gained && lead > 0.0f && director)
                director->think(tas::Thought{"decide", "wait_lead", {static_cast<double>(w.seconds), static_cast<double>(p.section + 1), static_cast<double>(lead)}, said});
            plan = std::move(p);
        }
        char line[200];
        std::snprintf(line, sizeof line, "Attentes de la meilleure course : %zu trouvée(s), étudiées en %.1f s (%lld images simulées)", ws.waits.size(),
                      std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), static_cast<long long>(steps));
        say(line);
        return plan;
    };
    // 2.119 (tools/tas/Arena.h, docs/TAS.md « Le planificateur d'arène »): the arenas of the best run — how long each one
    // keeps its doors closed, where the time goes —, and the fight controller from the frame its doors close. A plan that
    // clears it sooner, the best run's rest taken up after it: a faster run verified at once (source "arena"); otherwise,
    // when it clears it kArenaFocus s sooner at least, the round on its section (like a wait's: every essayeur there, its
    // plans offered to the beam as leads, an early arrival at the section's end carried by a branch). --no-arena: off.
    const bool arenasOn = tas::SearchOptions::arenaPlansByDefault.load();
    constexpr float kArenaFocus = 0.5f;  // s: a plan that clears the arena this much sooner at least gets a round
    constexpr int kArenaRounds = 2;      // rounds given to the same arena (its section) at most
    auto orderCode = [](const tas::FightPolicy& p) -> std::string {
        switch (p.order) {
            case tas::FightPolicy::Order::Weakest: return "weakest";
            case tas::FightPolicy::Order::FlyersFirst: return "flyers";
            case tas::FightPolicy::Order::WalkersFirst: return "walkers";
            case tas::FightPolicy::Order::LeftFirst: return "left";
            case tas::FightPolicy::Order::RightFirst: return "right";
            default: return "nearest";
        }
    };
    auto planArenas = [&](tas::Sim& sim, const std::vector<InputFrame>& run, const std::function<bool(const std::string&)>& skip) -> std::optional<WaitPlan> {
        const auto t0 = std::chrono::steady_clock::now();
        const tas::RunStudy g = sim.study(run);
        if (!g.finishes()) return std::nullopt;
        const std::vector<tas::ArenaFight> fights = tas::studyArenas(sim, run);
        std::optional<WaitPlan> plan;
        tas::ArenaPlanner planner;
        int64_t steps = 0;
        int seen = 0;
        for (const tas::ArenaFight& f : fights) {
            if (!f.cleared() || f.lockFrame == 0 || f.lockFrame > run.size() || f.clearFrame <= f.lockFrame) continue;
            say("Arène de la meilleure course : " + tas::describeFight(f));
            const std::string key = "arena:" + std::to_string(f.section) + ":" + f.zone;
            // The controller from the frame the doors closed (each order of the targets).
            sim.arena().restore(sim.origin());
            for (size_t k = 0; k < f.lockFrame; ++k) sim.arena().step(run[k]);
            auto from = sim.take();
            sim.arena().save(*from);
            tas::ArenaPlanOptions po;
            po.horizon = std::clamp(static_cast<int>(std::lround(f.seconds() * 120.0f * 1.25f)), 600, 9000);
            po.keep = 3;
            po.category = category;
            po.deaths = sim.world().stats().deaths;
            po.damage = sim.world().stats().damageTaken;
            const uint32_t held = run[f.lockFrame - 1].held;
            const std::vector<tas::ArenaPlan> plans = planner.propose(sim.arena(), *from, held, po, &steps);
            const bool clears = !plans.empty() && plans.front().cleared;
            const float planSeconds = clears ? plans.front().clock - f.lockClock : -1.0f;
            char line[400];
            if (clears)
                std::snprintf(line, sizeof line, "  le combat planifié depuis la fermeture des portes (%s) la vide en %.3f s (%d cœur(s) perdu(s)) ; la meilleure course : %.3f s",
                              plans.front().policy.name(), static_cast<double>(planSeconds), plans.front().hearts, static_cast<double>(f.seconds()));
            else
                std::snprintf(line, sizeof line, "  le combat planifié depuis la fermeture des portes ne la vide pas (%zu plan(s))", plans.size());
            say(line);
            if (director && seen++ < 3)
                director->think(tas::Thought{"observe", "arena_seen",
                                             {static_cast<double>(f.seconds()), static_cast<double>(f.section + 1), static_cast<double>(f.kills.size()),
                                              static_cast<double>(f.starvedSeconds), static_cast<double>(planSeconds)},
                                             f.zone + "|" + (clears ? orderCode(plans.front().policy) : std::string())});
            if (plan || !clears || skip(key) || planSeconds > f.seconds() - kArenaFocus) {
                sim.give(std::move(from));
                continue;
            }
            WaitPlan p;
            p.source = "arena";
            p.key = key;
            p.what = "arena|" + f.zone;
            p.seconds = f.seconds();
            p.section = f.section;
            p.planSeconds = planSeconds;
            for (const tas::ArenaPlan& pl : plans) {
                if (!pl.cleared || pl.frames.empty()) continue;
                std::vector<InputFrame> cand(run.begin(), run.begin() + static_cast<std::ptrdiff_t>(f.lockFrame));
                cand.insert(cand.end(), pl.frames.begin(), pl.frames.end());
                // The best run's rest taken up after the clear (where Nova is nearest to its state there).
                sim.arena().restore(*from);
                for (const InputFrame& x : pl.frames) sim.arena().step(x);
                const tas::JoinTry j = sim.rejoin(g, f.clearFrame, pl.frames.back().held, g.clock - 0.0005f);
                if (j.ok && j.seedAt < g.frames.size()) {
                    std::vector<InputFrame> whole = cand;
                    const uint32_t h = pl.frames.back().held;
                    whole.insert(whole.end(), g.frames.begin() + static_cast<std::ptrdiff_t>(j.seedAt), g.frames.end());
                    InputFrame& seam = whole[cand.size()];
                    seam.pressed = seam.held & ~h;
                    seam.released = h & ~seam.held;
                    std::snprintf(line, sizeof line, "  combat planifié (%s) puis la suite de la meilleure course : %s", pl.policy.name(),
                                  formatRunTime(clockMs(j.finish)).c_str());
                    say(line);
                    verifier.submit(whole, clockMs(j.finish), "arena");
                    if (director)
                        director->think(tas::Thought{"gain", "arena_gain",
                                                     {static_cast<double>(pl.clock - f.lockClock), static_cast<double>(f.section + 1), static_cast<double>(j.finish),
                                                      static_cast<double>(f.seconds())},
                                                     f.zone});
                }
                pool(cand, "arena", 0, 0.0f);  // (the assembly: its sections, from a state the best run never had)
                p.leads.push_back({f.section, std::move(cand), "arena"});
            }
            plan = std::move(p);
            sim.give(std::move(from));
        }
        char line[200];
        std::snprintf(line, sizeof line, "Arènes de la meilleure course : %zu, étudiées en %.1f s (%lld images simulées)", fights.size(),
                      std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), static_cast<long long>(steps));
        say(line);
        return plan;
    };
    // 2.120 (tools/tas/Platform.h, docs/TAS.md « Les plateformes et l'horloge des zones »): where the best run loses time
    // among a zone's moving platforms (standing to wait for one, fallen and climbing back), and the boarding planner from
    // its state before them (the platforms where their zone's clock puts them). A plan that gets past them sooner, the best
    // run's rest taken up after it: a faster run verified at once (source "platform"); otherwise, when it gets past them
    // kPlatformFocus s sooner at least, the round on its section (like a wait's: every essayeur there, the plans offered to
    // the beam as leads, an early arrival at the section's end carried by a branch). Only with --platform-rounds: measured
    // (docs/TAS.md, the A/B on pyralis_04), it takes every essayeur for a round, its early arrival a branch for the next ones,
    // and gave nothing in 20 minutes while the rounds it replaced did.
    const bool platformsOn = tas::SearchOptions::platformPlansByDefault.load();
    const bool platformRounds = platformsOn && flag("--platform-rounds");
    constexpr float kPlatformSay = 0.25f;   // s lost: a passage said
    constexpr float kPlatformFocus = 0.5f;  // s: lost at least, and a plan that gets past the platforms this much sooner: a round
    constexpr int kPlatformRounds = 2;      // rounds given to the same passage (its zone in its section) at most
    auto planPlatforms = [&](tas::Sim& sim, const std::vector<InputFrame>& run, const std::function<bool(const std::string&)>& skip) -> std::optional<WaitPlan> {
        const auto t0 = std::chrono::steady_clock::now();
        const tas::RunStudy g = sim.study(run);
        if (!g.finishes()) return std::nullopt;
        const tas::PlatformStudy ps = tas::studyPlatforms(sim, run);
        std::vector<const tas::PlatformPassage*> order;
        for (const tas::PlatformPassage& p : ps.passages)
            if (p.lost() >= kPlatformSay) order.push_back(&p);
        std::stable_sort(order.begin(), order.end(), [](const auto* a, const auto* b) { return a->lost() > b->lost(); });
        std::optional<WaitPlan> plan;
        tas::Course pc(*level, content, category);
        tas::BoardingPlanner boarding(pc);
        int64_t steps = 0;
        int seen = 0;
        for (const tas::PlatformPassage* pp : order) {
            const tas::PlatformPassage& p = *pp;
            say("Plateformes de la meilleure course : " + tas::describePassage(p));
            const std::string key = "platform:" + std::to_string(p.section) + ":" + std::to_string(p.zone);
            const std::string what = std::to_string(p.zone) + "|" + (p.boardings.empty() ? std::string() : p.boardings.front().id);
            if (director && seen++ < 3 && p.lost() >= kPlatformFocus)
                director->think(tas::Thought{"observe", "platform_seen",
                                             {static_cast<double>(p.lost()), static_cast<double>(p.section + 1), static_cast<double>(p.waiting), static_cast<double>(p.fallen)},
                                             what});
            if (plan || p.lost() < kPlatformFocus || skip(key)) continue;
            // The run's progress at the passage's end (past the platforms), and where it first fell back.
            std::vector<float> prog;
            sim.arena().restore(sim.origin());
            int wp = 0;
            float past = 0.0f;
            for (size_t k = 0; k <= p.to && k < run.size(); ++k) {
                const tas::Progress pr = sim.measure(wp);
                wp = pr.waypoint;
                prog.push_back(pr.potential);
                past = std::max(past, pr.potential);
                sim.arena().step(run[k]);
            }
            steps += static_cast<int64_t>(p.to);
            const float runPast = g.clockAt[std::min(p.to, g.clockAt.size() - 1)];
            size_t firstLoss = p.from;
            for (size_t k = p.from, top = p.from; k < p.to && k < prog.size(); ++k) {
                if (prog[k] > prog[top]) top = k;
                if (prog[k] < prog[top] - tas::PlatformPassage::kFallPx) {
                    firstLoss = top > 30 ? top - 30 : 1;
                    break;
                }
            }
            WaitPlan w;
            w.source = "platform";
            w.key = key;
            w.what = "platform|" + what;
            w.seconds = p.lost();
            w.section = p.section;
            float bestPast = -1.0f;
            std::vector<size_t> starts{p.from > 120 ? p.from - 120 : 1, std::max<size_t>(1, p.from), std::max<size_t>(1, firstLoss)};
            std::sort(starts.begin(), starts.end());
            starts.erase(std::unique(starts.begin(), starts.end()), starts.end());
            for (const size_t s0 : starts) {
                if (s0 >= run.size()) continue;
                sim.arena().restore(sim.origin());
                for (size_t k = 0; k < s0; ++k) sim.arena().step(run[k]);
                steps += static_cast<int64_t>(s0);
                const tas::Progress here = sim.measure(0);
                int section = 0;
                while (static_cast<size_t>(section) + 1 < pc.sectionEnds().size() && pc.sectionEnds()[static_cast<size_t>(section)] < here.waypoint) ++section;
                const tas::PlatformArea* area = boarding.areaNear(sim.world(), 2000.0f);
                if (!area || section != p.section) continue;
                auto from = sim.take();
                sim.arena().save(*from);
                const std::vector<tas::Plan> plans = boarding.propose(sim.world(), *area, pc.sectionEnds()[static_cast<size_t>(section)], run[s0 - 1].held, opt.plannerBudget);
                for (const tas::Plan& pl : plans) {
                    // Played in the real world: when it is as far along the route as the run past the platforms.
                    sim.arena().restore(*from);
                    int pw = here.waypoint;
                    float at = -1.0f;
                    size_t crossed = 0;
                    for (size_t k = 0; k < pl.frames.size(); ++k) {
                        sim.arena().step(pl.frames[k]);
                        if (sim.broken(here.deaths)) break;
                        const tas::Progress pr = sim.measure(pw);
                        pw = pr.waypoint;
                        if (pr.potential >= past) {
                            at = sim.world().timer().elapsed();
                            crossed = k + 1;
                            break;
                        }
                    }
                    steps += static_cast<int64_t>(crossed > 0 ? crossed : pl.frames.size());
                    if (at < 0.0f) continue;
                    std::vector<InputFrame> cand(run.begin(), run.begin() + static_cast<std::ptrdiff_t>(s0));
                    cand.insert(cand.end(), pl.frames.begin(), pl.frames.end());
                    bestPast = bestPast < 0.0f ? at : std::min(bestPast, at);
                    // The best run's rest taken up after it (where Nova is nearest to her state there).
                    const uint32_t h = pl.frames[crossed - 1].held;
                    const tas::JoinTry j = sim.rejoin(g, p.to, h, g.clock - 0.0005f);
                    steps += j.played;
                    if (j.ok && j.seedAt < g.frames.size()) {
                        std::vector<InputFrame> whole(cand.begin(), cand.begin() + static_cast<std::ptrdiff_t>(s0 + crossed));
                        whole.insert(whole.end(), g.frames.begin() + static_cast<std::ptrdiff_t>(j.seedAt), g.frames.end());
                        InputFrame& seam = whole[s0 + crossed];
                        seam.pressed = seam.held & ~h;
                        seam.released = h & ~seam.held;
                        char line[300];
                        std::snprintf(line, sizeof line, "  plan d'embarquement depuis %.3f s, passé à %.3f s (la course : %.3f s), puis la suite de la meilleure course : %s",
                                      static_cast<double>(g.clockAt[s0]), static_cast<double>(at), static_cast<double>(runPast), formatRunTime(clockMs(j.finish)).c_str());
                        say(line);
                        verifier.submit(whole, clockMs(j.finish), "platform");
                        if (director)
                            director->think(tas::Thought{"gain", "platform_gain",
                                                         {static_cast<double>(runPast - at), static_cast<double>(p.section + 1), static_cast<double>(j.finish)}, what});
                    }
                    if (at + kPlatformFocus <= runPast) {
                        pool(cand, "platform", 0, 0.0f);  // (the assembly: its sections, from a state the best run never had)
                        w.leads.push_back({p.section, std::move(cand), "platform"});
                    }
                }
                sim.give(std::move(from));
            }
            char line[300];
            if (bestPast >= 0.0f)
                std::snprintf(line, sizeof line, "  les plans d'embarquement passent au mieux à %.3f s (la course : %.3f s) ; %zu chemin(s) pour le faisceau", static_cast<double>(bestPast),
                              static_cast<double>(runPast), w.leads.size());
            else
                std::snprintf(line, sizeof line, "  aucun plan d'embarquement ne passe les plateformes (la course : %.3f s)", static_cast<double>(runPast));
            say(line);
            if (w.leads.empty()) continue;
            w.planSeconds = runPast - bestPast;
            plan = std::move(w);
        }
        sim.arena().restore(sim.origin());
        char line[200];
        std::snprintf(line, sizeof line, "Plateformes de la meilleure course : %zu passage(s), %.3f s perdues, étudiées en %.1f s (%lld images simulées)", ps.passages.size(),
                      static_cast<double>(ps.lost()), std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), static_cast<long long>(steps));
        say(line);
        return plan;
    };
    // 2.123 (tools/tas/Route.h, docs/TAS.md « Le graphe de routes »): each section of the best run against the route graph
    // (built from the run's world at the section's start: the places where Nova can stand, joined by the moves found by
    // simulating her physics), and the route planner along its fastest itineraries from the run's state there, played in
    // the real game. A plan that ends the section sooner, the best run's rest taken up after it: a faster run verified at
    // once (source "route"); otherwise, when one ends it kRouteFocus s sooner at least, the round on that section (like a
    // wait's: every essayeur there, the plans offered to the beam as leads, an early arrival carried by a branch).
    const bool routesOn = tas::SearchOptions::routePlansByDefault.load();
    constexpr float kRouteSay = 0.25f;    // s: a graph's itinerary this much faster than the best run is said
    constexpr float kRouteFocus = 0.25f;  // s: a plan that ends the section this much sooner gets a round
    constexpr int kRouteRounds = 2;       // rounds given to the same section at most
    auto planRoutes = [&](tas::Sim& sim, const std::vector<InputFrame>& run, const std::function<bool(const std::string&)>& skip) -> std::optional<WaitPlan> {
        const auto t0 = std::chrono::steady_clock::now();
        const tas::RunStudy g = sim.study(run);
        if (!g.finishes()) return std::nullopt;
        const tas::RouteStudy rs = tas::studyRoutes(sim, g, content);
        std::optional<WaitPlan> plan;
        tas::Course rc(*level, content, category);
        tas::RoutePlanner along(rc);
        int64_t steps = 0;
        float bestGain = 0.0f;
        const tas::RouteSection* seen = nullptr;
        for (const tas::RouteSection& s : rs.sections) {
            say("Graphe des routes : " + tas::describeRouteSection(s));
            if (!s.found || s.mechanism) continue;
            if (s.gap() >= kRouteSay && (!seen || s.gap() > seen->gap())) seen = &s;
        }
        if (director && seen)
            director->think(tas::Thought{"observe", "route_seen",
                                         {static_cast<double>(seen->fastest.seconds()), static_cast<double>(seen->section + 1), static_cast<double>(seen->runSeconds),
                                          static_cast<double>(seen->routes)},
                                         {}});
        for (const tas::RouteSection& s : rs.sections) {
            if (!s.found || s.mechanism || training.stop.load()) continue;
            const std::string key = "route:" + std::to_string(s.section);
            if (skip(key)) continue;
            // The run's state at the section's start (its own frames while Nova is not in control: the intro, a cinematic).
            size_t f0 = g.sectionStart(static_cast<size_t>(s.section));
            sim.arena().restore(sim.origin());
            for (size_t k = 0; k < f0; ++k) sim.arena().step(run[k]);
            auto control = [&] {
                const GameWorld& W = sim.world();
                const PlayerState st = W.player().state();
                return !W.cinematic().active() && W.state() == WorldState::Playing && !W.powerOffer() && st != PlayerState::Hidden && st != PlayerState::Respawn &&
                       st != PlayerState::Dead;
            };
            while (f0 < run.size() && !control()) sim.arena().step(run[f0++]);
            steps += static_cast<int64_t>(f0);
            auto from = sim.take();
            sim.arena().save(*from);
            const tas::Progress here = sim.measure(0);
            const int target = rc.sectionEnds()[static_cast<size_t>(s.section)];
            const uint32_t held = f0 > 0 ? run[f0 - 1].held : 0u;
            const float runEnd = s.clockFrom + s.runSeconds;
            std::shared_ptr<const tas::RouteGraph> graph = tas::routeGraphFor(sim.world(), rc, content, s.section, false);
            const std::vector<tas::RouteGraph::Itinerary> its = graph->alternatives(graph->locate(sim.world().player().feet()), tas::waypointBox(sim.world(), rc, target),
                                                                                  graph->carried(sim.world().player()), 3, tas::RouteStudy::kRatio);
            WaitPlan w;
            w.source = "route";
            w.key = key;
            w.seconds = s.runSeconds;
            w.section = s.section;
            float bestAt = -1.0f;
            for (const tas::RouteGraph::Itinerary& it : its) {
                sim.arena().restore(*from);
                const tas::Plan pl = along.along(sim.world(), *graph, it, target, held, opt.plannerBudget);
                if (pl.frames.empty()) continue;
                // Played in the real game: where it ends the section (a few frames more, the direction held: the copy's arrival
                // is a step before the game's).
                sim.arena().restore(*from);
                int wp = here.waypoint;
                float at = -1.0f;
                size_t crossed = 0;
                InputFrame tail;
                tail.held = pl.frames.back().held & ~tas::keyBit(Action::Jump);
                tail.moveX = pl.frames.back().moveX;
                std::vector<InputFrame> played;
                for (size_t k = 0; k < pl.frames.size() + 30; ++k) {
                    InputFrame f = k < pl.frames.size() ? pl.frames[k] : tail;
                    if (k >= pl.frames.size()) {
                        const uint32_t prev = played.empty() ? held : played.back().held;
                        f.pressed = f.held & ~prev;
                        f.released = prev & ~f.held;
                    }
                    sim.arena().step(f);
                    played.push_back(f);
                    if (sim.broken(here.deaths)) break;
                    const tas::Progress pr = sim.measure(wp);
                    wp = pr.waypoint;
                    if (pr.waypoint > target) {
                        at = sim.world().timer().elapsed();
                        crossed = k + 1;
                        break;
                    }
                }
                steps += static_cast<int64_t>(played.size());
                if (at < 0.0f) continue;
                bestAt = bestAt < 0.0f ? at : std::min(bestAt, at);
                if (at + 0.0005f >= runEnd) continue;
                std::vector<InputFrame> cand(run.begin(), run.begin() + static_cast<std::ptrdiff_t>(f0));
                cand.insert(cand.end(), played.begin(), played.begin() + static_cast<std::ptrdiff_t>(crossed));
                // The best run's rest taken up after it (where Nova is nearest to her state there).
                if (static_cast<size_t>(s.section) + 1 < rc.sectionEnds().size()) {
                    const tas::JoinTry j = sim.rejoin(g, g.ends[static_cast<size_t>(s.section)], played[crossed - 1].held, g.clock - 0.0005f);
                    steps += j.played;
                    if (j.ok && j.seedAt < g.frames.size()) {
                        std::vector<InputFrame> whole = cand;
                        const uint32_t h = played[crossed - 1].held;
                        whole.insert(whole.end(), g.frames.begin() + static_cast<std::ptrdiff_t>(j.seedAt), g.frames.end());
                        InputFrame& seam = whole[cand.size()];
                        seam.pressed = seam.held & ~h;
                        seam.released = h & ~seam.held;
                        char line[300];
                        std::snprintf(line, sizeof line, "  itinéraire du graphe des routes : la section %d finie à %.3f s (la course : %.3f s), puis la suite de la meilleure course : %s",
                                      s.section + 1, static_cast<double>(at), static_cast<double>(runEnd), formatRunTime(clockMs(j.finish)).c_str());
                        say(line);
                        verifier.submit(whole, clockMs(j.finish), "route");
                        if (director)
                            director->think(tas::Thought{"gain", "route_gain", {static_cast<double>(runEnd - at), static_cast<double>(s.section + 1), static_cast<double>(j.finish)}, {}});
                    }
                } else if (sim.atExit()) {
                    // The last section: the plan ends the run.
                    char line[300];
                    std::snprintf(line, sizeof line, "  itinéraire du graphe des routes : la course finie à %.3f s (la meilleure : %.3f s)", static_cast<double>(at),
                                  static_cast<double>(runEnd));
                    say(line);
                    verifier.submit(cand, clockMs(at), "route");
                    if (director) director->think(tas::Thought{"gain", "route_gain", {static_cast<double>(runEnd - at), static_cast<double>(s.section + 1), static_cast<double>(at)}, {}});
                }
                if (at + kRouteFocus <= runEnd) {
                    pool(cand, "route", 0, 0.0f);  // (the assembly: its sections, from a state the best run never had)
                    w.leads.push_back({s.section, std::move(cand), "route"});
                }
            }
            sim.give(std::move(from));
            char line[300];
            if (bestAt >= 0.0f)
                std::snprintf(line, sizeof line, "  section %d : les itinéraires du graphe la finissent au mieux à %.3f s dans le jeu (la course : %.3f s) ; %zu chemin(s) pour le faisceau",
                              s.section + 1, static_cast<double>(bestAt), static_cast<double>(runEnd), w.leads.size());
            else
                std::snprintf(line, sizeof line, "  section %d : aucun itinéraire du graphe ne la finit dans le jeu (la course : %.3f s)", s.section + 1, static_cast<double>(runEnd));
            say(line);
            if (w.leads.empty() || runEnd - bestAt <= bestGain) continue;
            bestGain = runEnd - bestAt;
            w.what = "route|" + std::to_string(s.section + 1);
            w.planSeconds = bestAt - s.clockFrom;
            plan = std::move(w);
        }
        sim.arena().restore(sim.origin());
        char line[200];
        std::snprintf(line, sizeof line, "Graphe des routes de la meilleure course : %zu section(s), étudiées en %.1f s (%lld images simulées)", rs.sections.size(),
                      std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), static_cast<long long>(steps));
        say(line);
        return plan;
    };
    // --waits-report [--waits-out <folder>]: the waits of the best run, probed, their candidates (a faster one verified and
    // written like any run), then nothing else.
    if (flag("--waits-report")) {
        if (best.empty()) return finish(TasPhase::Failed, "Les attentes demandent une course de départ (--seed-replay)", 2);
        tas::Course wcourse(*level, content, category);
        tas::Sim wsim(content, *level, wcourse, category);
        const std::optional<WaitPlan> p = planWaits(wsim, best, [](const std::string&) { return false; }, value("--waits-out", ""));
        verifier.stop();
        if (writeFailed) return finish(TasPhase::Failed, "Écriture impossible dans " + Paths::toUtf8(file.parent_path()), 1);
        return finish(TasPhase::Stopped, p ? "Attentes : " + std::to_string(p->leads.size()) + " candidat(s) pour la section " + std::to_string(p->section + 1)
                                           : std::string("Attentes : aucune qu'une touche ouvre plus tôt"),
                      0);
    }
    // --trajectories (docs/TAS.md « Les trajectoires »): the trajectory optimizer alone on the best
    // run, for --budget minutes (--traj-from / --traj-to <s>: only the places whose clock is within);
    // every place it searched is reported, a faster run verified and written like any other.
    if (flag("--trajectories")) {
        if (best.empty()) return finish(TasPhase::Failed, "Les trajectoires demandent une course de départ (--seed-replay)", 2);
        tas::Course tcourse(*level, content, category);
        std::vector<std::unique_ptr<tas::Sim>> own;
        std::vector<tas::Sim*> sims;
        for (int i = 0; i < std::max(1, opt.threads); ++i) {
            own.push_back(std::make_unique<tas::Sim>(content, *level, tcourse, category));
            sims.push_back(own.back().get());
        }
        tas::TrajectoryOptimizer traj;
        traj.options().fromClock = static_cast<float>(std::atof(value("--traj-from", "0").c_str()));
        traj.options().toClock = static_cast<float>(std::atof(value("--traj-to", "1e9").c_str()));
        traj.options().backKeys = flag("--back-keys");  // (2.116: a power fired turned back — measured, off by default)
        tas::Slice sl;
        sl.best = best;
        sl.bestClock = sims[0]->study(best).clock;
        sl.until = std::chrono::steady_clock::now() + std::chrono::milliseconds(static_cast<int64_t>(opt.budgetSeconds * 1000.0));
        sl.threads = static_cast<int>(sims.size());
        sl.seed = baseSeed;
        sl.stopped = [&] { return training.stop.load(); };
        sl.count = [&](int64_t n) { training.explored += n; };
        sl.log = [&](const std::string& line) { say(line); };
        sl.offer = [&](const std::vector<InputFrame>& run, float clock, const std::string&) { verifier.submit(run, clockMs(clock), "trajectory"); };
        // --traj-out <file>: the early arrival kept the furthest (a branch can commit to it: --branch <file> --branch-through <n>).
        std::vector<InputFrame> leadRun;
        size_t leadThrough = 0;
        float leadSec = 0.0f;
        sl.onLead = [&](const std::vector<InputFrame>& prefix, size_t through, float lead, const std::string&) {
            if (through > leadThrough || (through == leadThrough && lead > leadSec)) leadRun = prefix, leadThrough = through, leadSec = lead;
        };
        const tas::TrajectoryStats st = traj.run(sims, sl);
        if (const std::string out = value("--traj-out", ""); !out.empty() && !leadRun.empty()) {
            writeInputs(out, leadRun);
            char line[300];
            std::snprintf(line, sizeof line, "Avance gardée jusqu'à la fin de la section %zu (%.3f s) écrite dans %s : --branch %s --branch-through %zu", leadThrough,
                          static_cast<double>(leadSec), out.c_str(), out.c_str(), leadThrough);
            say(line);
        }
        for (const tas::TrajectorySpot& sp : traj.spots()) {
            char line[600];
            std::snprintf(line, sizeof line, "Endroit %.3f s (x %.0f) : %lld variations, %s%s", static_cast<double>(sp.clock), static_cast<double>(sp.feet.x),
                          static_cast<long long>(sp.tried), sp.best.describe().c_str(),
                          sp.joined ? (" ; " + std::to_string(sp.lead) + " images d'avance").c_str() : " ; pas d'avance");
            say(line);
        }
        if (!untilStopped) {
            verifier.stop();
            if (writeFailed) return finish(TasPhase::Failed, "Écriture impossible dans " + Paths::toUtf8(file.parent_path()), 1);
            char line[160];
            std::snprintf(line, sizeof line, "Trajectoires : %d endroit(s), %d course(s) plus rapide(s)", st.spots, st.gains);
            return finish(TasPhase::Stopped, line, 0);
        }
    }
    // --target <object>:<goal>[,<object>:<goal>…] (docs/TAS.md « Priorités dans une arène »): the beam over
    // the section of the best run where that enemy's arena is fought, the enemy weighed as an advice says
    // (goal: first, faster, spare, avoid), for --budget minutes; a faster run verified and written like any
    // other, what the arena became said against the best run.
    if (const std::string tg = value("--target", ""); !tg.empty()) {
        if (best.empty()) return finish(TasPhase::Failed, "Une priorité demande une course de départ (--seed-replay)", 2);
        tas::TargetOptions to;
        for (std::string rest = tg; !rest.empty();) {
            const size_t c = rest.find(',');
            const std::string one = rest.substr(0, c);
            rest = c == std::string::npos ? std::string() : rest.substr(c + 1);
            const size_t colon = one.find(':');
            tas::TargetPriority t;
            t.objectId = one.substr(0, colon);
            const std::string goal = colon == std::string::npos ? std::string("first") : one.substr(colon + 1);
            if (goal == "first") t.goal = tas::TargetPriority::Goal::First;
            else if (goal == "faster") t.goal = tas::TargetPriority::Goal::Faster;
            else if (goal == "spare") t.goal = tas::TargetPriority::Goal::Spare;
            else if (goal == "avoid") t.goal = tas::TargetPriority::Goal::Avoid;
            else return finish(TasPhase::Failed, "Priorité inconnue : " + goal + " (first, faster, spare, avoid)", 2);
            to.targets.push_back(std::move(t));
        }
        to.budgetSeconds = opt.budgetSeconds;
        to.threads = opt.threads;
        to.seed = baseSeed;
        to.beam = opt.beam;
        to.stop = &training.stop;
        to.explored = &training.explored;
        to.log = [&](const std::string& line) { say(line); };
        to.onRun = [&](const std::vector<InputFrame>& run, float clock) { verifier.submit(run, clockMs(clock), "advice"); };
        const tas::TargetOutcome r = tas::targetSearch(content, *level, category, best, to);
        verifier.stop();
        // --target-out <file>: its earlier arrival that does not re-join (a branch can carry it: --branch <file> --branch-through <n>).
        if (const std::string tout = value("--target-out", ""); !tout.empty() && r.leadThrough > 0) {
            writeInputs(tout, r.leadRun);
            char lead[120];
            std::snprintf(lead, sizeof lead, "Arrivée en avance de %.3f s à la fin de la section %zu", static_cast<double>(r.lead), r.leadThrough);
            // (the paths whole: never cut by a buffer)
            say(std::string(lead) + " écrite dans " + tout + " : --branch " + tout + " --branch-through " + std::to_string(r.leadThrough));
        }
        if (writeFailed) return finish(TasPhase::Failed, "Écriture impossible dans " + Paths::toUtf8(file.parent_path()), 1);
        if (!r.why.empty()) return finish(TasPhase::Failed, "Priorité : rien à chercher (" + r.why + ")", 1);
        auto orderOf = [](const tas::ArenaStudy& a) {
            std::string o;
            for (const tas::ArenaStudy::Kill& k : a.kills) {
                char b[96];
                std::snprintf(b, sizeof b, "%s%s %.3f", o.empty() ? "" : ", ", k.id.c_str(), static_cast<double>(k.clock));
                o += b;
            }
            return o;
        };
        say("Meilleure course : arène vidée à " + std::to_string(r.before.clearClock) + " s ; " + orderOf(r.before));
        if (r.obeyed) say("Avec la priorité : arène vidée à " + std::to_string(r.after.clearClock) + " s ; " + orderOf(r.after));
        char line[200];
        std::snprintf(line, sizeof line, "Priorité : %s", r.faster ? (formatRunTime(clockMs(r.bestClock)) + " -> " + formatRunTime(clockMs(r.clock))).c_str()
                                                                     : "aucune course plus rapide");
        return finish(TasPhase::Stopped, line, 0);
    }
    // 2.111 (docs/TAS.md « Le rendez-vous »): --rendezvous <replay> [--rendezvous-through n]: an early arrival
    // of that replay (its first n sections) against the best run: what differs at its end (the clock, Nova's
    // exit state, the world), the best run's rest played from there (where it leaves the best run's path),
    // then the rendez-vous (Rendezvous.h) from it; a faster run verified and written like any other.
    // --continue <replay> [--continue-through n]: the search from that prefix to the exit with the best run
    // as its guide (branch-and-bound as the training does it: the measure of the local-optimum trap).
    if (const std::string rz = value("--rendezvous", "").empty() ? value("--continue", "") : value("--rendezvous", ""); !rz.empty()) {
        const bool cont = value("--rendezvous", "").empty();
        if (best.empty()) return finish(TasPhase::Failed, "Le rendez-vous demande une course de départ (--seed-replay)", 2);
        std::vector<InputFrame> lead;
        std::string why;
        if (!tas::readSeedReplay(rz, levelId, lead, why)) return finish(TasPhase::Failed, "Course refusée : " + why, 2);
        tas::Course course(*level, content, category);
        std::vector<std::unique_ptr<tas::Sim>> own;
        for (int t = 0; t < std::max(1, opt.threads); ++t) own.push_back(std::make_unique<tas::Sim>(content, *level, course, category));
        tas::Sim& sim = *own.front();
        const tas::RunStudy ref = sim.study(best);
        size_t through = 0;
        const int want = std::atoi(value(cont ? "--continue-through" : "--rendezvous-through", "0").c_str());
        const std::vector<InputFrame> prefix = tas::throughSections(sim, lead, through, want > 0 ? static_cast<size_t>(want) : static_cast<size_t>(-1));
        if (through == 0 || through >= course.sectionEnds().size()) return finish(TasPhase::Failed, "La course doit finir au moins une section et en laisser une après", 2);
        const tas::RunStudy mine = sim.study(prefix);
        const float at = mine.clockAt.back(), refAt = ref.splitAt(through - 1);
        {
            // What differs at the end of the prefix: the clock, Nova's exit state, the world.
            auto stateOf = [&](const std::vector<InputFrame>& frames, size_t n) {
                sim.arena().restore(sim.origin());
                for (size_t i = 0; i < n && i < frames.size(); ++i) sim.arena().step(frames[i]);
            };
            struct Ent {
                std::string id;
                bool active = false, removed = false;
                float x = 0.0f, y = 0.0f;
            };
            struct Foe {
                bool alive = false;
                float hp = 0.0f, x = 0.0f, y = 0.0f;
            };
            auto snapshot = [&](std::vector<Ent>& ents, std::vector<Foe>& foes, std::string& nova) {
                const GameWorld& w = sim.world();
                const Player& p = w.player();
                std::string powers;
                for (const auto& pw : p.powers()) powers += (powers.empty() ? "" : ",") + pw->id();
                char b[360];
                std::snprintf(b, sizeof b, "pieds (%.1f, %.1f), vitesse (%.1f, %.1f), état %d, au sol %d, sauts %d, énergie %.1f, santé %d, pouvoirs %s, générateur %016llx",
                              static_cast<double>(p.feet().x), static_cast<double>(p.feet().y), static_cast<double>(p.vel.x), static_cast<double>(p.vel.y),
                              static_cast<int>(p.state()), p.grounded() ? 1 : 0, p.airJumpsLeft(), static_cast<double>(p.energy), p.health, powers.c_str(),
                              static_cast<unsigned long long>(w.gameplayRngState()));
                nova = b;
                for (const auto& e : w.entities()) ents.push_back({e->id(), e->active, e->removed, e->box.x, e->box.y});
                for (const auto& e : w.enemies()) foes.push_back({e->alive(), e->hp(), e->box.x, e->box.y});
            };
            std::vector<Ent> ea, eb;
            std::vector<Foe> fa, fb;
            std::string na, nb;
            stateOf(prefix, prefix.size());
            snapshot(ea, fa, na);
            stateOf(best, ref.ends[through - 1]);
            snapshot(eb, fb, nb);
            char line[320];
            std::snprintf(line, sizeof line, "Diagnostic : fin de la section %zu à %.3f s (la meilleure course : %.3f s, avance %.3f s)", through, static_cast<double>(at),
                          static_cast<double>(refAt), static_cast<double>(refAt - at));
            say(line);
            say("  la course : " + na);
            say("  la meilleure course : " + nb);
            int moved = 0;
            for (size_t i = 0; i < ea.size() && i < eb.size(); ++i) {
                const bool state = ea[i].active != eb[i].active || ea[i].removed != eb[i].removed;
                const bool place = std::abs(ea[i].x - eb[i].x) > 0.5f || std::abs(ea[i].y - eb[i].y) > 0.5f;
                if (!state && !place) continue;
                ++moved;
                if (state || moved <= 12) {
                    std::snprintf(line, sizeof line, "  entité %s : %s%s (%.0f, %.0f) contre %s%s (%.0f, %.0f)", ea[i].id.c_str(), ea[i].active ? "active" : "inactive",
                                  ea[i].removed ? ", retirée" : "", static_cast<double>(ea[i].x), static_cast<double>(ea[i].y), eb[i].active ? "active" : "inactive",
                                  eb[i].removed ? ", retirée" : "", static_cast<double>(eb[i].x), static_cast<double>(eb[i].y));
                    say(line);
                }
            }
            int foesDiff = 0;
            for (size_t i = 0; i < std::max(fa.size(), fb.size()); ++i) {
                const bool differ = i >= fa.size() || i >= fb.size() || fa[i].alive != fb[i].alive || std::abs(fa[i].hp - fb[i].hp) > 0.01f ||
                                    std::abs(fa[i].x - fb[i].x) > 1.0f || std::abs(fa[i].y - fb[i].y) > 1.0f;
                if (!differ) continue;
                ++foesDiff;
                if (i < fa.size() && i < fb.size()) {
                    std::snprintf(line, sizeof line, "  ennemi %zu : %s pv %.1f (%.0f, %.0f) contre %s pv %.1f (%.0f, %.0f)", i, fa[i].alive ? "vivant" : "mort", static_cast<double>(fa[i].hp),
                                  static_cast<double>(fa[i].x), static_cast<double>(fa[i].y), fb[i].alive ? "vivant" : "mort", static_cast<double>(fb[i].hp),
                                  static_cast<double>(fb[i].x), static_cast<double>(fb[i].y));
                    say(line);
                }
            }
            std::snprintf(line, sizeof line, "  %d entité(s) ailleurs ou dans un autre état, %d ennemi(s) différent(s), %zu contre %zu ennemis", moved, foesDiff, fa.size(), fb.size());
            say(line);
            // The best run's rest played from the prefix's end (its own frames from its own split): where it leaves its path.
            stateOf(prefix, prefix.size());
            const int deaths = sim.world().stats().deaths;
            uint32_t held = prefix.empty() ? 0 : prefix.back().held;
            size_t off = 0, leftAt = 0;
            float leftClock = -1.0f;
            for (size_t i = ref.ends[through - 1]; i < ref.exitAt; ++i) {
                InputFrame f = best[i];
                if (i == ref.ends[through - 1]) f.pressed = f.held & ~held, f.released = held & ~f.held;
                sim.arena().step(f);
                if (sim.broken(deaths)) {
                    std::snprintf(line, sizeof line, "  la suite de la meilleure course : morte à %.3f s (x %.0f)", static_cast<double>(sim.world().timer().elapsed()),
                                  static_cast<double>(sim.world().player().feet().x));
                    say(line);
                    leftClock = -2.0f;
                    break;
                }
                if (sim.atExit()) {
                    std::snprintf(line, sizeof line, "  la suite de la meilleure course finit : %.3f s", static_cast<double>(sim.world().timer().elapsed()));
                    say(line);
                    leftClock = -2.0f;
                    break;
                }
                const size_t bi = std::min(i + 1, ref.feet.size() - 1);
                if ((sim.world().player().feet() - ref.feet[bi]).length() > 96.0f) {
                    if (++off == 1) leftAt = i, leftClock = sim.world().timer().elapsed();
                    if (off >= 40) break;
                } else {
                    off = 0;
                }
            }
            if (leftClock >= 0.0f) {
                std::snprintf(line, sizeof line, "  la suite de la meilleure course quitte son chemin à %.3f s (image %zu de la meilleure course, x %.0f)", static_cast<double>(leftClock), leftAt,
                              static_cast<double>(ref.feet[std::min(leftAt, ref.feet.size() - 1)].x));
                say(line);
            }
        }
        if (cont) {
            // The search from the prefix (the best run its guide, branch-and-bound as the training's).
            tas::SearchOptions so = opt;
            so.startRun = prefix;
            so.seedRun = best;
            so.windowFirst = so.windowLast = 0;
            so.splice = false;
            so.refine = false;
            so.onRun = [&](const std::vector<InputFrame>& run, float clock, const std::string& source) { verifier.submit(run, clockMs(clock), source); };
            const tas::SearchOutcome r = tas::search(content, *level, so);
            verifier.stop();
            char line[300];
            std::snprintf(line, sizeof line, "Suite : %s ; abandonnés %lld (point de passage) + %lld (fin), doublons %lld sur %lld, %lld essais",
                          r.found ? formatRunTime(clockMs(r.clock)).c_str() : ("aucune course (" + r.why + ")").c_str(), static_cast<long long>(r.prunedSplit),
                          static_cast<long long>(r.prunedFinish), static_cast<long long>(r.duplicates), static_cast<long long>(r.lookups), static_cast<long long>(r.explored));
            return finish(TasPhase::Stopped, line, 0);
        }
        // The rendez-vous, on every thread (each its own seed), until --budget.
        const tas::RendezvousTrack track = tas::rendezvousTrack(sim, ref);
        tas::RendezvousOptions ro;
        ro.horizon = static_cast<float>(std::clamp(std::atof(value("--rz-horizon", "3").c_str()), 0.2, 30.0));
        ro.window = static_cast<float>(std::clamp(std::atof(value("--rz-window", "5").c_str()), 0.2, 60.0));
        ro.table = !flag("--no-tt");
        ro.behind = static_cast<float>(std::clamp(std::atof(value("--rz-behind", "0.05").c_str()), 0.0, 10.0));
        const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(static_cast<int64_t>(opt.budgetSeconds * 1000.0));
        std::mutex m;
        tas::RendezvousResult top;
        int64_t tries = 0, dups = 0, met = 0, calls = 0;
        std::vector<std::thread> pool;
        for (size_t t = 0; t < own.size(); ++t)
            pool.emplace_back([&, t] {
                for (uint64_t k = t; std::chrono::steady_clock::now() < until && !training.stop.load(); k += own.size()) {
                    tas::RendezvousOptions o = ro;
                    o.seed = baseSeed * 977u + k;
                    const tas::RendezvousResult r = tas::rendezvous(*own[t], ref, track, prefix, o, [&] { return training.stop.load() || std::chrono::steady_clock::now() >= until; });
                    std::lock_guard<std::mutex> l(m);
                    ++calls;
                    tries += r.tried;
                    dups += r.duplicates;
                    met += r.met ? 1 : 0;
                    training.explored += r.tried;
                    char line[400];
                    std::snprintf(line, sizeof line, "Rendez-vous %llu : %s, %d rencontre(s), avance %.3f s à l'image %zu (%.3f s), %s, %lld essais, %lld doublons, au plus près %.0f",
                                  static_cast<unsigned long long>(k), r.why.c_str(), r.meetings, static_cast<double>(r.lead), r.refFrame, static_cast<double>(r.meetClock),
                                  r.finished ? formatRunTime(clockMs(r.finish)).c_str() : "pas de fin", static_cast<long long>(r.tried), static_cast<long long>(r.duplicates),
                                  static_cast<double>(r.nearest));
                    std::string said = line;
                    if (r.met && !r.finished) {
                        std::snprintf(line, sizeof line, " ; la suite s'arrête à %.3f s (x %.0f, %s)", static_cast<double>(r.failClock), static_cast<double>(r.failX), r.failWhy.c_str());
                        said += line;
                    }
                    say(said);
                    if (r.finished && (!top.finished || r.finish < top.finish)) top = r;
                    if (r.finished && clockMs(r.finish) < bestAtomic.load()) verifier.submit(r.run, clockMs(r.finish), "rendezvous");
                }
            });
        for (auto& t : pool) t.join();
        verifier.stop();
        char line[300];
        std::snprintf(line, sizeof line, "Rendez-vous : %lld essai(s) de rendez-vous, %lld rencontré(s), la meilleure fin %s (la meilleure course %s) ; %lld essais, %lld doublons", static_cast<long long>(calls),
                      static_cast<long long>(met), top.finished ? formatRunTime(clockMs(top.finish)).c_str() : "aucune", formatRunTime(bestMs).c_str(), static_cast<long long>(tries),
                      static_cast<long long>(dups));
        return finish(TasPhase::Stopped, line, 0);
    }
    // 2.114 (docs/TAS.md « L'assemblage des meilleures sections »): --assemble <replay> (several): the assembly alone, on these
    // runs and the seed run (other trainings' best runs, a branch's, a player's...), for --budget minutes: each section's best
    // among them, their sum, the fastest run made of their sections — verified and written like any other.
    if (std::find(args.begin() + 2, args.end(), std::string("--assemble")) != args.end()) {
        tas::Assembly solo(content, *level, category);
        if (!opt.seedRun.empty()) solo.add(opt.seedRun, "seed");
        for (size_t i = 2; i + 1 < args.size(); ++i) {
            if (args[i] != "--assemble") continue;
            std::vector<InputFrame> r;
            std::string why;
            if (!tas::readSeedReplay(args[i + 1], levelId, r, why)) return finish(TasPhase::Failed, "Course refusée (" + args[i + 1] + ") : " + why, 2);
            solo.add(r, Paths::toUtf8(Paths::fromUtf8(args[i + 1]).filename()));
        }
        tas::AssemblyOptions ao;
        ao.threads = opt.threads;
        ao.budgetSeconds = opt.budgetSeconds;
        ao.maxTries = 256;
        ao.seed = baseSeed;
        ao.research = !flag("--no-research");  // (2.115: the search from an early way)
        ao.researchSeconds = std::max(ao.researchSeconds, opt.budgetSeconds / 4.0);  // (alone: each way up to a quarter of --budget)
        ao.midJoins = flag("--mid-joins");  // (2.115: the joins inside a section, off by default)
        ao.log = say;
        if (flag("--assembly-verbose")) ao.searchLog = [&](const std::string& s) { say("    [recherche] " + s); };
        auto stopped = [&] { return training.stop.load(); };
        solo.refresh(ao, stopped);
        const int64_t beat = bestMs > 0 && (solo.stats().bestWholeMs == 0 || bestMs < solo.stats().bestWholeMs) ? bestMs : solo.stats().bestWholeMs;
        if (beat <= 0) return finish(TasPhase::Failed, "Assemblage : aucune de ces courses ne finit la catégorie", 2);
        const std::vector<tas::AssembledRun> got = solo.assemble(static_cast<float>(beat) / 1000.0f, ao, stopped);
        const tas::AssemblyStats st = solo.stats();
        std::string secs;
        for (size_t k = 0; k < st.sectionBestMs.size(); ++k) {
            char b[80];
            std::snprintf(b, sizeof b, "%s%.3f (%s)", k ? " · " : "", static_cast<double>(st.sectionBestMs[k]) / 1000.0, st.sectionSource[k].c_str());
            secs += b;
        }
        say("Assemblage : meilleures sections " + secs);
        char line[400];
        std::snprintf(line, sizeof line,
                      "Assemblage : %d course(s) (%d entière(s)), somme des meilleures sections %s, la plus rapide %s ; états égaux %d/%d, raccords %d/%d, réparés %d/%d, "
                      "recherches depuis l'avance %d/%d (%d en avance au point de passage suivant, %lld essais), jointures en cours de section %d/%d (%d trouvée(s))",
                      st.pool, st.whole, st.sumOfBestMs > 0 ? formatRunTime(st.sumOfBestMs).c_str() : "incomplète", formatRunTime(beat).c_str(), st.exactOk, st.exactTried,
                      st.raccordOk, st.raccordTried, st.repairOk, st.repairTried, st.researchOk, st.researchTried, st.researchAhead,
                      static_cast<long long>(st.researchExplored), st.midOk, st.midTried, st.midFound);
        say(line);
        for (size_t k = 0; k < got.size() && k < 5; ++k) {
            const tas::AssembledRun& a = got[k];
            std::string joins, from;
            for (size_t j = 0; j < a.joins.size(); ++j) joins += (j ? ", " : "") + std::to_string(a.joins[j]);
            for (size_t j = 0; j < a.sources.size(); ++j) from += (j ? " + " : "") + a.sources[j];
            std::snprintf(line, sizeof line, "  %s : %s après la section %s (%s), prévu %s", formatRunTime(clockMs(a.clock)).c_str(), a.how.c_str(), joins.c_str(), from.c_str(),
                          formatRunTime(clockMs(a.predicted)).c_str());
            say(line);
        }
        if (!got.empty() && (bestMs == 0 || clockMs(got.front().clock) < bestMs)) verifier.submit(got.front().inputs, clockMs(got.front().clock), "assembly");
        verifier.stop();
        if (writeFailed) return finish(TasPhase::Failed, "Écriture impossible dans " + Paths::toUtf8(file.parent_path()), 1);
        return finish(TasPhase::Stopped, got.empty() ? std::string("Assemblage : rien de plus rapide") : "Assemblage : " + formatRunTime(clockMs(got.front().clock)), 0);
    }
    // --phase (or --phase-source): a phase splice at the start of every round whose sources changed,
    // at most --phase-budget minutes (3).
    const bool phaseRounds = flag("--phase") || !phaseFiles.empty();
    const double phaseBudget = std::clamp(std::atof(value("--phase-budget", "3").c_str()), 0.1, 600.0) * 60.0;
    std::string phaseKey, branchPhaseKey;  // the sources of the last phase splice (the branch's)
    // --branch <replay> [--branch-through <n>] (docs/TAS.md « La branche »): a training that COMMITS to
    // the replay's first n sections (2 by default: an early lead), kept exactly, and trains the
    // rest round after round, windows and all, from the branch's own best run — kept (verified)
    // in its own file (--branch-out, by default <--out>/branch) even when slower than the best
    // run; its later sections are given back to the best run's rounds (a guide, the phase splice),
    // and a branch run faster than the best run is the best run. --branch-share: the rounds it gets (0.5).
    tas::BranchPlan branch;  // (tools/tas/Branch.h) under branchMutex: the branch's verifier offers it its runs
    std::atomic<int64_t> branchAtomic{0};
    std::mutex branchMutex;
    fs::path branchRoot;
    if (std::string br = value("--branch", ""); !br.empty()) {
        if (!value("--branch-out", "").empty()) branchRoot = Paths::fromUtf8(value("--branch-out", ""));
        else if (!value("--out", "").empty()) branchRoot = root / "branch";
        else return finish(TasPhase::Failed, "La branche demande --out ou --branch-out (jamais data/tas)", 2);
        std::vector<InputFrame> r;
        std::string why;
        if (!tas::readSeedReplay(br, levelId, r, why)) return finish(TasPhase::Failed, "Branche refusée : " + why, 2);
        const size_t want = static_cast<size_t>(std::clamp(std::atoi(value("--branch-through", "2").c_str()), 1, 64));
        tas::Course course(*level, content, category);
        tas::Sim sim(content, *level, course, category);
        size_t through = 0;
        std::vector<InputFrame> prefix = tas::throughSections(sim, r, through, want);
        {
            // 2.116: a lead inside its section (--traj-out of a re-join that the best run's rest does not carry to the
            // section's end): the replay finishes no section after `want`, its frames past it are the lead — kept whole.
            size_t all = 0;
            tas::throughSections(sim, r, all);
            if (all == want && through == want && r.size() > prefix.size()) prefix = r;
        }
        const size_t sections = course.sectionEnds().size();
        if (through < want || through >= sections)
            return finish(TasPhase::Failed, "Branche : la course doit finir la section " + std::to_string(want) + " et en laisser au moins une après", 2);
        const float prefixClock = sim.study(prefix).clockAt.back();
        branch = tas::BranchPlan(std::move(prefix), through, static_cast<int>(sections), std::atof(value("--branch-share", "0.5").c_str()));
        // Its best: the branch's file when its run starts with the prefix (a restart), or the run
        // given when it finishes; verified either way.
        std::vector<std::vector<InputFrame>> candidates;
        if (auto old = readTasFile(tasFilePath(levelId, category, branchRoot)); old && old->levelHash == fp->hash && old->simVersion == kSimulationVersion) {
            std::vector<InputFrame> b;
            if (tas::readSeedReplay(Paths::toUtf8(tasReplayPath(*old, branchRoot)), levelId, b, why)) candidates.push_back(std::move(b));
        }
        candidates.push_back(r);
        for (const auto& c : candidates) {
            if (!branch.owns(c)) continue;
            const tas::Verified v = tas::recordAndVerify(content, *level, *fp, category, c, 0);
            if (v.ok) branch.offer(c, v.record.timeMs);
        }
        branchAtomic = branch.bestMs();
        char line[240];
        std::snprintf(line, sizeof line, "Branche : les sections 1 à %zu de %s gardées (%.3f s au chrono), le reste entraîné ; sa meilleure course %s", branch.through(),
                      Paths::toUtf8(Paths::fromUtf8(br).filename()).c_str(), static_cast<double>(prefixClock),
                      branch.bestMs() > 0 ? formatRunTime(branch.bestMs()).c_str() : "aucune encore");
        say(line);
    }
    bool branching = branch.active();
    fs::path branchFile = branching ? tasFilePath(levelId, category, branchRoot) : fs::path();
    // The director's branches go next to the trainings' runs (never in data/tas).
    if (branchRoot.empty() && !value("--out", "").empty()) branchRoot = root / "branch";
    auto onBranch = [&](const std::vector<InputFrame>& run) { return branch.owns(run); };  // (the prefix never changes)
    // A branch run verified and, when faster than the branch's best, written in its own file (and
    // given to the best run when faster than it too).
    auto keepBranch = [&](const Verifier::Job& job) {
        const tas::Verified v = tas::recordAndVerify(content, *level, *fp, category, job.run, training.explored.load());
        if (!v.ok) {
            say("Branche : course refusée à la vérification : " + v.why + ". Rien n'est écrit.");
            return;
        }
        pool(job.run, "branch", v.record.splits.size() + 1, static_cast<float>(v.record.timeMs) / 1000.0f);  // (2.114: the assembly's pool)
        {
            tas::Course ccourse(*level, content, category);
            tas::Sim csim(content, *level, ccourse, category);
            if (const float at = csim.clipAt(job.run); at >= 0.0f) {
                char why[200];
                std::snprintf(why, sizeof why, "Branche : course refusée, Nova passe à travers un solide à %.3f s, en (%.1f, %.1f) tuiles. Rien n'est écrit.",
                              static_cast<double>(at), static_cast<double>(csim.clipPos.x / 16.0f), static_cast<double>(csim.clipPos.y / 16.0f));
                say(why);
                return;
            }
        }
        {
            std::lock_guard<std::mutex> l(branchMutex);
            if (!branch.offer(job.run, v.record.timeMs)) return;
            branchAtomic = branch.bestMs();
        }
        if (valueSys) valueSys->offerWhole(job.run);  // (a branch that reaches the finish, verified)
        TasRecord r = v.record;
        r.guidedBy = guidedBy;
        if (!FileUtil::writeBinary(tasReplayPath(r, branchRoot), v.bytes) || !writeTasFile(branchFile, r)) say("Branche : écriture impossible dans " + Paths::toUtf8(branchRoot));
        else say("Branche : " + formatRunTime(v.record.timeMs) + " vérifiée, écrite : " + Paths::toUtf8(branchFile));
        if (bestAtomic.load() == 0 || v.record.timeMs < bestAtomic.load()) verifier.submit(job.run, v.record.timeMs, job.source);
    };
    Verifier branchVerifier;
    branchVerifier.check = keepBranch;
    if (branching) branchVerifier.start();
    // A branch that starts faster than the best run: the best run at once (verified and written as usual).
    if (branching && branch.bestMs() > 0 && (bestMs == 0 || branch.bestMs() < bestMs)) {
        verifier.submit(branch.best(), branch.bestMs(), "branch");
        verifier.drain();
    }
    const auto mainOnRun = opt.onRun;
    auto branchOnRun = [&](const std::vector<InputFrame>& run, float clock, const std::string& source) {
        if (!onBranch(run)) return mainOnRun(run, clock, source);  // (it left the prefix: the best run's line only)
        const int64_t c = clockMs(clock), b = branchAtomic.load();
        if (b > 0 && c >= b) return;
        branchVerifier.submit(run, c, source);
    };
    auto drainAll = [&] {
        if (branching) branchVerifier.drain();
        verifier.drain();
    };
    std::string splicedFrom;  // the best times the last splice of the guides started from
    // The window of the round (docs/TAS.md « Les tours »): the first round searches the whole
    // level; with a best run, the next ones a window of one or two sections (the rest follows the
    // best run), rotating over the level, sooner again where a round gained.
    int focusFirst = 0, focusLast = 0;
    int64_t lastRoundGain = 0;  // 2.106: what the last round of the best run gained (ms: the front's thought)
    const int baseBeam = opt.beam;
    int64_t roundFrom = 0;  // the best time when the round started (the branch's in its rounds)
    bool lastBranch = false;
    int64_t lastSideGain = 0;  // 2.111: what the section sharing the last round gained (ms)
    bool lastNothing = false;  // 2.113: the last round found no run (the next one is longer while there is none)
    // 2.118 (Wait.h): the waits of the best run, studied once per best run; the plan of a round on the longest one.
    std::optional<WaitPlan> waitPlan;
    int64_t waitsFor = -1;                 // the best time they were studied for
    std::map<std::string, int> waitRounds;  // a wait (MechanismWait::key): the rounds that searched it
    std::string waitRoundKey;              // the wait this round searches (empty: none)
    std::string waitRoundSource = "wait";  // 2.119: "arena": the round is on an arena (planArenas)
    // 2.111 (docs/TAS.md « Le plancher », « Le rendez-vous », « Le partage des essayeurs »,
    // « Pourquoi une section est bloquée »): each section's theoretical time, what the rounds did there,
    // the essayeurs shared out among the sections, the early arrivals steered back onto the best run.
    const size_t nSections = tas::Course(*level, content, category).sectionEnds().size();
    struct SectionBook {
        int rounds = 0;          // rounds that searched it
        int verdict = 0;         // its last early arrival: 1 absorbed (met the best run, no faster finish), 2 deviated (never met)
        int64_t leadMs = 0;      // ... its lead at the section's end
        float period = 0.0f;     // ... the cycle of the moving elements the best run meets after it (absorbed)
    };
    std::vector<SectionBook> book(nSections);
    std::atomic<int> stageTrainers{0};  // 2.113: the essayeurs of a round over the whole level (they follow its stage)
    // 2.113: the attempts made in each section (the beam's from the first phase on), for the screens.
    std::unique_ptr<std::atomic<int64_t>[]> sectionTries(new std::atomic<int64_t>[std::max<size_t>(1, nSections)]);
    for (size_t k = 0; k < std::max<size_t>(1, nSections); ++k) sectionTries[k] = 0;
    opt.sectionTries = sectionTries.get();
    opt.sectionTriesCount = static_cast<int>(nSections);
    training.addRefresh([tries = sectionTries.get(), n = nSections](TasProgress& p) {
        p.sectionTries.assign(n, 0);
        for (size_t k = 0; k < n; ++k) p.sectionTries[k] = tries[k].load(std::memory_order_relaxed);
    });
    std::vector<int> trainersNow(nSections, 0);
    std::vector<float> theory;  // per section (s), for the best run now
    int64_t theoryFor = -1;     // the best time it was computed for
    std::mutex bookMutex;       // book, trainersNow, theory (the progress writer reads them)
    tas::SectionAllocator alloc(static_cast<int>(nSections));
    const bool sharing = !flag("--no-share");
    const bool zones = flag("--zones");
    // Off by default: in the 60-minute A/B (docs/TAS.md « Mesure (A/B) ») its three rendez-vous all met the best
    // run and none finished sooner; measured again under the simulation 22 (2.114, docs/TAS.md « Mesure de l'assemblage »):
    // still nothing converted. --rendezvous-early turns it on (--no-rendezvous, the default, still accepted).
    const bool rendezvousOn = flag("--rendezvous-early") && !flag("--no-rendezvous");
    constexpr float kBranchLead = 0.5f;  // s: an early arrival not converted, carried by a branch from this lead on
    std::atomic<int64_t> prunedTotal{0}, dupTotal{0};
    opt.prunedTotal = &prunedTotal;
    opt.duplicatesTotal = &dupTotal;
    tas::Course rzCourse(*level, content, category);
    std::vector<std::unique_ptr<tas::Sim>> rzSims;  // (the rendez-vous', the theoretical times': one per thread)
    auto rzSimsFor = [&](int n) {
        while (static_cast<int>(rzSims.size()) < std::max(1, n)) rzSims.push_back(std::make_unique<tas::Sim>(content, *level, rzCourse, category));
        std::vector<tas::Sim*> out;
        for (int k = 0; k < std::max(1, n); ++k) out.push_back(rzSims[static_cast<size_t>(k)].get());
        return out;
    };
    // Each section's time on the best run (ms; 0: unknown), from its verified splits.
    auto bestSections = [&]() {
        std::vector<int64_t> out(nSections, 0);
        TasProgress p;
        {
            std::lock_guard<std::mutex> l(training.m);
            p.bestSplits = training.p.bestSplits;
            p.bestMs = training.p.bestMs;
        }
        int64_t prev = 0;
        for (size_t k = 0; k < nSections; ++k) {
            const int64_t at = k < p.bestSplits.size() ? p.bestSplits[k] : (k + 1 == nSections ? p.bestMs : 0);
            if (at <= 0 || at < prev) break;
            out[k] = at - prev;
            prev = at;
        }
        return out;
    };
    // The diagnostics and the theoretical times, written into the progress file.
    auto publishTheory = [&] {
        const std::vector<int64_t> secs = bestSections();
        std::vector<TasSectionTheory> st;
        std::vector<TasAllocation> al;
        int64_t total = 0;
        {
            std::lock_guard<std::mutex> l(bookMutex);
            const std::vector<double> shares = alloc.shares();
            for (size_t k = 0; k < nSections; ++k) {
                TasSectionTheory t;
                t.theoreticalMs = k < theory.size() ? clockMs(theory[k]) : 0;
                total += t.theoreticalMs;
                const SectionBook& b = book[k];
                const bool near = secs[k] > 0 && t.theoreticalMs > 0 && secs[k] <= t.theoreticalMs + std::max<int64_t>(150, t.theoreticalMs / 20);
                if (near) t.diag.kind = kTasDiagOptimal;
                else if (b.verdict == 1) t.diag.kind = kTasDiagAbsorbed, t.diag.leadMs = b.leadMs, t.diag.periodS = b.period;
                else if (b.verdict == 2) t.diag.kind = kTasDiagDeviated, t.diag.leadMs = b.leadMs;
                else if (trainersNow[k] > 0 || b.rounds > 0 || sectionTries[k].load() > 0) t.diag.kind = kTasDiagExploring;
                else t.diag.kind = kTasDiagUntried;
                t.diag.text = tasSectionDiagText(t.diag);
                st.push_back(std::move(t));
                al.push_back({static_cast<int>(k) + 1, trainersNow[k], k < shares.size() ? shares[k] : 0.0});
            }
        }
        training.edit([&](TasProgress& p) {
            p.sectionTheory = std::move(st);
            p.theoreticalTotalMs = theory.empty() ? 0 : total;
            p.allocation = std::move(al);
        });
    };
    // The theoretical times for the best run now (its route's arenas, its speeds), when it changed.
    auto refreshTheory = [&] {
        std::vector<InputFrame> b;
        int64_t bm = 0;
        {
            std::lock_guard<std::mutex> l(keepMutex);
            b = best;
            bm = bestMs;
        }
        if (b.empty() || bm == theoryFor) return;
        tas::Sim& sim = *rzSimsFor(1).front();
        const tas::RunStudy g = sim.study(b);
        if (!g.finishes()) return;
        std::vector<float> t = tas::theoreticalTimes(sim, g, &content, opt.floor2111);
        const std::vector<int64_t> secs = bestSections();
        std::vector<double> gaps;
        for (size_t k = 0; k < t.size(); ++k) gaps.push_back(k < secs.size() && secs[k] > 0 ? std::max(0.0, secs[k] / 1000.0 - t[k]) : 0.0);
        std::lock_guard<std::mutex> l(bookMutex);
        if (theoryFor > 0 && bm != theoryFor)
            for (SectionBook& x : book) x.verdict = 0, x.leadMs = 0, x.period = 0.0f;  // (a new best run: its sections judged again)
        theory = std::move(t);
        theoryFor = bm;
        alloc.setGaps(gaps);
    };
    {
        // The search's efficiency in the progress file: states dropped by the bound, duplicates, attempts per second.
        auto rate = std::make_shared<std::pair<int64_t, int64_t>>(0, 0);
        auto tps = std::make_shared<double>(0.0);
        training.addRefresh([rate, tps, &prunedTotal, &dupTotal, &training](TasProgress& p) {
            p.search.prunedByBound = prunedTotal.load();
            p.search.duplicates = dupTotal.load();
            const int64_t now = training.elapsed(), ex = training.explored.load();
            if (now - rate->first >= 2000) {
                if (rate->first > 0) *tps = static_cast<double>(ex - rate->second) * 1000.0 / static_cast<double>(now - rate->first);
                *rate = {now, ex};
            }
            p.search.triesPerSec = *tps;
        });
    }
    // The rendez-vous of a round's early arrivals (Rendezvous.h): each one steered back onto the best run, on
    // every thread, for a few seconds; a faster finish verified like any run; what it found judges its section.
    auto rendezvousEarly = [&](const std::vector<tas::SearchOutcome::EarlyArrival>& early, const std::vector<InputFrame>& ref, double capSeconds) {
        if (early.empty() || ref.empty() || training.stop.load()) return;
        const int T = std::max(1, allThreads);
        std::vector<tas::Sim*> sims = rzSimsFor(T);
        const tas::RunStudy g = sims[0]->study(ref);
        if (!g.finishes()) return;
        const tas::RendezvousTrack track = tas::rendezvousTrack(*sims[0], g);
        std::vector<const tas::SearchOutcome::EarlyArrival*> order;
        for (const auto& e : early) order.push_back(&e);
        std::stable_sort(order.begin(), order.end(), [](const auto* a, const auto* b) { return a->lead > b->lead; });
        if (order.size() > 3) order.resize(3);
        const double each = capSeconds / static_cast<double>(order.size());
        for (const auto* e : order) {
            if (e->sections == 0 || e->sections >= nSections) continue;
            const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(static_cast<int64_t>(each * 1000.0));
            std::mutex m;
            tas::RendezvousResult top;
            int calls = 0;
            std::vector<std::thread> pool;
            for (int t = 0; t < T; ++t)
                pool.emplace_back([&, t] {
                    for (uint64_t k = static_cast<uint64_t>(t); std::chrono::steady_clock::now() < until && !training.stop.load(); k += static_cast<uint64_t>(T)) {
                        tas::RendezvousOptions o;
                        o.seed = opt.seed * 131u + k;
                        o.table = opt.transpositions;
                        const tas::RendezvousResult r = tas::rendezvous(*sims[static_cast<size_t>(t)], g, track, e->run, o,
                                                                        [&] { return training.stop.load() || std::chrono::steady_clock::now() >= until; });
                        training.explored += r.tried;
                        dupTotal += r.duplicates;
                        std::lock_guard<std::mutex> l(m);
                        ++calls;
                        const bool better = (r.finished && (!top.finished || r.finish < top.finish)) || (!top.finished && r.met && (!top.met || r.lead > top.lead)) ||
                                            (!top.met && !top.finished && r.nearest >= 0.0f && (top.nearest < 0.0f || r.nearest < top.nearest));
                        if (better) top = r;
                    }
                });
            for (auto& t : pool) t.join();
            const size_t s = e->sections - 1;  // (0-based: the section at whose end it was early)
            char line[300];
            std::snprintf(line, sizeof line, "Rendez-vous de l'arrivée en avance de %.3f s (fin de la section %zu) : %d essai(s), %s", static_cast<double>(e->lead), e->sections, calls,
                          top.finished ? ("rejointe, fin " + formatRunTime(clockMs(top.finish))).c_str()
                          : top.met    ? "rejointe, mais la suite de la meilleure course ne finit pas plus tôt"
                                       : "jamais rejointe");
            say(line);
            if (director) {
                if (top.met)
                    director->think(tas::Thought{"observe", "rendezvous", {static_cast<double>(e->sections), static_cast<double>(e->lead), static_cast<double>(top.lead),
                                                                           top.finished ? static_cast<double>(top.finish) : 0.0}, {}});
                else
                    director->think(tas::Thought{"observe", "rendezvous_miss", {static_cast<double>(e->sections), static_cast<double>(e->lead),
                                                                                static_cast<double>(std::max(0.0f, top.nearest))}, {}});
            }
            if (top.finished && clockMs(top.finish) < bestAtomic.load()) verifier.submit(top.run, clockMs(top.finish), "rendezvous");
            if (!(top.finished && clockMs(top.finish) < bestAtomic.load())) {
                {
                    std::lock_guard<std::mutex> l(bookMutex);
                    SectionBook& b = book[s];
                    b.verdict = top.met ? 1 : 2;
                    b.leadMs = clockMs(e->lead);
                    b.period = top.met ? tas::periodMet(g, s + 1, elements) : 0.0f;
                }
                // Not converted: a lead of half a second or more is carried to the finish by a branch (the director
                // commits one to it at the next round, as to a lead of the trajectories), its sections searched from it.
                if (e->lead >= kBranchLead && opt.onLead) opt.onLead(e->run, e->sections, e->lead, "beam");
            }
        }
        verifier.drain();
    };
    if (opt.onStage) {
        // 2.113: during a round over the whole level, the essayeurs are where the beam is (the badges, the allocation).
        auto stage = opt.onStage;
        opt.onStage = [&, stage](int section, int sections) {
            stage(section, sections);
            const int n = stageTrainers.load();
            if (n <= 0 || section <= 0 || section > static_cast<int>(nSections)) return;
            {
                std::lock_guard<std::mutex> l(bookMutex);
                std::fill(trainersNow.begin(), trainersNow.end(), 0);
                trainersNow[static_cast<size_t>(section - 1)] = n;
            }
            publishTheory();
        };
    }
    // 2.114 (docs/TAS.md « L'assemblage des meilleures sections »): one call of the assembly — the pool's new runs
    // played, the joins that predict a faster run tried —, its fastest run verified like any other (source
    // « assembly »), what the pool holds in the progress file.
    // 2.118: the call at the end of a round on a wait searches from the early ways (its arrival at the section's end in
    // another state: the passage opened sooner), even when the search from an early way is off.
    std::atomic<bool> researchNow{false};
    auto runAssembly = [&](int threads, double budget) {
        const int64_t beat = bestAtomic.load();
        tas::AssemblyOptions ao;
        ao.threads = std::max(1, threads);
        ao.budgetSeconds = budget;
        ao.seed = baseSeed;
        ao.research = researchOn || researchNow.load();  // (2.115: the search from an early way, in the calls at the end of a round)
        ao.midJoins = midJoinsOn;  // (2.115: the joins inside a section)
        ao.log = say;
        const tas::AssemblyStats before = assembly.stats();
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<tas::AssembledRun> got;
        if (beat > 0) got = assembly.assemble(static_cast<float>(beat) / 1000.0f, ao, [&] { return training.stop.load(); });
        else assembly.refresh(ao, [&] { return training.stop.load(); });  // (no whole run yet: the pool played, its sections known)
        const tas::AssemblyStats st = assembly.stats();
        training.edit([&](TasProgress& p) {
            TasAssembly& a = p.assembly;
            a.on = true;
            a.pool = st.pool;
            a.whole = st.whole;
            a.sectionBestMs = st.sectionBestMs;
            a.sumOfBestMs = st.sumOfBestMs;
            a.bestWholeMs = st.bestWholeMs;
            a.assembledMs = st.assembledMs;
            a.sharedStates = st.sharedStates;
            a.exactTried = st.exactTried, a.exactOk = st.exactOk;
            a.raccordTried = st.raccordTried, a.raccordOk = st.raccordOk;
            a.repairTried = st.repairTried, a.repairOk = st.repairOk;
            a.researchTried = st.researchTried, a.researchAhead = st.researchAhead, a.researchOk = st.researchOk;
            a.researchExplored = st.researchExplored;
            a.midFound = st.midFound, a.midTried = st.midTried, a.midOk = st.midOk;
        });
        const int tried = (st.exactTried - before.exactTried) + (st.raccordTried - before.raccordTried) + (st.researchTried - before.researchTried) +
                          (st.midTried - before.midTried);
        if (tried == 0 && got.empty()) return;
        char line[420];
        std::snprintf(line, sizeof line,
                      "Assemblage des meilleures sections : lot de %d course(s) (%d entière(s)), somme des meilleures sections %s, meilleure course %s ; %d jointure(s) "
                      "essayée(s) en %.1f s (états égaux %d/%d, raccords %d/%d, réparés %d/%d, en cours de section %d/%d, recherches depuis l'avance %d/%d)",
                      st.pool, st.whole, st.sumOfBestMs > 0 ? formatRunTime(st.sumOfBestMs).c_str() : "incomplète", beat > 0 ? formatRunTime(beat).c_str() : "aucune",
                      tried, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), st.exactOk - before.exactOk,
                      st.exactTried - before.exactTried, st.raccordOk - before.raccordOk, st.raccordTried - before.raccordTried, st.repairOk - before.repairOk,
                      st.repairTried - before.repairTried, st.midOk - before.midOk, st.midTried - before.midTried, st.researchOk - before.researchOk,
                      st.researchTried - before.researchTried);
        say(line);
        if (got.empty()) return;
        const tas::AssembledRun& a = got.front();
        std::string joins, from;
        for (size_t k = 0; k < a.joins.size(); ++k) joins += (k ? ", " : "") + std::to_string(a.joins[k]);
        for (size_t k = 0; k < a.sources.size(); ++k) from += (k ? " + " : "") + a.sources[k];
        std::snprintf(line, sizeof line, "Assemblage : %s (%s %s : %s), prévu %s", formatRunTime(clockMs(a.clock)).c_str(),
                      a.how == "exact"      ? "états égaux après la section"
                      : a.how == "raccord"  ? "raccord après la section"
                      : a.how == "research" ? "recherche depuis l'avance après la section"
                      : a.how == "mid"      ? "jointure en cours de section, la dernière dans la section"
                                            : "raccord réparé après la section",
                      joins.c_str(), from.c_str(),
                      formatRunTime(clockMs(a.predicted)).c_str());
        say(line);
        if (clockMs(a.clock) < bestAtomic.load()) verifier.submit(a.inputs, clockMs(a.clock), "assembly");
    };
    if (assemblyOn)
        assemblyRunner.t = std::thread([&] {
            std::unique_lock<std::mutex> l(assemblyRunner.m);
            while (true) {
                assemblyRunner.cv.wait(l, [&] { return assemblyRunner.quit || assemblyRunner.want; });
                if (assemblyRunner.quit) break;
                assemblyRunner.want = false;
                assemblyRunner.busy = true;
                const int threads = assemblyRunner.threads;
                const double budget = assemblyRunner.budget;
                l.unlock();
                runAssembly(threads, budget);
                l.lock();
                assemblyRunner.busy = false;
                assemblyRunner.cv.notify_all();
            }
        });
    // Until the assembly asked is done (none asked, none under way).
    auto waitAssembly = [&] {
        std::unique_lock<std::mutex> l(assemblyRunner.m);
        assemblyRunner.cv.wait(l, [&] { return !assemblyRunner.t.joinable() || (!assemblyRunner.want && !assemblyRunner.busy); });
    };
    struct AssemblyStop {
        AssemblyRunner& r;
        ~AssemblyStop() {
            {
                std::lock_guard<std::mutex> l(r.m);
                r.quit = true;
            }
            r.cv.notify_all();
            if (r.t.joinable()) r.t.join();
        }
    } assemblyStop{assemblyRunner};
    do {
        ++round;
        roundNow = round;
        if (const int want = wantThreads.load(); want != allThreads) {
            // 2.109: the essayeurs changed live: from this round on (the director's cores, the advice's, the front).
            if (director) {
                director->setThreads(want);
                director->think(tas::Thought{"decide", "threads", {static_cast<double>(allThreads), static_cast<double>(want)}, {}});
            }
            say("Essayeurs : " + std::to_string(allThreads) + " -> " + std::to_string(want));
            allThreads = want;
            training.edit([&](TasProgress& p) { p.threads = allThreads; });
        }
        if (round > 1) {
            const int64_t now = lastBranch ? branch.bestMs() : bestMs;
            // (2.111: what the section sharing the round found is its own, not the front's)
            const int64_t gain = roundFrom > 0 && now > 0 ? std::max<int64_t>(0, roundFrom - now - lastSideGain) : 0;
            // (a round cut short by « − / + essayeurs »: its section not counted as searched — the front stays)
            if (threadsBreak.exchange(false)) {
            } else if (lastBranch) {
                branch.done(round - 1, focusFirst, focusLast, gain);
            } else {
                planner.done(round - 1, focusFirst, focusLast, gain);
            }
            lastRoundGain = lastBranch ? 0 : gain;
            opt.seed = baseSeed + static_cast<uint64_t>(round - 1) * 7919u;
        }
        drainAll();  // the last round's runs verified: the round starts from the best one
        refreshTheory();  // 2.111: the theoretical times of the best run now
        // 2.113: --round minutes once there is a run; before it, twice as long after each round without one.
        if (round > 1) {
            const double was = opt.budgetSeconds;
            opt.budgetSeconds = tas::nextRoundSeconds(roundSeconds, was, !best.empty() || !branch.best().empty(), lastNothing);
            if (opt.budgetSeconds > was + 1.0)
                say("Pas encore de course : le tour " + std::to_string(round) + " dure " + std::to_string(std::lround(opt.budgetSeconds / 60.0)) + " min");
        }
        // The director's branch: an early arrival of the trajectories, committed to once.
        if (director && !branching && !branchRoot.empty()) {
            std::optional<PendingLead> lead;
            {
                std::lock_guard<std::mutex> l(leadMutex);
                lead.swap(pendingLead);
            }
            const size_t sections = tas::Course(*level, content, category).sectionEnds().size();
            if (lead && lead->through > 0 && lead->through < sections) {
                std::lock_guard<std::mutex> l(branchMutex);
                branch = tas::BranchPlan(lead->prefix, lead->through, static_cast<int>(sections), 0.5);
                branching = branch.active();
                if (branching) {
                    branchFile = tasFilePath(levelId, category, branchRoot);
                    branchVerifier.start();
                    director->think(tas::Thought{"decide", "branch", {static_cast<double>(lead->through), static_cast<double>(lead->lead)}, {}});
                    char line[200];
                    std::snprintf(line, sizeof line, "Branche de l'IA : les sections 1 à %zu gardées (%.3f s d'avance), le reste entraîné", lead->through,
                                  static_cast<double>(lead->lead));
                    say(line);
                }
            }
        }
        const bool branchRound = branch.roundIsBranch(round);
        lastBranch = branchRound;
        opt.waitLeads.clear();
        waitRoundKey.clear();
        // 2.118: a new best run: its waits (the candidates that finish sooner verified now, the round started from them).
        // 2.119: and its arenas (planArenas), when no wait asks for the round.
        for (int again = 0; (waitsOn || arenasOn || routesOn) && !branchRound && again < 2 && !training.stop.load(); ++again) {
            std::vector<InputFrame> b;
            int64_t bm = 0;
            {
                std::lock_guard<std::mutex> l(keepMutex);
                b = best;
                bm = bestMs;
            }
            if (b.empty() || bm == waitsFor) break;
            waitsFor = bm;
            if (waitsOn) waitPlan = planWaits(*rzSimsFor(1).front(), b, [&](const std::string& k) { return waitRounds[k] >= kWaitRounds; }, std::string());
            else waitPlan.reset();
            if (!waitPlan && arenasOn)
                waitPlan = planArenas(*rzSimsFor(1).front(), b, [&](const std::string& k) { return waitRounds[k] >= kArenaRounds; });
            // 2.120: and its moving platforms (planPlatforms), when neither a wait nor an arena asks for the round.
            if (!waitPlan && platformRounds)
                waitPlan = planPlatforms(*rzSimsFor(1).front(), b, [&](const std::string& k) { return waitRounds[k] >= kPlatformRounds; });
            // 2.123: and its route graph (planRoutes), when nothing before asks for the round.
            if (!waitPlan && routesOn) waitPlan = planRoutes(*rzSimsFor(1).front(), b, [&](const std::string& k) { return waitRounds[k] >= kRouteRounds; });
            drainAll();
        }
        leadBreak = false;
        leadCanBranch = director && !branching && !branchRoot.empty();
        opt.onRun = branchRound ? std::function<void(const std::vector<InputFrame>&, float, const std::string&)>(branchOnRun) : mainOnRun;
        std::vector<PhaseSrc> branchSrc;
        if (branching && !branch.best().empty()) branchSrc.push_back({branch.best(), "la branche"});
        // (the sources of a realignment, to do it again only when they changed)
        auto keyOf = [](const std::vector<PhaseSrc>& runs) {
            std::string key;
            for (const PhaseSrc& r : runs) {
                uint64_t h = 1469598103934665603ull;  // FNV-1a over the keys held of every frame
                for (const InputFrame& f : r.run) h = (h ^ (f.held + 0x9E37u * f.choice + 0x7Fu * f.flags)) * 1099511628211ull;
                key += std::to_string(r.run.size()) + ":" + std::to_string(h) + ";";
            }
            return key;
        };
        if (branchRound && !training.stop.load()) {
            // The branch's prefix realigned on every source (its own best, the best run, the guides...),
            // when they changed.
            std::vector<PhaseSrc> runs = phaseSources(branchSrc);
            runs.push_back({branch.prefix(), "le début de la branche"});
            if (const std::string key = keyOf(runs); runs.size() >= 2 && key != branchPhaseKey) {
                branchPhaseKey = key;
                realignRuns(runs, {tas::PhaseLead{runs.size() - 1, branch.through(), 0.0f}}, phaseBudget);
                drainAll();
            }
        } else if (phaseRounds && !training.stop.load()) {
            // The phase splice, when its sources changed (the best run, a --phase-source file, the branch).
            const std::vector<PhaseSrc> runs = phaseSources(branchSrc);
            const std::string key = keyOf(runs);
            if (runs.size() >= 2 && key != phaseKey) {
                phaseKey = key;
                training.edit([&](TasProgress& p) {
                    p.phase = TasPhase::Searching;
                    p.round = round;
                });
                realignRuns(runs, {}, phaseBudget);
                drainAll();
            }
        }
        std::unique_lock<std::mutex> kl(keepMutex);
        std::unique_lock<std::mutex> bl(branchMutex);
        focusFirst = focusLast = 0;
        opt.startRun.clear();
        opt.guides = guideRuns;
        // The --phase-source runs are guides of the round too (read again: another training's best
        // run as it is now): their frames offered to every section, realigned in phase, re-joined.
        std::string phaseGuideKey;
        for (const std::string& f : phaseFiles) {
            std::vector<InputFrame> r;
            std::string why;
            if (!tas::readSeedReplay(f, levelId, r, why) || r == best || (branch.active() && r == branch.best())) continue;
            phaseGuideKey += std::to_string(r.size()) + ",";
            opt.guides.push_back(std::move(r));
        }
        if (branchRound) {
            if (adviceBoard) adviceBoard->roundBreak = false;  // (a splice advice waits for a round of the best run)
            // The branch: from its best (its prefix kept, the windows after it), or from its prefix.
            roundFrom = branch.bestMs();
            opt.splice = false;  // (an assemblage from the load would leave the prefix)
            if (!best.empty() && best != branch.best()) opt.guides.push_back(best);
            if (!branch.best().empty()) {
                opt.seedRun = branch.best();
                opt.keepSeedSections = 0;
                if (untilStopped) std::tie(focusFirst, focusLast) = branch.window(round);
            } else {
                opt.seedRun.clear();
                opt.startRun = branch.prefix();
            }
        } else {
            roundFrom = bestMs;
            if (!branch.best().empty() && branch.best() != best) opt.guides.push_back(branch.best());
            // The guides spliced again when the best run (or the branch's) changed (the splice is deterministic).
            const std::string key = std::to_string(bestMs) + "/" + std::to_string(branch.bestMs()) + "/" + phaseGuideKey;
            opt.splice = !opt.guides.empty() && splicedFrom != key;
            splicedFrom = key;
            // 2.104: an advice « raccorder la course de départ »: the run the training started from is a
            // guide of this round's splice (section by section, the fastest way among it and the best run).
            if (adviceBoard)
                if (auto sa = adviceBoard->takeSplice()) {
                    if (!seedRun.empty() && seedRun != best) {
                        opt.guides.push_back(seedRun);
                        opt.splice = true;
                        spliceAdvice = sa->id;
                        spliceFrom = bestMs;
                        say("Conseil " + std::to_string(sa->id) + " : la course de départ guide l'assemblage de ce tour");
                    } else {
                        adviceBoard->finish(sa->id, "no_seed");
                    }
                }
            if (!best.empty()) {
                opt.seedRun = best;
                opt.keepSeedSections = 0;
                // (with the portfolio, from the first round: its strategies need a best run and a window)
                if (untilStopped && (round > 1 || portfolio) && planner.sections() > 0) std::tie(focusFirst, focusLast) = planner.next(round);
                // 2.114 (docs/TAS.md « Les zones »): under the simulation 22 a section plays the same whatever the time it
                // is reached: --zones puts the round's main search where the time pays (the allocator's best score: its
                // gains for its time, its gap to its floor, the least searched), not on the earliest section.
                if (zones && focusFirst > 0) {
                    std::lock_guard<std::mutex> l(bookMutex);
                    if (const int z = alloc.pick(); z >= 0) focusFirst = focusLast = z + 1;
                }
                // 2.118 (docs/TAS.md « Les attentes devant un mécanisme »): the best run waits before a mechanism that a key
                // opens sooner: this round searches the section where that key is pressed, the candidates offered to its beam.
                if (waitPlan && waitPlan->section >= 0 && planner.sections() > 0) {
                    focusFirst = focusLast = std::clamp(waitPlan->section + 1, 1, planner.sections());
                    opt.waitLeads = waitPlan->leads;
                    waitRoundKey = waitPlan->key;
                    waitRoundSource = waitPlan->source;
                }
                // 2.106: « Concentrer les essayeurs ici »: the window of this round starts at the section asked.
                if (adviceBoard && planner.sections() > 0)
                    if (auto fa = adviceBoard->takeFocus()) {
                        focusFirst = std::clamp(fa->section, 1, planner.sections());
                        focusLast = std::min(planner.sections(), focusFirst + planner.width() - 1);
                        focusAdvice = fa->id;
                        opt.waitLeads.clear();  // (2.118: the administrator's focus first: no round on a wait)
                        waitRoundKey.clear();
                        focusFrom = bestMs;
                        say("Conseil " + std::to_string(fa->id) + " : les essayeurs se concentrent sur les sections " + std::to_string(focusFirst) + " à " +
                            std::to_string(focusLast));
                    }
            } else if (round > 1 && !partialRun.empty()) {
                // No run yet: from where the last round got to (its sections kept), with a longer round.
                opt.seedRun = partialRun;
                opt.keepSeedSections = partialSections;
                say("Pas encore de course : le tour " + std::to_string(round) + " repart de la section " + std::to_string(partialSections + 1));
            }
        }
        bl.unlock();
        kl.unlock();
        partialRun.clear();
        partialSections = 0;
        training.candidateMs = 0;
        training.closeWindow();  // the last round's attempts stay in their own window
        opt.windowFirst = focusFirst;
        opt.windowLast = focusLast;
        // 2.106: the front said (where the essayeurs are, what the last round gained there); each new pass over the
        // level searches deeper (a wider beam: other ways than the last pass's).
        if (!waitRoundKey.empty() && focusAdvice == 0 && waitPlan) {
            if (director && waitPlan->source == "route")
                director->think(tas::Thought{"decide", "route_focus",
                                             {static_cast<double>(waitPlan->seconds), static_cast<double>(focusFirst), static_cast<double>(opt.waitLeads.size()),
                                              static_cast<double>(waitPlan->planSeconds)},
                                             {}});
            else if (director && waitPlan->source == "platform")
                director->think(tas::Thought{"decide", "platform_focus",
                                             {static_cast<double>(waitPlan->seconds), static_cast<double>(focusFirst), static_cast<double>(opt.waitLeads.size()),
                                              static_cast<double>(waitPlan->planSeconds)},
                                             waitPlan->what});
            else if (director && waitPlan->source == "arena")
                director->think(tas::Thought{"decide", "arena_focus",
                                             {static_cast<double>(waitPlan->seconds), static_cast<double>(focusFirst), static_cast<double>(opt.waitLeads.size()),
                                              static_cast<double>(waitPlan->planSeconds)},
                                             waitPlan->what});
            else if (director)
                director->think(tas::Thought{"decide", "wait_focus",
                                             {static_cast<double>(waitPlan->seconds), static_cast<double>(focusFirst), static_cast<double>(opt.waitLeads.size())},
                                             waitPlan->what});
        } else if (!branchRound && planner.mode() == tas::WindowPlanner::Mode::Frontier && focusFirst > 0 && focusAdvice == 0) {
            // (--zones: deeper at each round a section is searched again)
            int pass = planner.pass();
            if (zones) {
                std::lock_guard<std::mutex> l(bookMutex);
                pass = 1 + book[static_cast<size_t>(focusFirst - 1)].rounds;
            }
            opt.beam = baseBeam * (1 + (pass - 1) % 3);
            if (director)
                director->think(tas::Thought{"decide", "frontier",
                                             {static_cast<double>(focusFirst), static_cast<double>(planner.sections()), static_cast<double>(allThreads),
                                              static_cast<double>(pass), static_cast<double>(lastRoundGain) / 1000.0},
                                             {}});
        }
        training.edit([&](TasProgress& p) {
            p.phase = TasPhase::Searching;
            p.round = round;
            p.focusFirst = focusFirst;
            p.focusLast = focusLast;
        });
        if (untilStopped) {
            const std::string who = branchRound ? "Tour " + std::to_string(round) + " (branche)" : "Tour " + std::to_string(round);
            if (focusFirst > 0)
                say(who + " : sections " + std::to_string(focusFirst) + " à " + std::to_string(focusLast) + ", le reste suit " +
                    (branchRound ? "la meilleure course de la branche" : "la meilleure course"));
            else if (branchRound) say(who + " : depuis la fin de la section " + std::to_string(branch.through()) + " de la branche");
            else say(who + " : tout le niveau");
        }
        // 2.106: a Target advice's worker has a core of its own: the round's search takes one less.
        opt.threads = std::max(1, allThreads - (adviceArm && adviceArm->working() && allThreads > 1 ? 1 : 0));
        opt.firstWorker = allThreads - opt.threads;  // (2.113: the essayeur of an advice's worker is the first one)
        // 2.111 (docs/TAS.md « Le partage des essayeurs », Allocation.h): the front keeps priority, but the section
        // worth the most time after it (its gains for its time, its gap to its theoretical time, the least searched)
        // gets the essayeurs the front does not need — a search of its own, beside the front's, the rest of the
        // level following the best run. Not in a branch's rounds, nor for « Concentrer les essayeurs ici ».
        int sideSection = -1, sideTrainers = 0;
        // (2.118: a round on a wait keeps every essayeur on its section)
        if (sharing && !branchRound && focusFirst > 0 && focusAdvice == 0 && waitRoundKey.empty() && planner.mode() == tas::WindowPlanner::Mode::Frontier &&
            !best.empty()) {
            const tas::SectionAllocator::Plan plan = alloc.plan(focusFirst - 1, opt.threads);
            if (plan.other >= 0 && plan.otherTrainers > 0) {
                sideSection = plan.other;
                sideTrainers = plan.otherTrainers;
                opt.threads = plan.frontTrainers;
                if (director) {
                    director->lend(sideTrainers, sideSection);
                    director->think(tas::Thought{"decide", "share",
                                                 {static_cast<double>(focusFirst), static_cast<double>(plan.frontTrainers), static_cast<double>(sideSection + 1),
                                                  static_cast<double>(sideTrainers)},
                                                 {}});
                }
                say("Partage : " + std::to_string(plan.frontTrainers) + " essayeur(s) sur le front (section " + std::to_string(focusFirst) + "), " +
                    std::to_string(sideTrainers) + " sur la section " + std::to_string(sideSection + 1));
            }
        }
        {
            std::lock_guard<std::mutex> l(bookMutex);
            std::fill(trainersNow.begin(), trainersNow.end(), 0);
            if (focusFirst > 0 && focusFirst <= static_cast<int>(nSections))
                trainersNow[static_cast<size_t>(focusFirst - 1)] += opt.threads;
            else if (!trainersNow.empty())
                trainersNow[std::min(nSections - 1, static_cast<size_t>(branchRound ? branch.through() : 0))] += opt.threads;
            if (sideSection >= 0) trainersNow[static_cast<size_t>(sideSection)] += sideTrainers;
        }
        // 2.113: a round over the whole level (the first phase): its essayeurs move with the beam, section by section.
        stageTrainers = focusFirst > 0 ? 0 : opt.threads;
        publishTheory();
        const auto roundStarted = std::chrono::steady_clock::now();
        tas::SearchOutcome sideOut;
        std::atomic<int64_t> sideOffered{0};
        std::thread sideThread;
        if (sideSection >= 0) {
            tas::SearchOptions so = opt;
            so.threads = sideTrainers;
            so.windowFirst = so.windowLast = sideSection + 1;
            so.portfolio = nullptr;  // (the beam alone: the portfolio's strategies are the front's)
            // (2.113: its essayeurs — the last ones, lent — counted and shown live; the director never plans for it)
            so.firstWorker = opt.firstWorker + opt.threads;
            so.boundRule = portfolio ? portfolio->boundRule : 2;
            so.beam = baseBeam;
            so.seed = opt.seed * 31u + 7u;
            so.splice = false;
            so.onStage = nullptr;
            so.onSection = nullptr;
            so.onWindowEnd = nullptr;
            const auto onRunNow = opt.onRun;
            so.onRun = [onRunNow, &sideOffered](const std::vector<InputFrame>& run, float clock, const std::string&) {
                const int64_t c = clockMs(clock);
                int64_t old = sideOffered.load();
                while ((old == 0 || c < old) && !sideOffered.compare_exchange_weak(old, c)) {
                }
                if (onRunNow) onRunNow(run, clock, "side");
            };
            const std::string tag = "[section " + std::to_string(sideSection + 1) + "] ";
            so.log = [&say, tag](const std::string& s) { say(tag + s); };
            sideThread = std::thread([&content, &level, so, &sideOut] { sideOut = tas::search(content, *level, so); });
        }
        const tas::SearchOutcome found = tas::search(content, *level, opt);
        lastNothing = !found.found;
        if (!waitRoundKey.empty()) {
            ++waitRounds[waitRoundKey];  // (searched: the next round goes back to the front, unless a new best run waits again)
            waitPlan.reset();
        }
        if (sideThread.joinable()) sideThread.join();
        if (director) director->lend(0, -1);
        {
            // What each section got (CPU time) and gave (the gain verified this round), for the allocation.
            drainAll();
            const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - roundStarted).count();
            const int64_t now = branchRound ? branch.bestMs() : bestMs;
            const int64_t total = roundFrom > 0 && now > 0 ? std::max<int64_t>(0, roundFrom - now) : 0;
            const int64_t so = sideOffered.load();
            lastSideGain = sideSection >= 0 && so > 0 && total > 0 && now >= so ? total : 0;  // (the best verified is the side's)
            std::lock_guard<std::mutex> l(bookMutex);
            if (!branchRound && focusFirst > 0) {
                alloc.record(focusFirst - 1, wall * opt.threads, static_cast<double>(total - lastSideGain));
                ++book[static_cast<size_t>(focusFirst - 1)].rounds;
            }
            if (sideSection >= 0) {
                alloc.record(sideSection, wall * sideTrainers, static_cast<double>(lastSideGain));
                ++book[static_cast<size_t>(sideSection)].rounds;
            }
            alloc.nextRound();
        }
        if (focusAdvice > 0) {
            // The advice's round: what it gained (its runs verified like any other).
            drainAll();
            adviceBoard->focused(focusAdvice, focusFrom > 0 && bestMs > 0 && bestMs < focusFrom ? focusFrom - bestMs : 0);
            focusAdvice = 0;
        }
        if (spliceAdvice > 0) {
            // The advice's splice: where it finished, what it gained (its run verified like any other).
            const int64_t sc = found.spliceClock >= 0.0f ? clockMs(found.spliceClock) : 0;
            adviceBoard->spliced(spliceAdvice, sc, sc > 0 && spliceFrom > 0 && sc < spliceFrom ? spliceFrom - sc : 0);
            spliceAdvice = 0;
        }
        // 2.106: an earlier arrival at the front's end that gives nothing at the finish (absorbed further on: a
        // platform's cycle, a door, a wait) is no improvement: said so.
        if (director && !branchRound && planner.mode() == tas::WindowPlanner::Mode::Frontier && focusFirst > 0 && clockMs(found.clock) >= roundFrom)
            for (const auto& e : found.early)
                if (static_cast<int>(e.sections) == focusFirst && e.lead >= 0.1f) {
                    director->think(tas::Thought{"observe", "absorbed", {static_cast<double>(focusFirst), static_cast<double>(e.lead)}, {}});
                    if (!rendezvousOn) {
                        std::lock_guard<std::mutex> l(bookMutex);
                        book[static_cast<size_t>(focusFirst - 1)].verdict = 1;
                        book[static_cast<size_t>(focusFirst - 1)].leadMs = clockMs(e.lead);
                    }
                    break;
                }
        // 2.111 (docs/TAS.md « Le rendez-vous »): the round's early arrivals that did not re-join the best run are
        // steered back onto it (its rest spliced from where they meet it); what they become judges their section.
        if (rendezvousOn && !branchRound && !training.stop.load()) {
            std::vector<tas::SearchOutcome::EarlyArrival> early = found.early;
            early.insert(early.end(), sideOut.early.begin(), sideOut.early.end());
            std::vector<InputFrame> ref;
            {
                std::lock_guard<std::mutex> l(keepMutex);
                ref = best;
            }
            rendezvousEarly(early, ref, std::clamp(opt.budgetSeconds * 0.1, 10.0, 60.0));
        }
        publishTheory();
        if (phaseRounds && !found.early.empty() && !training.stop.load()) {
            // The round's arrivals earlier than the best run that did not re-join it: realigned on
            // every source (docs/TAS.md « Le réalignement de phase »), the largest leads first.
            drainAll();
            std::vector<PhaseSrc> runs = phaseSources(branchSrc);
            std::vector<tas::PhaseLead> leads;
            for (const auto& e : found.early) {
                runs.push_back({e.run, "une arrivée en avance (section " + std::to_string(e.sections) + ")"});
                leads.push_back({runs.size() - 1, e.sections, e.lead});
            }
            std::stable_sort(leads.begin(), leads.end(), [](const tas::PhaseLead& a, const tas::PhaseLead& b) { return a.lead > b.lead; });
            realignRuns(runs, leads, phaseBudget);
            drainAll();
        }
        // 2.114 (docs/TAS.md « L'assemblage des meilleures sections »): the round's early arrivals in the pool, the round's
        // runs verified, then the assembly on every thread (a tenth of the round, 10 to 60 s; nothing new to try: at once).
        if (assemblyOn && !training.stop.load()) {
            for (const tas::SearchOutcome* o : std::initializer_list<const tas::SearchOutcome*>{&found, &sideOut})
                for (const auto& e : o->early) pool(e.run, "early", e.sections, e.clock);
            drainAll();
            researchNow = !waitRoundKey.empty();
            pokeAssembly(allThreads, std::clamp(opt.budgetSeconds * 0.1, 10.0, 60.0));
            waitAssembly();
            researchNow = false;
            drainAll();
        }
        // 2.118: the round on a wait gained nothing, but arrived at its section's end sooner (the passage opened sooner)
        // in another state: the earliest such arrival is carried to the finish by a branch (the director commits one to
        // it at the next round, as to a lead of the trajectories), its sections after searched from it.
        if (!waitRoundKey.empty() && !training.stop.load() && opt.onLead) {
            // (the largest lead whose way never goes through a solid: a branch keeps its prefix as it is, so every run of a
            // branch on a prefix that does is refused — measured on seed 104 of the A/B: the prefix in a solid at 29.358 s, its
            // branch's six runs from 1:22.967 refused)
            std::vector<const tas::SearchOutcome::EarlyArrival*> order;
            for (const auto& e : found.early)
                if (static_cast<int>(e.sections) == focusFirst && e.lead >= kBranchLead) order.push_back(&e);
            std::stable_sort(order.begin(), order.end(), [](const auto* a, const auto* b) { return a->lead > b->lead; });
            const tas::SearchOutcome::EarlyArrival* top = nullptr;
            for (const auto* e : order) {
                if (const float at = rzSimsFor(1).front()->clipAt(e->run); at >= 0.0f) {
                    char line[200];
                    std::snprintf(line, sizeof line, "Attente : l'arrivée %.3f s plus tôt passe à travers un solide à %.3f s : pas de branche sur elle",
                                  static_cast<double>(e->lead), static_cast<double>(at));
                    say(line);
                    continue;
                }
                top = e;
                break;
            }
            // (its section solved sooner: the wait is not searched again; carried by a branch unless the round gained half
            // as much already)
            if (top) waitRounds[waitRoundKey] = kWaitRounds;
            if (top && roundFrom - bestMs < clockMs(top->lead) / 2) {
                char line[200];
                std::snprintf(line, sizeof line, "%s : la section %d finie %.3f s plus tôt sans course plus rapide ; une branche la gardera",
                              waitRoundSource == "arena" ? "Arène" : waitRoundSource == "platform" ? "Plateformes" : waitRoundSource == "route" ? "Routes" : "Attente", focusFirst,
                              static_cast<double>(top->lead));
                say(line);
                opt.onLead(top->run, top->sections, top->lead, waitRoundSource);
            }
        }
        if (portfolio) {
            training.edit([&](TasProgress& p) { p.strategies = strategiesNow(); });
            say("Portefeuille, gains trouvés : " + [&] {
                std::string s;
                for (const tas::FoundGain& g : portfolio->gains()) {
                    char b[96];
                    std::snprintf(b, sizeof b, "%s%s %.3f -> %.3f à %.0f s", s.empty() ? "" : " ; ", tas::strategyLabel(g.arm).c_str(), static_cast<double>(g.from),
                                  static_cast<double>(g.to), static_cast<double>(g.atMs) / 1000.0);
                    s += b;
                }
                return s.empty() ? std::string("aucun") : s;
            }());
        }
        if (!found.found) {
            lastWhy = found.why;
            say("Aucune course trouvée (" + found.why + ") après " + std::to_string(training.explored.load()) + " essais.");
            continue;
        }
        // The run kept at the round's end (verified like the others; usually already done).
        if (branchRound && onBranch(found.inputs)) {
            if (branchAtomic.load() == 0 || clockMs(found.clock) < branchAtomic.load()) branchVerifier.submit(found.inputs, clockMs(found.clock), found.bestSource);
        } else if (bestAtomic.load() == 0 || clockMs(found.clock) < bestAtomic.load()) {
            training.edit([](TasProgress& p) { p.phase = TasPhase::Verifying; });
            verifier.submit(found.inputs, clockMs(found.clock), found.bestSource);
        }
        drainAll();
        if (writeFailed) break;
    } while (untilStopped && !training.stop.load());
    if (adviceArm) adviceArm->stopWorkers();  // (its runs go to the verifier: stopped first)
    {
        // (the assembly too: its run goes to the verifier)
        std::lock_guard<std::mutex> l(assemblyRunner.m);
        assemblyRunner.quit = true;
    }
    assemblyRunner.cv.notify_all();
    if (assemblyRunner.t.joinable()) assemblyRunner.t.join();
    mapDone = true;
    if (mapThread.joinable()) mapThread.join();
    if (portfolio && !training.progressFile.empty()) {
        verifier.drain();
        writeCandidate();  // (the last candidate, with the training's last runs)
    }
    if (branching) branchVerifier.stop();
    verifier.stop();
    if (valueSys) {
        valueSys->stop();  // (the learner stopped, its files saved)
        training.edit([&](TasProgress& p) { p.value = tas::valueStatusOf(*valueSys); });
        say(valueSys->summary());
    }
    if (writeFailed) return finish(TasPhase::Failed, "Écriture impossible dans " + Paths::toUtf8(file.parent_path()), 1);

    if (bestMs == 0)
        return finish(untilStopped ? TasPhase::Stopped : TasPhase::Failed, "Aucune course vérifiée" + (lastWhy.empty() ? std::string() : " (" + lastWhy + ")"),
                      untilStopped ? 0 : 1);
    return finish(TasPhase::Stopped, training.stop.load() ? "Entraînement arrêté : " + formatRunTime(bestMs) : std::string(), 0);
}
