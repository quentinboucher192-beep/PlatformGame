// ADMINISTRATION › TAS › « Meilleure course » (2.106, 2.109, docs/TAS.md « Meilleure course »): the best
// potential the essayeurs are computing now — the leading candidate of the training (the run furthest ahead of
// the TAS where it reached: partial, its finish estimated, or whole and verified; written by cosmic_tas next to its
// progress file), live; the training stopped, its last one (its date) — and the theoretical potential (the sum of
// the best time of each section in this training: never a single run, said). Before any candidate, the best run
// verified on this computer (said). Played by the game itself (ReplayPlayback, drawn by its renderer: play / pause,
// frame by frame, speeds, a click on the timeline), up to where it reached, against the TAS the level shows today:
// every stretch where it gains or loses, circled with its delta on the real map, on the timeline and per section
// — the gap curve of both replays' recorded trajectories and splits (game/ghost/ReplayGap.h), never made up.
// The advice sent are drawn too (their frames on the map, their passages on the timeline); a circle inside the
// frame of an advice whose run was kept is that advice's (« conseil n°2 · −0,025 s »): a click opens it.
// Live: read again when the training writes a faster run. Every text measured (AdminTas::text fits and elides).

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <future>
#include <optional>

#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Tasks.h"
#include "engine/input/InputManager.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "game/gameplay/GameRenderer.h"
#include "game/player/Player.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/LevelProgress.h"
#include "game/ghost/GhostStore.h"
#include "game/ghost/ReplayGap.h"
#include "game/ghost/ReplayPlayback.h"
#include "game/tas/TasFile.h"
#include "game/tas/TasTraining.h"
#include "ui/screens/AdminTas.h"
#include "ui/screens/AdminTasParts.h"
#include "ui/widgets/Charts.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

using namespace tasadmin;
using namespace tasmap;

/// What « Meilleure course » shows for a pair (read on a thread): the runs, the level, the gap.
struct BestLoaded {
    std::optional<ReplayData> best, ref;
    std::optional<LevelData> level;
    int64_t bestMs = 0, refMs = 0;  // bestMs 0: the run so far (no whole run verified yet)
    std::vector<TasSplit> bestSplits, refSplits;
    bool partial = false, compared = false;
    std::vector<std::pair<double, int64_t>> gap;  // (the best run's time, its gap on the TAS there in ms)
    std::vector<GapMark> marks;
    std::vector<int64_t> bestSections, refSections;
    std::string why;  // nothing to show: why (French)
    /// 2.109: the leading candidate shown (seq 0: none — the best run verified here shown instead), the best time
    /// of each section in the training (the potential), whether the training runs (else: its last candidate).
    TasCandidate cand;
    std::vector<TasSectionBest> potential;
    bool running = false;
    int64_t endMs = 0;  // the candidate's clock where its replay ends (where it reached)
};

/// The best run shown: what was read on a thread (the runs, the level, the gap), its playback and its renderer.
struct AdminTas::BestView {
    std::string key;
    std::future<BestLoaded> reading;
    bool loaded = false;
    BestLoaded data;
    std::string mount;
    std::unique_ptr<ReplayPlayback> playback;
    std::unique_ptr<GameRenderer> renderer;
    size_t terrainLeft = 1;
    bool playing = false;
    int speed = 2;
    float acc = 0.0f;
    float checkedAt = -100.0f;
    MapView map;
    int cursor = -1;  // the circle chosen with the keys (the timeline focused)
    ~BestView() {
        playback.reset();
        if (reading.valid()) reading.wait();
    }
};

namespace {

const Color kGold{255, 207, 90, 255};
const Color kGreen{95, 227, 138, 255};
const Color kRed{255, 107, 107, 255};
const Color kCyan{89, 215, 255, 255};
const Color kCard{18, 25, 51, 240};
const Color kCardLine{39, 50, 92, 255};
const Color kInk{10, 15, 34, 255};
constexpr float kSpeeds[3] = {0.25f, 0.5f, 1.0f};
constexpr const char* kSpeedLabels[3] = {"×0,25", "×0,5", "×1"};

/// What « Meilleure course » shows for a pair: read on a thread. `live`: the progress of the training under way
/// (none: its file on disk, the last training's).
BestLoaded loadBest(const ContentDatabase* content, const std::string& levelId, RunCategory cat, const std::string& hash, int sections,
                    std::optional<TasProgress> live) {
    BestLoaded L;
    // The TAS the level shows today: the fastest valid run of the installed and the downloaded ones.
    if (auto ref = tasFor(levelId, cat, hash)) {
        L.refMs = ref->timeMs;
        L.refSplits = ref->splits;
        L.ref = loadTasReplay(*ref);
    }
    // 2.109: the leading candidate of the training (its replay next to its progress file), the section bests.
    const fs::path progressFile = TasTraining::progressFileFor({levelId, cat});
    L.running = live.has_value();
    if (!live)
        if (auto t = FileUtil::readText(progressFile)) live = TasProgress::parse(*t);
    if (live && (live->levelId != levelId || live->category != cat)) live.reset();
    if (live && live->candidate.seq > 0) {
        std::string err;
        auto c = GhostStore::loadReplay(tasCandidateFileFor(progressFile), &err);
        if (c && c->exact() && c->levelId == levelId && c->levelHash == hash && c->simVersion == kSimulationVersion && c->frames.size() > 2) {
            L.best = std::move(c);
            L.cand = live->candidate;
            L.endMs = L.best->durationMs;
            L.bestMs = L.cand.verified ? L.cand.clockMs : 0;
            L.partial = !L.cand.verified;
            // (its checkpoints in the course's order: the TAS's of the same rank)
            for (size_t k = 0; k < L.cand.splits.size(); ++k) L.bestSplits.push_back({k < L.refSplits.size() ? L.refSplits[k].checkpoint : std::string(), L.cand.splits[k]});
        }
    }
    if (live) L.potential = live->sectionBests;
    // Before any candidate: the best run verified on this computer, else the run so far of the training.
    if (L.cand.seq > 0) {
    } else if (auto b = bestTasAmong(levelId, cat, hash, {TasTraining::localRoot()})) {
        L.bestMs = b->timeMs;
        L.bestSplits = b->splits;
        L.best = loadTasReplay(*b, TasTraining::localRoot());
    }
    if (!L.best) {
        std::string err;
        auto part = GhostStore::loadReplay(TasTraining::partialFile({levelId, cat}), &err);
        if (part && part->exact() && part->levelId == levelId && part->levelHash == hash && part->simVersion == kSimulationVersion) {
            L.best = std::move(part);
            L.partial = true;
        }
    }
    if (!L.best) {
        L.why = "Pas encore de course : la première que l'entraînement vérifie (ou ses premières sections) s'affiche ici.";
        return L;
    }
    L.level = content->loadLevel(levelId);
    if (!L.level) {
        L.why = "Ce niveau n'est pas installé dans ce jeu.";
        L.best.reset();
        return L;
    }
    // (the level's sections: the TAS's checkpoints, a whole run's — the training's count may not be known here)
    sections = std::max({sections, static_cast<int>(L.refSplits.size()) + 1, L.bestMs > 0 ? static_cast<int>(L.bestSplits.size()) + 1 : 0});
    L.bestSections = sectionTimes([&] {
        std::vector<int64_t> v;
        for (const TasSplit& s : L.bestSplits) v.push_back(s.timeMs);
        return v;
    }(), L.bestMs, sections);
    if (L.cand.seq > 0 && !L.cand.verified) {
        // A partial candidate: the sections it has done.
        int64_t prev = 0;
        for (const TasSplit& s : L.bestSplits) {
            if (s.timeMs <= prev) break;
            L.bestSections.push_back(s.timeMs - prev);
            prev = s.timeMs;
        }
    }
    L.refSections = sectionTimes([&] {
        std::vector<int64_t> v;
        for (const TasSplit& s : L.refSplits) v.push_back(s.timeMs);
        return v;
    }(), L.refMs, sections);
    // The gap, from both replays' recorded trajectories and splits (exact at the checkpoints and the exit).
    // A partial candidate: up to where it reached (not finished: the gap there, estimated along the route).
    const int64_t until = L.bestMs > 0 ? L.bestMs : L.cand.seq > 0 ? L.endMs : 0;
    if (until > 0 && L.ref && L.best->frames.size() > 2 && L.ref->frames.size() > 2) {
        const LevelProgressTrack track = buildProgressTrack(*L.level, *content);
        if (track.valid()) {
            const RouteRun br = RouteRun::fromReplay(*L.best, track);
            GapRun run;
            run.run = &br;
            for (const TasSplit& s : L.bestSplits) run.splitsMs.push_back(s.timeMs);
            run.durationMs = until;
            run.finished = L.bestMs > 0;
            GapReference ref;
            ref.run = RouteRun::fromReplay(*L.ref, track);
            for (const TasSplit& s : L.bestSplits) {
                int64_t at = -1;
                for (const TasSplit& r : L.refSplits)
                    if (r.checkpoint == s.checkpoint) at = r.timeMs;
                ref.atSplitsMs.push_back(at);
            }
            ref.finishMs = L.refMs;
            const GapCurve c = gapCurve(run, ref, static_cast<double>(until) / 1000.0, 3000);
            for (const GapSample& s : c.samples)
                if (s.hasTime) L.gap.push_back({s.t, s.timeMs});
            const ReplayData& rep = *L.best;
            auto feetAt = [&rep](double t) {
                const size_t i = std::min(rep.frames.size() - 1, static_cast<size_t>(std::max(0.0, t * rep.sampleHz)));
                return Vec2{rep.frames[i].x, rep.frames[i].y};
            };
            auto sectionAt = [&L](double t) {
                int k = 0;
                for (const TasSplit& s : L.bestSplits) k += static_cast<double>(s.timeMs) <= t * 1000.0 ? 1 : 0;
                return k;
            };
            // The estimate between two checkpoints follows each run along the route: a jump of a few frames where one
            // of them leaves it for an instant (a fall, a teleport) is no gain nor loss. A running median over half a
            // second keeps what lasts; the checkpoints stay exact.
            {
                std::vector<std::pair<double, int64_t>> smooth = L.gap;
                const size_t half = 7;
                for (size_t i = 0; i < L.gap.size(); ++i) {
                    std::vector<int64_t> w;
                    for (size_t k = i >= half ? i - half : 0; k <= std::min(L.gap.size() - 1, i + half); ++k) w.push_back(L.gap[k].second);
                    std::nth_element(w.begin(), w.begin() + static_cast<std::ptrdiff_t>(w.size() / 2), w.end());
                    smooth[i].second = w[w.size() / 2];
                }
                for (const GapSample& sm : c.samples)
                    if (sm.exact && sm.hasTime)
                        for (auto& q : smooth)
                            if (std::abs(q.first - sm.t) < 1.0e-6) q.second = sm.timeMs;
                L.gap = std::move(smooth);
            }
            L.marks = gapMarks(L.gap, 10, feetAt, sectionAt);
            L.compared = !L.gap.empty();
        }
    }
    return L;
}

/// The frame of an advice holds a place (world px).
bool inFrame(const TasAdvice& a, Vec2 p) { return a.x1 > a.x0 && p.x >= a.x0 && p.x <= a.x1 && p.y >= a.y0 - 40.0f && p.y <= a.y1 + 40.0f; }

}  // namespace

void AdminTas::drawBestTab(const Row& row, const Rect& r) {
    UIContext& ui = g_.ui;
    const UITheme& th = ui.theme();
    Renderer& R = ui.r();
    InputManager& input = ui.input();
    ResourceManager& res = g_.app.resources();
    const TasProgress* p = mapProgress(row);
    const TasCurveVersion* v = currentVersion(g_, row);
    int nCp = checkpointCount(p, v);
    // (no training here: the run's own checkpoints — a partial candidate's, the TAS's)
    if (best_ && best_->loaded) nCp = std::max({nCp, static_cast<int>(best_->data.bestSplits.size()), static_cast<int>(best_->data.refSplits.size())});
    const std::string key = TasPair{row.local.levelId, row.local.category}.key() + "/" + row.local.hash;
    // Read (again when the training writes a faster run, or its run so far grows: checked every 3 s).
    if (!best_ || best_->key != key) {
        best_ = std::make_shared<BestView>();
        best_->key = key;
    }
    BestView& B = *best_;
    // (the training under way: its progress; a new candidate, new section bests — read again, at most every 2 s)
    const TasTraining::Job* job = g_.tasTraining.jobFor({row.local.levelId, row.local.category});
    const TasProgress* running = job && job->progress && job->state == TasTraining::JobState::Running ? &*job->progress : nullptr;
    const bool changed = running && (running->candidate.seq != B.data.cand.seq || !B.data.running);
    const bool stopped = !running && B.data.running;
    if (!B.reading.valid() && (!B.loaded || (changed && ui.time() - B.checkedAt > 2.0f) || stopped || (!running && !B.data.best && ui.time() - B.checkedAt > 3.0f))) {
        B.checkedAt = ui.time();
        if (!row.local.hash.empty()) {
            const ContentDatabase* content = &g_.content;
            std::optional<TasProgress> live;
            if (running) live = *running;
            B.reading = COSMIC_ASYNC([content, level = row.local.levelId, cat = row.local.category, hash = row.local.hash, n = nCp + 1,
                                                        live = std::move(live)]() mutable { return loadBest(content, level, cat, hash, n, std::move(live)); });
        } else {
            B.loaded = true;  // (no version of the level known here: nothing to compare)
            B.data.why = "empreinte du niveau inconnue";
        }
    }
    if (B.reading.valid() && B.reading.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        std::optional<BestLoaded> got = task::take(B.reading, "Lecture de la meilleure course");
        if (!got) {  // failed (out of memory, told): said instead of the run
            got.emplace();
            got->why = "lecture impossible";
        }
        BestLoaded L = std::move(*got);
        // A new run (or the first): its playback built again; the same run: nothing changes.
        const bool same = B.loaded && L.best && B.data.best && L.best->inputs == B.data.best->inputs && L.refMs == B.data.refMs;
        if (same) {
            // (the same run: its facts and the potential, as read now)
            B.data.cand = L.cand, B.data.potential = L.potential, B.data.running = L.running;
        } else {
            B.playback.reset();
            B.data = std::move(L);
            B.terrainLeft = 1;
            B.renderer = std::make_unique<GameRenderer>();
            if (B.data.best && B.data.level) {
                if (const LevelEntry* le = g_.content.level(row.local.levelId)) B.mount = Paths::toUtf8(le->assetRoot);
                if (!B.mount.empty()) res.pushMount(Paths::fromUtf8(B.mount));
                WorldServices ws{res, g_.app.audio(), g_.content, nullptr, 0.0f, 1.0f};
                B.playback = std::make_unique<ReplayPlayback>(ws, *B.data.level, *B.data.best);
                B.playback->world().silent = true;
                B.renderer->buildProgressive(res, B.playback->world());
                if (!B.mount.empty()) res.popMount();
            }
            B.cursor = -1;
        }
        B.loaded = true;
    }

    // ---------------------------------------------------------------- the header: the candidate, the potential
    const float hh = ui.s(50);
    {
        std::string head;
        Color hc = th.text;
        const BestLoaded& D = B.data;
        const TasCandidate& c = D.cand;
        const std::string tas = formatRunTime(D.refMs);
        if (!B.loaded) {
            head = "Lecture de la candidate en tête…";
            hc = th.textDim;
        } else if (D.best && c.seq > 0 && c.verified) {
            const std::string time = formatRunTime(c.clockMs), delta = seconds(c.clockMs - D.refMs, true);
            head = "Candidate en tête : " + time + ", course entière" + (D.refMs > 0 ? " (" + delta + " vs TAS actuel " + tas + ")" : std::string());
            hc = D.refMs > 0 && c.clockMs < D.refMs ? th.success : th.text;
        } else if (D.best && c.seq > 0) {
            const int done = static_cast<int>(D.bestSplits.size());
            const std::string reach = done >= 1 ? "CP" + std::to_string(done) : std::string("sa première section");
            const std::string at = seconds(done >= 1 ? D.bestSplits.back().timeMs : D.endMs, false), estimate = formatRunTime(c.estimateMs),
                              delta = seconds(c.estimateMs - D.refMs, true);
            head = "Candidate en tête : " + reach + " à " + at + " · fin estimée " + estimate + (D.refMs > 0 ? " (" + delta + " vs TAS actuel " + tas + ")" : std::string());
            hc = D.refMs > 0 && c.estimateMs < D.refMs ? th.success : th.text;
        } else if (!D.best) {
            head = D.why;
            hc = th.textDim;
        } else if (D.partial) {
            head = "Course en cours de calcul : ses premières sections, jusqu'où elle va (pas encore de comparaison).";
            hc = th.textDim;
        } else {
            // (no candidate yet: the best run verified on this computer, said)
            const std::string time = formatRunTime(D.bestMs), delta = seconds(D.bestMs - D.refMs, true);
            head = "Pas encore de candidate · meilleure course vérifiée ici : " + time +
                   (D.refMs <= 0                 ? std::string(" (pas de TAS affiché aujourd'hui pour comparer)")
                    : D.bestMs == D.refMs ? std::string(" (le TAS actuel)")
                                          : " (" + delta + " vs TAS actuel " + tas + ")");
            hc = D.refMs > 0 && D.bestMs < D.refMs ? th.success : th.textDim;
        }
        layout_.bestHeader = {r.x, r.y, r.w, ui.s(26)};
        text(head, layout_.bestHeader, 15, hc, FontFace::Bold);
        // The second line: what the candidate is (or why none), then the theoretical potential (its tooltip: each
        // section's best, where it came from; never a single run).
        const float y2 = r.y + ui.s(27), h2 = ui.s(21);
        std::string state;
        if (B.loaded && c.seq > 0) {
            state = c.verified ? std::string("vérifiée jusqu'à l'arrivée") : std::string("candidate en cours — pas encore vérifiée jusqu'à l'arrivée");
            if (!c.source.empty()) state += " · trouvée par " + tasStrategyLabel(c.source) + " (" + stamp(c.at) + ")";
            state += D.running ? std::string(" · en direct") : " · entraînement arrêté, dernière candidate du " + stamp(c.at);
        } else if (B.loaded) {
            state = D.running ? std::string("L'entraînement n'a pas encore de candidate : la première s'affiche ici dès qu'il en trouve une.")
                              : std::string("Aucun entraînement de cette paire n'a laissé de candidate sur cet ordinateur.");
        }
        // (live: the training's own; stopped: its file's)
        const std::vector<TasSectionBest>& potential = running ? running->sectionBests : D.potential;
        int known = 0;
        int64_t sum = 0;
        const int sections = nCp + 1;
        for (int k = 0; k < sections && static_cast<size_t>(k) < potential.size(); ++k)
            if (potential[static_cast<size_t>(k)].ms > 0) ++known, sum += potential[static_cast<size_t>(k)].ms;
        std::string pot;
        if (known == sections && sum > 0) pot = "Potentiel (meilleures sections) : " + formatRunTime(sum);
        else if (known > 0) pot = "Potentiel : " + std::to_string(known) + " sections sur " + std::to_string(sections) + " mesurées";
        const float pw = pot.empty() ? 0.0f : std::min(r.w * 0.45f, ui.text().measure(pot, FontFace::Bold, ui.s(12.5f)).x + ui.s(18));
        text(state, {r.x, y2, r.w - pw - (pw > 0 ? ui.s(10) : 0.0f), h2}, 12.5f, c.seq > 0 && !c.verified ? th.warm : th.textDim);
        layout_.bestPotential = {};
        if (pw > 0) {
            const Rect pr{r.right() - pw, y2, pw, h2};
            layout_.bestPotential = pr;
            const charts::Pointing pp = charts::pointing(ui, "best_potential", pr);
            R.fillRoundedRect(pr, ui.s(6), kCard);
            R.drawRoundedRect(pr, ui.s(6), pp.any() ? th.accent : kCardLine, 1.0f);
            text(pot, {pr.x + ui.s(9), pr.y, pr.w - ui.s(18), pr.h}, 12.5f, kGold, FontFace::Bold);
            if (pp.any() && charts::showTip(ui, rowTip_, {pr.center().x, pr.bottom()}, pr)) {
                rowTip_.title = known == sections ? "Potentiel : " + formatRunTime(sum) : std::string("Potentiel : incomplet");
                for (int k = 0; k < sections; ++k) {
                    const TasSectionBest* b = static_cast<size_t>(k) < potential.size() && potential[static_cast<size_t>(k)].ms > 0 ? &potential[static_cast<size_t>(k)] : nullptr;
                    rowTip_.rows.push_back({b ? kGold : Color{0, 0, 0, 0}, sectionTabName(k, nCp),
                                            b ? seconds(b->ms, false) + " · " + tasStrategyLabel(b->source) + " · tour " + std::to_string(b->round) : std::string("pas encore mesurée")});
                }
                rowTip_.rows.push_back({Color{0, 0, 0, 0}, "Attention", "la somme des meilleures sections de cet entraînement, pas une seule course"});
            }
        }
    }
    const float top = r.y + hh + ui.s(8);
    const float gap = ui.s(12);
    const float leftW = (r.w - gap) * 0.6f;
    const Rect left{r.x, top, leftW, std::max(0.0f, r.bottom() - top)};
    const Rect right{left.right() + gap, top, std::max(0.0f, r.w - leftW - gap), left.h};
    if (left.h < ui.s(160) || right.w < ui.s(160)) return;
    const BestLoaded& D = B.data;
    ReplayPlayback* pb = B.playback.get();
    const double duration = pb ? static_cast<double>(pb->totalTicks()) / 120.0 : 0.0;
    auto seekTo = [&](double t) {
        if (!pb) return;
        B.playing = false;
        pb->seekTick(static_cast<uint32_t>(std::clamp(t, 0.0, duration) * 120.0));
    };
    // The advice sent (their frames on the map, their passages on the timeline), each one's state.
    const std::vector<TasAdvice> sent = adviceSent(row);
    auto stateOf = [&](int id) -> const TasAdviceState* {
        if (p)
            for (const TasAdviceState& s : p->advice)
                if (s.id == id) return &s;
        return nullptr;
    };
    // The circles: an advice's when its kept run changed the best run inside its frame.
    std::vector<GapMark> marks = D.marks;
    for (GapMark& m : marks)
        for (const TasAdvice& a : sent)
            if (adviceGainMs(stateOf(a.id)) > 0 && inFrame(a, m.at)) m.advice = a.id;
    auto markLabel = [&](const GapMark& m) {
        const std::string d = seconds(m.deltaMs, true);
        return m.advice > 0 ? "conseil n°" + std::to_string(m.advice) + " · " + d : d;
    };

    // ---------------------------------------------------------------- the replay
    const float controlsH = ui.s(30);
    const float timelineH = std::clamp(left.h * 0.26f, ui.s(96), ui.s(170));
    const Rect view{left.x, left.y, left.w, std::max(ui.s(80), left.h - controlsH - timelineH - ui.s(16))};
    layout_.bestReplay = view;
    R.fillRoundedRect(view, ui.s(6), kInk);
    if (pb && B.renderer) {
        if (!B.mount.empty()) res.pushMount(Paths::fromUtf8(B.mount));
        float wdt = 0.0f;
        if (pb->seeking()) {
            pb->advanceFor(8.0);  // 2.126: a few milliseconds per image (the screen keeps its pace)
        } else if (B.playing) {
            wdt = std::clamp(ui.dt(), 0.0f, 0.1f) * kSpeeds[B.speed];
            B.acc += wdt;
            int guard = 0;
            while (B.acc >= kSimDt && guard++ < 24) {
                B.acc -= kSimDt;
                if (!pb->step()) {
                    B.acc = 0.0f;
                    B.playing = false;
                    break;
                }
            }
        }
        if (!pb->seeking()) {
            pb->world().update(wdt);
            pb->maintain(120);
        }
        pb->world().silent = true;
        GameWorld& w = pb->world();
        const float alpha = B.playing && !pb->seeking() ? std::clamp(B.acc / kSimDt, 0.0f, 1.0f) : 1.0f;
        WorldView wv = w.camera().view(static_cast<int>(view.w), static_cast<int>(view.h), alpha);
        const Rect win{wv.topLeft.x, wv.topLeft.y, view.w / wv.scale, view.h / wv.scale};
        wv.topLeft = {win.x - view.x / wv.scale, win.y - view.y / wv.scale};
        wv.origin = view.pos();
        wv.screenW = static_cast<int>(view.w);
        wv.screenH = static_cast<int>(view.h);
        if (B.terrainLeft > 0) B.terrainLeft = B.renderer->bakeTerrain(R, 6.0, &win);
        RenderOptions opt;
        opt.lighting = false;
        R.pushClip(view);
        B.renderer->render(R, res, w, wv, alpha, opt);
        R.setView(WorldView{});
        R.popClip();
        if (!B.mount.empty()) res.popMount();
        layout_.bestShown = true;
        // The clock of the run, its gap on the TAS now (the curve at this instant).
        const double t = static_cast<double>(pb->tick()) / 120.0;
        std::string now = seconds(static_cast<int64_t>(std::llround(t * 1000.0)), false);
        if (!D.gap.empty()) {
            size_t i = 0;
            while (i + 1 < D.gap.size() && D.gap[i + 1].first <= t) ++i;
            now += " · " + seconds(D.gap[i].second, true) + " sur le TAS";
        }
        const float nw = std::min(view.w - ui.s(20), ui.text().measure(now, FontFace::Bold, ui.s(13)).x + ui.s(16));
        const Rect nr{view.x + ui.s(10), view.y + ui.s(10), nw, ui.s(22)};
        R.fillRoundedRect(nr, ui.s(6), Color{8, 12, 28, 210});
        text(now, {nr.x + ui.s(8), nr.y, nr.w - ui.s(16), nr.h}, 13, kGold, FontFace::Bold);
        if (pb->seeking()) {
            R.fillRect(view, Color{4, 6, 14, 170});
            char b[64];
            std::snprintf(b, sizeof b, "Recherche de l'instant… %d %%", static_cast<int>(std::lround(pb->seekProgress() * 100.0f)));
            text(b, {view.x + ui.s(10), view.center().y - ui.s(12), view.w - ui.s(20), ui.s(24)}, 15, th.text, FontFace::Bold, Align::Center);
        }
    } else {
        const std::string msg = !B.loaded ? std::string("Chargement…") : D.why.empty() ? std::string("Replay non disponible.") : D.why;
        paragraph(msg, view.x + ui.s(16), view.center().y - ui.s(20), view.w - ui.s(32), 14, th.textDim, 3);
    }
    R.drawRoundedRect(view, ui.s(6), kCardLine, 1.0f);

    // ---------------------------------------------------------------- its controls
    {
        const float cy = view.bottom() + ui.s(8);
        const std::string labels[4] = {"Début", "‹ Image", B.playing ? "Pause" : "Lecture", "Image ›"};
        const float g = ui.s(6);
        float w[7], total = g * 6 + ui.s(8);
        for (int i = 0; i < 4; ++i) total += w[i] = ui.text().measure(labels[i], FontFace::Bold, ui.s(14)).x + ui.s(26);
        for (int i = 0; i < 3; ++i) total += w[4 + i] = ui.text().measure(kSpeedLabels[i], FontFace::Bold, ui.s(13)).x + ui.s(20);
        const float k = total > left.w ? left.w / total : 1.0f;
        float x = left.x;
        auto next = [&](int i, float after) {
            const Rect b{x, cy, w[i] * k, controlsH};
            x += (w[i] + after) * k;
            return b;
        };
        const bool ready = pb && !pb->seeking();
        if (!B.mount.empty()) res.pushMount(Paths::fromUtf8(B.mount));
        if (button("best_start", next(0, g), labels[0], ready) && pb) seekTo(0.0);
        if (button("best_prev", next(1, g), labels[1], ready) && pb) {
            B.playing = false;
            if (pb->tick() > 0) pb->seekTick(pb->tick() - 1);
        }
        if (button("best_play", next(2, g), labels[2], ready, true) && pb) {
            if (!B.playing && pb->finished()) pb->seekTick(0);
            B.playing = !B.playing;
            B.acc = 0.0f;
        }
        if (button("best_next", next(3, g + ui.s(8)), labels[3], ready) && pb) {
            B.playing = false;
            pb->step();
        }
        for (int i = 0; i < 3; ++i)
            if (segment("best_speed" + std::to_string(i), next(4 + i, g * 0.5f), kSpeedLabels[i], B.speed == i, 13)) B.speed = i;
        if (!B.mount.empty()) res.popMount();
    }

    // ---------------------------------------------------------------- the timeline: the gap, the circles, the advice
    {
        const Rect tl{left.x, view.bottom() + controlsH + ui.s(16), left.w, std::max(0.0f, left.bottom() - (view.bottom() + controlsH + ui.s(16)))};
        layout_.bestTimeline = tl;
        R.fillRoundedRect(tl, ui.s(6), kCard);
        R.drawRoundedRect(tl, ui.s(6), kCardLine, 1.0f);
        const float bandH = ui.s(16);
        const Rect plot{tl.x + ui.s(10), tl.y + bandH + ui.s(8), tl.w - ui.s(20), std::max(ui.s(30), tl.h - bandH - ui.s(30))};
        if (duration > 0.0) {
            auto X = [&](double t) { return plot.x + plot.w * static_cast<float>(std::clamp(t / duration, 0.0, 1.0)); };
            int64_t maxAbs = 20;
            for (const auto& [t, g] : D.gap) maxAbs = std::max<int64_t>(maxAbs, std::llabs(g));
            auto Y = [&](int64_t g) { return plot.center().y + plot.h * 0.45f * static_cast<float>(std::clamp<int64_t>(g, -maxAbs, maxAbs)) / static_cast<float>(maxAbs); };
            // The sections (their borders), the zero line.
            for (const TasSplit& s : D.bestSplits) {
                const float xx = X(static_cast<double>(s.timeMs) / 1000.0);
                R.drawLine({xx, plot.y}, {xx, plot.bottom()}, kCardLine, 1.0f);
            }
            R.drawLine({plot.x, plot.center().y}, {plot.right(), plot.center().y}, th.textDim.withAlpha(120), 1.0f);
            // The advice: where the best run goes through each frame (a band, its number when it fits).
            float bandRight = -1.0e9f;
            if (!D.best->frames.empty())
                for (const TasAdvice& a : sent) {
                    if (a.x1 <= a.x0) continue;
                    double t0 = -1.0, t1 = -1.0;
                    for (size_t i = 0; i < D.best->frames.size(); ++i) {
                        const Vec2 q{D.best->frames[i].x, D.best->frames[i].y};
                        if (!inFrame(a, q)) continue;
                        const double t = static_cast<double>(i) / D.best->sampleHz;
                        if (t0 < 0.0) t0 = t;
                        t1 = t;
                    }
                    if (t0 < 0.0) continue;
                    const Rect band{X(t0), tl.y + ui.s(5), std::max(ui.s(3), X(t1) - X(t0)), bandH - ui.s(2)};
                    R.fillRoundedRect(band, ui.s(3), kCyan.withAlpha(60));
                    R.drawRoundedRect(band, ui.s(3), kCyan, 1.0f);
                    const std::string lab = "conseil n°" + std::to_string(a.id);
                    const float lw = ui.text().measure(lab, FontFace::Bold, ui.s(10.5f)).x + ui.s(6);
                    if (band.x >= bandRight + ui.s(4) && band.x + lw <= tl.right()) {
                        text(lab, {band.x + ui.s(3), band.y, lw, band.h}, 10.5f, kCyan, FontFace::Bold);
                        bandRight = band.x + lw;
                    }
                    bool hover = false;
                    if (ui.hotspot("best_adv" + std::to_string(a.id), band, &hover)) bestAdviceOpen_ = a.id;
                    ++layout_.bestAdviceMarks;
                }
            // The gap curve.
            for (size_t i = 1; i < D.gap.size(); ++i)
                R.drawLine({X(D.gap[i - 1].first), Y(D.gap[i - 1].second)}, {X(D.gap[i].first), Y(D.gap[i].second)}, kGold.withAlpha(200), std::max(1.0f, ui.s(1.5f)));
            // The circles (green: it gains there; red: it loses), their deltas where they fit (the others in their tooltip).
            const charts::Pointing tp = charts::pointing(ui, "best_timeline", tl);
            if (tp.keys && !marks.empty()) {
                if (input.menuPressed(Action::MenuLeft)) B.cursor = B.cursor <= 0 ? static_cast<int>(marks.size()) - 1 : B.cursor - 1;
                if (input.menuPressed(Action::MenuRight)) B.cursor = (B.cursor + 1) % static_cast<int>(marks.size());
                ui.consumeNavigation(true, false);
                if (B.cursor >= 0 && input.menuPressed(Action::MenuConfirm)) {
                    const GapMark& m = marks[static_cast<size_t>(B.cursor)];
                    seekTo(m.from - 0.5);
                    if (m.advice > 0) bestAdviceOpen_ = m.advice;
                }
            }
            float labelRight = -1.0e9f;
            bool clickedMark = false;
            for (size_t i = 0; i < marks.size(); ++i) {
                const GapMark& m = marks[i];
                const Vec2 c{X(m.t), Y(m.deltaMs < 0 ? -maxAbs / 3 : maxAbs / 3)};
                const Vec2 cc{c.x, plot.center().y};
                const float rad = ui.s(m.advice > 0 ? 8.0f : 6.5f);
                const Color col = m.deltaMs < 0 ? kGreen : kRed;
                R.drawRing(cc, rad, std::max(1.5f, ui.s(2.0f)), col);
                if (m.advice > 0) R.drawRing(cc, rad + ui.s(3), 1.0f, kCyan);
                if (static_cast<int>(i) == B.cursor && tp.keys) R.drawRing(cc, rad + ui.s(6), std::max(1.0f, ui.s(1.5f)), th.text);
                const std::string lab = markLabel(m);
                const float lw = ui.text().measure(lab, FontFace::Bold, ui.s(10.5f)).x + ui.s(4);
                const float lx = std::clamp(cc.x - lw * 0.5f, plot.x, plot.right() - lw);
                if (lx >= labelRight + ui.s(6)) {
                    text(lab, {lx, plot.bottom() + ui.s(2), lw, ui.s(14)}, 10.5f, col, FontFace::Bold, Align::Center);
                    labelRight = lx + lw;
                }
                const Rect hit{cc.x - rad - ui.s(3), cc.y - rad - ui.s(3), 2 * (rad + ui.s(3)), 2 * (rad + ui.s(3))};
                if (ui.acceptsInput() && ui.usingPointer() && hit.contains(input.mousePos())) {
                    if (charts::showTip(ui, rowTip_, {cc.x, hit.y}, hit)) {
                        rowTip_.title = lab;
                        rowTip_.rows.push_back({col, sectionTabName(m.section, nCp), seconds(static_cast<int64_t>(std::llround(m.t * 1000.0)), false)});
                    }
                    if (input.mousePressed(SDL_BUTTON_LEFT)) {
                        seekTo(m.from - 0.5);
                        if (m.advice > 0) bestAdviceOpen_ = m.advice;
                        clickedMark = true;
                    }
                }
                ++layout_.bestCircles;
            }
            // The playhead; a click elsewhere on the timeline goes there.
            if (pb) {
                const float px = X(static_cast<double>(pb->tick()) / 120.0);
                R.drawLine({px, plot.y - ui.s(4)}, {px, plot.bottom() + ui.s(4)}, th.text, std::max(1.0f, ui.s(1.5f)));
            }
            if (!clickedMark && tp.mouse && input.mousePressed(SDL_BUTTON_LEFT) && plot.expanded(ui.s(4)).contains(input.mousePos()))
                seekTo((input.mousePos().x - plot.x) / std::max(1.0f, plot.w) * duration);
            if (marks.empty() && D.compared)
                text("Aucun écart de 0,010 s ou plus avec le TAS actuel le long de la course.", {plot.x, plot.y, plot.w, ui.s(18)}, 12, th.textDim);
            else if (!D.compared && !D.partial && D.best)
                text("Pas de comparaison possible : le TAS actuel ou sa trajectoire manque.", {plot.x, plot.y, plot.w, ui.s(18)}, 12, th.textDim);
        } else {
            text(B.loaded ? "La chronologie de la course s'affiche avec son replay." : "Chargement…", {plot.x, plot.center().y - ui.s(9), plot.w, ui.s(18)}, 12, th.textDim,
                 FontFace::Body, Align::Center);
        }
    }

    // ---------------------------------------------------------------- the map: the run, the circles, the advice
    const float mapH = std::max(ui.s(120), right.h * 0.55f);
    const Rect mapR{right.x, right.y, right.w, mapH};
    layout_.bestMap = mapR;
    {
        R.fillRoundedRect(mapR, ui.s(6), kInk);
        LevelView* L = levelFor(row.local.levelId);
        if (L && D.best && !D.best->frames.empty()) {
            if (!B.map.set) {
                float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
                for (const ReplayFrame& f : D.best->frames) x0 = std::min(x0, f.x), y0 = std::min(y0, f.y), x1 = std::max(x1, f.x), y1 = std::max(y1, f.y);
                fitView(B.map, {x0 - 80.0f, y0 - 120.0f, x1 - x0 + 160.0f, y1 - y0 + 200.0f}, mapR);
            }
            // Zoom and move as the map's (the wheel, a drag, the arrows, the triggers).
            const charts::Pointing pp = charts::pointing(ui, "best_map", mapR);
            ui.claimWheel(mapR);
            auto zoomAt = [&](Vec2 s, float k) {
                const Vec2 w0 = toWorld(B.map, mapR, s);
                B.map.scale = std::clamp(B.map.scale * k, 0.02f, 4.0f);
                const Vec2 w1 = toWorld(B.map, mapR, s);
                B.map.cx += w0.x - w1.x, B.map.cy += w0.y - w1.y;
            };
            if (pp.mouse && input.wheel() != 0.0f) zoomAt(input.mousePos(), std::pow(1.18f, input.wheel()));
            if (pp.mouse && input.mousePressed(SDL_BUTTON_LEFT)) memDrag_ = true, memDragFrom_ = input.mousePos(), memDragView_ = B.map;
            if (memDrag_) {
                if (input.mouseDown(SDL_BUTTON_LEFT)) {
                    B.map.cx = memDragView_.cx - (input.mousePos().x - memDragFrom_.x) / B.map.scale;
                    B.map.cy = memDragView_.cy - (input.mousePos().y - memDragFrom_.y) / B.map.scale;
                } else {
                    memDrag_ = false;
                }
            }
            if (pp.keys) {
                const Rect vis = visibleWorld(B.map, mapR);
                if (input.menuPressed(Action::MenuLeft)) B.map.cx -= vis.w / 8.0f;
                if (input.menuPressed(Action::MenuRight)) B.map.cx += vis.w / 8.0f;
                ui.consumeNavigation(true, false);
                const float lt = input.leftTrigger() > 0.08f ? input.leftTrigger() : 0.0f, rt = input.rightTrigger() > 0.08f ? input.rightTrigger() : 0.0f;
                if (rt - lt != 0.0f) zoomAt(mapR.center(), std::exp((rt - lt) * 1.6f * std::clamp(ui.dt(), 0.0f, 0.1f)));
            }
            if (pp.any() && !ui.editingText()) {
                if (input.commandPressed(Action::ViewZoomIn)) zoomAt(mapR.center(), 1.25f);
                if (input.commandPressed(Action::ViewZoomOut)) zoomAt(mapR.center(), 0.8f);
            }
            drawLevelView(*L, mapR, B.map);
            R.pushClip(mapR);
            // The best run (gold), Nova now, the advice's frames, the circles.
            const auto& fr = D.best->frames;
            for (size_t i = 1; i < fr.size(); ++i)
                R.drawLine(toScreen(B.map, mapR, fr[i - 1].x, fr[i - 1].y), toScreen(B.map, mapR, fr[i].x, fr[i].y), kGold.withAlpha(200), std::max(1.0f, ui.s(1.5f)));
            if (pb) {
                const Vec2 f = pb->world().player().feet();
                const Vec2 s = toScreen(B.map, mapR, f.x, f.y);
                R.fillCircle(s, ui.s(4), th.text);
            }
            for (const TasAdvice& a : sent) {
                if (a.x1 <= a.x0) continue;
                const Vec2 a0 = toScreen(B.map, mapR, a.x0, a.y0), a1 = toScreen(B.map, mapR, a.x1, a.y1);
                const Rect frr{a0.x, a0.y, a1.x - a0.x, a1.y - a0.y};
                if (!frr.intersects(mapR)) continue;
                R.drawRoundedRect(frr, ui.s(2), kCyan.withAlpha(180), std::max(1.0f, ui.s(1.5f)));
            }
            std::vector<Rect> placed;
            for (const GapMark& m : marks) {
                const Vec2 c = toScreen(B.map, mapR, m.at.x, m.at.y);
                if (!mapR.contains(c)) continue;
                const Color col = m.deltaMs < 0 ? kGreen : kRed;
                R.drawRing(c, ui.s(9), std::max(1.5f, ui.s(2.0f)), col);
                if (m.advice > 0) R.drawRing(c, ui.s(12), 1.0f, kCyan);
                const std::string lab = markLabel(m);
                const float lw = ui.text().measure(lab, FontFace::Bold, ui.s(11)).x + ui.s(10);
                Rect lr{c.x + ui.s(12), c.y - ui.s(20), lw, ui.s(16)};
                bool clash = !mapR.containsRect(lr);
                for (const Rect& o : placed) clash = clash || o.intersects(lr);
                if (!clash) {
                    R.fillRoundedRect(lr, ui.s(4), Color{8, 12, 28, 215});
                    text(lab, {lr.x + ui.s(5), lr.y, lr.w - ui.s(10), lr.h}, 11, col, FontFace::Bold);
                    placed.push_back(lr);
                }
                const Rect hit{c.x - ui.s(11), c.y - ui.s(11), ui.s(22), ui.s(22)};
                if (ui.acceptsInput() && ui.usingPointer() && hit.contains(input.mousePos()) && input.mousePressed(SDL_BUTTON_LEFT)) {
                    seekTo(m.from - 0.5);
                    if (m.advice > 0) bestAdviceOpen_ = m.advice;
                    memDrag_ = false;
                }
            }
            R.popClip();
        } else {
            text(!D.best ? std::string("—") : L ? std::string("Pas de trajectoire dans ce replay.") : std::string("Chargement de la carte…"),
                 {mapR.x + ui.s(8), mapR.center().y - ui.s(9), mapR.w - ui.s(16), ui.s(18)}, 12, th.textDim, FontFace::Body, Align::Center);
        }
        R.drawRoundedRect(mapR, ui.s(6), kCardLine, 1.0f);
    }

    // ---------------------------------------------------------------- per section, then the advice opened
    {
        const Rect sec{right.x, mapR.bottom() + ui.s(10), right.w, std::max(0.0f, right.bottom() - mapR.bottom() - ui.s(10))};
        layout_.bestSections = sec;
        R.fillRoundedRect(sec, ui.s(6), kCard);
        R.drawRoundedRect(sec, ui.s(6), kCardLine, 1.0f);
        const Rect in{sec.x + ui.s(10), sec.y + ui.s(8), sec.w - ui.s(20), sec.h - ui.s(16)};
        float y = in.y;
        // The advice opened (from a circle, a band): its words and where it stands.
        const TasAdvice* open = nullptr;
        for (const TasAdvice& a : sent)
            if (a.id == bestAdviceOpen_) open = &a;
        if (open && in.h > ui.s(110)) {
            const TasAdviceState* st = stateOf(open->id);
            char hd[40];
            std::snprintf(hd, sizeof hd, "Conseil n°%d", open->id);
            const std::string close = "Fermer";
            const float cw = ui.text().measure(close, FontFace::Bold, ui.s(13)).x + ui.s(22);
            text(hd, {in.x, y, in.w - cw - ui.s(8), ui.s(24)}, 14, th.text, FontFace::Bold);
            if (button("best_adv_close", {in.right() - cw, y, cw, ui.s(24)}, close, true)) bestAdviceOpen_ = 0;
            y += ui.s(26);
            if (!open->text.empty()) y += paragraph("« " + open->text + " »", in.x, y, in.w, 11.5f, th.textDim, 2, FontFace::Body, true);
            int tone = 0;
            y += paragraph(adviceLive(*open, st, adviceUnread(row, open->id, st), &tone), in.x, y, in.w, 12, tone > 0 ? th.success : tone < 0 ? th.warm : kCyan, 2);
            y += ui.s(6);
            R.fillRect({in.x, y, in.w, 1.0f}, kCardLine);
            y += ui.s(6);
        }
        text(D.cand.seq > 0 ? "PAR SECTION · CANDIDATE / TAS ACTUEL" : "PAR SECTION · MEILLEURE COURSE / TAS ACTUEL", {in.x, y, in.w, ui.s(17)}, 11.5f, th.textDim,
             FontFace::Bold);
        y += ui.s(20);
        const int sections = nCp + 1;
        const float rh = ui.s(21);
        for (int k = 0; k < sections && y + rh <= in.bottom(); ++k) {
            const size_t ks = static_cast<size_t>(k);
            const bool hb = ks < D.bestSections.size(), hr = ks < D.refSections.size();
            const std::string name = sectionTabName(k, nCp);
            std::string val = hb ? seconds(D.bestSections[ks], false) : std::string("—");
            val += " / ";
            val += hr ? seconds(D.refSections[ks], false) : std::string("—");
            const int64_t d = hb && hr ? D.bestSections[ks] - D.refSections[ks] : 0;
            const std::string ds = hb && hr ? seconds(d, true) : std::string("—");
            const float dw = ui.text().measure(ds, FontFace::Bold, ui.s(12)).x + ui.s(6);
            const float vw = std::min(in.w * 0.42f, ui.text().measure(val, FontFace::Body, ui.s(12)).x + ui.s(6));
            const Rect rowR{in.x - ui.s(4), y, in.w + ui.s(8), rh};
            bool hover = false;
            if (ui.hotspot("best_sec" + std::to_string(k), rowR, &hover) && hb) {
                int64_t at = 0;
                for (int j = 0; j < k && static_cast<size_t>(j) < D.bestSplits.size(); ++j) at = D.bestSplits[static_cast<size_t>(j)].timeMs;
                seekTo(static_cast<double>(at) / 1000.0);
            }
            if (hover || (ui.focused("best_sec" + std::to_string(k)) && !ui.usingPointer())) R.drawRoundedRect(rowR, ui.s(4), th.accent.withAlpha(140), 1.0f);
            text(name, {in.x, y, std::max(0.0f, in.w - vw - dw - ui.s(12)), rh}, 12, th.text);
            text(val, {in.right() - dw - ui.s(6) - vw, y, vw, rh}, 12, th.textDim, FontFace::Body, Align::Right);
            if (hb && hr && d != 0) {
                const Rect dr{in.right() - dw, y + ui.s(2), dw, rh - ui.s(4)};
                R.drawRoundedRect(dr, ui.s(8), d < 0 ? th.success : th.danger, 1.0f);  // (circled: a gain or a loss there)
            }
            text(ds, {in.right() - dw, y, dw, rh}, 12, d < 0 ? th.success : d > 0 ? th.danger : th.textDim, FontFace::Bold, Align::Center);
            y += rh;
            ++layout_.bestSectionRows;
        }
    }
}

}  // namespace cosmic
