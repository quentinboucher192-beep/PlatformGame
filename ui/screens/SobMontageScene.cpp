// Section training › « Regarder » (2.60.3): the Sum of Best of a level version watched as one
// run — its best segments one after the other, full runs and section trainings together.
//
// Each segment is played from the exact replay of the run (or the training attempt) that did
// it, with the advanced viewer's engine (ReplayPlayback): the level is simulated again with
// that run's inputs, quietly up to the step it reached the segment's start, then shown up to
// the step it reached its end. A training attempt's replay starts as the attempt did (its
// checkpoint, its powers: applySectionTraining). What is shown is the real simulation of each
// run, never an estimate; the state digests are checked on the way. At each cut, a banner
// says which segment it is, where it was done (« course du 12/11 », « entraînement du 17/11 »)
// and its time; the chronometer adds the best times up to the Sum of Best. A segment whose best
// time has no replay on this computer (done before 2.60.3) is said so, never invented; its
// time is added all the same. Display only: nothing ranked, nothing sent, nothing recorded.
//
// 2.126 (ui/screens/LoadingScreen.h): nothing of it blocks the main thread. The level, its
// fingerprints and every replay are read by a worker thread; each run's world is built and
// simulated up to its segment's start by another one (the loading screen the first time, then the
// « Préparation du segment » box over the run before); the main thread only gives the textures
// their pixels and bakes the terrain, a few milliseconds per image.

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <future>
#include <map>
#include <memory>

#include "engine/core/DiagState.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "game/gameplay/BossTraining.h"
#include "game/gameplay/GameRenderer.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/Hud.h"
#include "game/ghost/GhostRace.h"
#include "game/ghost/ReplayPlayback.h"
#include "game/online/LevelFingerprint.h"
#include "game/online/Replay.h"
#include "ui/screens/LevelPowerKeysScene.h"
#include "ui/screens/LoadingScreen.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/TasUi.h"
#include "ui/widgets/FpsPill.h"

namespace cosmic {

namespace {

/// Never below 11.5 pixels (small windows): below, the font loses its spaces.
float fz(const UIContext& ui, float size) { return std::max(size, 11.5f / ui.s(1.0f)); }

constexpr std::array<float, 3> kSpeeds{0.5f, 1.0f, 2.0f};
const std::array<const char*, 3> kSpeedLabels{"Vitesse ×0,5", "Vitesse ×1", "Vitesse ×2"};
constexpr double kSeekMs = 9.0;      // 2.126: milliseconds of each image simulating up to a segment's start
constexpr float kBannerTime = 2.6f;  // the banner of a cut
constexpr float kCardTime = 4.0f;    // a segment that cannot be shown: its card
const Color kGold{255, 214, 90, 255};

/// "17/11" from "2026-11-17 10:30" (empty when it is not a date).
std::string dayMonth(const std::string& date) {
    if (date.size() < 10 || date[4] != '-' || date[7] != '-') return {};
    return date.substr(8, 2) + "/" + date.substr(5, 2);
}

/// What the montage reads before it starts: every replay it needs, checked (worker thread).
struct Loaded {
    std::map<std::string, std::shared_ptr<const ReplayData>> replays;  // by file
    std::map<std::string, std::string> errors;                         // by file (French)
};

/// 2.126: what the opening's worker reads (it alone until it has ended): the level, its version checked, the replays.
struct MontageOpen {
    std::string levelId, levelHash;
    fs::path levelFile;
    std::vector<std::string> files;
    LevelData level;
    Loaded loaded;
};

/// 2.126: a run's world built and simulated up to its segment's start by a worker (it alone until it has ended).
struct SegmentBuild {
    std::shared_ptr<const ReplayData> replay;
    LevelData level;
    bool training = false;
    SectionTrainingStart trainingStart;
    double target = 0.0;
    bool prepareRenderer = false;
    std::string file;
    std::unique_ptr<ReplayPlayback> playback;
    std::unique_ptr<GameRenderer> renderer;
};

/// The opening's share of the loading screen's bar, then the first run's, then the main thread's.
constexpr float kOpenShare = 0.3f, kBuildShare = 0.64f;

class SobMontageScene : public Scene {
public:
    SobMontageScene(GameServices& g, SobMontageRequest req) : g_(g), req_(std::move(req)) {}

    void onEnter() override {
        diag::setContext("mode", "sob_montage");  // 2.132: for the reports (DiagState.h)
        g_.ui.setFocus("montage/play");
        const LevelEntry* entry = g_.content.level(req_.levelId);
        if (!entry) return fail("Ce niveau n'est pas installé dans votre jeu.");
        // Mounted before the worker starts: it reads the level's own files.
        if (!entry->assetRoot.empty()) {
            g_.app.resources().pushMount(entry->assetRoot);
            mounted_ = true;
        }
        // 2.126: the level, its version and every replay read and checked off the main thread (one file may hold
        // several segments).
        auto L = std::make_shared<MontageOpen>();
        L->levelId = req_.levelId;
        L->levelHash = req_.levelHash;
        L->levelFile = entry->path;
        for (const MontageSegment& s : req_.plan.segments)
            if (s.hasReplay() && std::find(L->files.begin(), L->files.end(), s.file) == L->files.end()) L->files.push_back(s.file);
        opening_ = L;
        load_.start([L, &content = g_.content](BackgroundLoad::Progress& p) -> std::string {
            p.step("Préparation du niveau", 0.0f, kOpenShare * 0.6f);
            std::string err;
            auto level = content.loadLevel(L->levelId, &err);
            if (!level) return "Chargement du niveau impossible : " + err;
            L->level = std::move(*level);
            p.within(0.4f);
            // The installed level must be the version of the segments (ranked or gameplay fingerprint).
            std::string ranked;
            if (auto text = FileUtil::readText(L->levelFile)) {
                Json j = Json::parse(*text, nullptr, false);
                if (!j.is_discarded())
                    if (auto fp = fingerprintRankedLevel(content, j)) ranked = fp->hash;
            }
            p.within(0.75f);
            if (L->levelHash.empty() || (L->levelHash != ranked && L->levelHash != fingerprintGameplay(content, L->level)))
                return "Ce niveau a changé depuis ces meilleurs segments : ils ne se rejouent que sur leur version.";
            p.step("Lecture des replays", kOpenShare * 0.6f, kOpenShare);
            for (size_t i = 0; i < L->files.size(); ++i) {
                if (p.cancelled()) return "Chargement annulé.";
                const std::string& f = L->files[i];
                std::string why;
                auto r = GhostStore::loadReplay(Paths::fromUtf8(f), &why);
                if (!r) L->loaded.errors[f] = "Replay illisible : " + why;
                else if (r->levelHash != L->levelHash) L->loaded.errors[f] = "Ce replay vient d'une autre version du niveau : il ne peut pas être rejoué ici.";
                else if (!r->exact()) L->loaded.errors[f] = "Ce replay n'est pas rejouable à l'identique (ancien format).";
                else L->loaded.replays[f] = std::make_shared<const ReplayData>(std::move(*r));
                p.within(static_cast<float>(i + 1) / static_cast<float>(L->files.size()));
            }
            return {};
        });
    }

    void onExit() override {
        diag::clearContext("mode");
        // The workers stopped and the worlds dropped before the level's folder is unmounted.
        load_.cancel();
        opening_.reset();
        building_.reset();
        playback_.reset();
        if (mounted_) g_.app.resources().popMount();
        mounted_ = false;
        g_.app.input().clearPowerSlotKeys();
    }

    void update(float dt) override {
        if (opening_ && load_.poll()) {
            if (load_.failed()) {
                opening_.reset();
                return fail(load_.error());
            }
            level_ = std::move(opening_->level);
            loaded_ = std::move(opening_->loaded);
            opening_.reset();
            ready_ = true;
            goTo(0);
        }
        if (!ready_) return;
        if (opened_ && !finishing_) {
            // 2.126: what a run built off this thread still lacks (its textures' pixels, its terrain), a little per image.
            g_.app.resources().finishDeferred(2.0);
            if (renderer_ && renderer_->terrain().pendingChunks() > 0) renderer_->bakeTerrain(g_.app.renderer(), 2.0);
        }
        const float speed = kSpeeds[static_cast<size_t>(speedIdx_)];
        float wdt = 0.0f;
        switch (phase_) {
            case Phase::Building:
                updateBuild();
                break;
            case Phase::Seeking:
                if (playback_->advanceFor(kSeekMs)) arrivedAtStart();
                break;
            case Phase::Playing:
                if (playing_) {
                    wdt = dt * speed;
                    acc_ += wdt;
                    int guard = 0;
                    while (phase_ == Phase::Playing && acc_ >= kSimDt && guard++ < 64) {
                        acc_ -= kSimDt;
                        stepOne();
                    }
                }
                break;
            case Phase::Card:
                if (playing_ && (cardT_ -= dt) <= 0.0f) next();
                break;
            case Phase::Done:
                break;
        }
        if (bannerT_ > 0.0f && playing_) bannerT_ -= dt;
        if (playback_) {
            if (playback_->generation() != gen_) {
                gen_ = playback_->generation();
                hud_ = Hud{};
            }
            if (phase_ != Phase::Seeking && phase_ != Phase::Building) {
                playback_->world().update(phase_ == Phase::Playing ? wdt : 0.0f);
                hud_.update(playback_->world(), phase_ == Phase::Playing ? wdt : 0.0f);
            }
            // The HUD shows each power with its key in this level for this player (2.31).
            if (!powerKeysReady_) powerKeys_ = playerPowerKeys(g_, level_);
            powerKeysReady_ = true;
            applyPowerSlotKeys(g_.app.input(), playback_->world().player(), powerKeys_);
        }
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        Renderer& r = g_.app.renderer();
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, Color{6, 9, 20, 255});
        if (!opened_) {
            // 2.126: the loading screen until the first segment is shown (its bar, its step, « Annuler »).
            if (drawLoadingScreen(ui, loadingView(), "montage/loading")) {
                load_.cancel();
                g_.app.popScene();
            }
            ui.end();
            return;
        }
        layout();
        const bool preparing = phase_ == Phase::Seeking || phase_ == Phase::Building;
        if (playback_ && renderer_) {
            RenderOptions opt;
            opt.lighting = g_.settings.graphics.dynamicLighting;
            float alpha = phase_ == Phase::Playing && playing_ ? std::clamp(acc_ / kSimDt, 0.0f, 1.0f) : 1.0f;
            WorldView view = playback_->world().camera().view(r.width(), r.height(), alpha);
            renderer_->render(r, g_.app.resources(), playback_->world(), view, alpha, opt);
            r.setView(WorldView{});
            if (preparing) art.flat({0, 0, ui.screenW(), stripRect_.y}, 0.0f, Color{4, 6, 14, 200});
            else drawGameHud(view);
        }
        drawChrono();
        {
            // 2.132: the FPS, off the timeline, the chrono and the HUD (not over the cards between the segments).
            std::vector<Rect> taken{stripRect_, chronoRect_};
            for (int k = 0; k < Hud::kFadeBlocks; ++k) taken.push_back(hud_.drawn(k));
            fps_.layout(ui, g_.settings.graphics.showFps && phase_ != Phase::Card && phase_ != Phase::Done, taken);
        }
        if (phase_ == Phase::Card) drawCard();
        else if (phase_ == Phase::Done) drawEnd();
        else if (preparing) drawSeeking();
        if (bannerT_ > 0.0f && (phase_ == Phase::Playing || preparing)) drawBanner();
        drawStrip();
        fps_.draw(ui);  // 2.132: last
        handleShortcuts();
        ui.end();
    }

private:
    enum class Phase { Building, Seeking, Playing, Card, Done };

    const std::vector<MontageSegment>& segs() const { return req_.plan.segments; }
    int count() const { return static_cast<int>(segs().size()); }

    void fail(const std::string& m) {
        status_ = m;
        failed_ = true;
        opened_ = false;
    }

    /// The loading screen, until the first segment is shown.
    LoadingView loadingView() const {
        LoadingView v;
        v.title = req_.tas ? "Chargement du segment du TAS…" : "Chargement des meilleurs segments…";
        v.detail = req_.levelName.empty() ? req_.levelId : req_.levelName;
        if (failed_) {
            v.error = status_;
            return v;
        }
        if (opening_) {
            v.fraction = load_.fraction();
            v.step = load_.step();
        } else if (finishing_) {
            v.fraction = kOpenShare + kBuildShare + (1.0f - kOpenShare - kBuildShare) * finish_.done();
            v.step = "Préparation de l'affichage";
        } else {
            v.fraction = kOpenShare + kBuildShare * load_.fraction();
            v.step = load_.step();
        }
        return v;
    }

    /// 2.126: the run of segment `s` built and simulated up to its start by a worker; the run shown before stays
    /// (dimmed, « Préparation du segment ») until it is there.
    void startBuild(const MontageSegment& s, std::shared_ptr<const ReplayData> rd, double target) {
        auto L = std::make_shared<SegmentBuild>();
        L->replay = std::move(rd);
        L->level = level_;
        L->training = s.training;
        L->trainingStart = s.trainingStart;
        L->target = target;
        L->prepareRenderer = !renderer_;
        L->file = s.file;
        building_ = L;
        finishing_ = false;
        fullShown_ = false;
        phase_ = Phase::Building;
        WorldServices ws{g_.app.resources(), g_.app.audio(), g_.content, nullptr, g_.settings.graphics.screenShake, 0.7f};
        load_.start([L, ws](BackgroundLoad::Progress& p) -> std::string {
            p.step("Construction du niveau", 0.0f, 0.3f);
            ReplayPlayback::Setup setup;
            if (L->training) setup = [start = L->trainingStart](GameWorld& w) { applySectionTraining(w, start); };
            ReplayPlayback::Options o;
            o.offstage = true;  // shown by the main thread (show())
            L->playback = std::make_unique<ReplayPlayback>(ws, L->level, *L->replay, std::move(setup), o);
            if (L->prepareRenderer) {
                L->renderer = std::make_unique<GameRenderer>();
                L->renderer->buildProgressive(ws.res, L->playback->world());
            }
            if (p.cancelled()) return "Chargement annulé.";
            p.step("Avance jusqu'à " + loadingMoment(L->target), 0.3f, 1.0f);
            L->playback->seekTime(L->target);
            while (!L->playback->advance(120)) {
                p.within(L->playback->seekProgress());
                if (p.cancelled()) return "Chargement annulé.";
            }
            return {};
        });
    }

    /// Each image while a run is being built: taken once its worker has ended, then the main thread's part (the
    /// textures' pixels, the terrain baked) a few milliseconds per image, then shown.
    void updateBuild() {
        if (building_ && load_.poll()) {
            if (load_.failed()) {
                building_.reset();
                return card(load_.error());
            }
            playback_ = std::move(building_->playback);  // the run shown before goes first, then its replay
            replay_ = building_->replay;
            playFile_ = building_->file;
            playTraining_ = building_->training;
            if (building_->renderer) renderer_ = std::move(building_->renderer);
            building_.reset();
            gen_ = playback_->generation();
            hud_ = Hud{};
            finishing_ = true;
            finish_.begin(g_.app.resources(), renderer_.get());
        }
        if (!finishing_) return;
        if (!finish_.step(g_.app.resources(), g_.app.renderer(), renderer_.get())) return;
        // The bar full for one image, then the run.
        if (!fullShown_) {
            fullShown_ = true;
            return;
        }
        fullShown_ = false;
        finishing_ = false;
        playback_->show();
        arrivedAtStart();
    }

    // ------------------------------------------------------------- the montage

    /// The durations of the segments before `k`, added (the chronometer at its start).
    float sumBefore(int k) const {
        double s = 0.0;
        for (int i = 0; i < k && i < count(); ++i)
            if (segs()[static_cast<size_t>(i)].duration > 0.0f) s += segs()[static_cast<size_t>(i)].duration;
        return static_cast<float>(s);
    }

    void goTo(int k) {
        k = std::clamp(k, 0, count());
        doneSum_ = sumBefore(k);
        startSegment(k);
    }

    void next() { goTo(cur_ + 1); }

    /// Where segment `s` starts on its replay's chronometer: a run's start is the first step
    /// its timer runs (not the level's intro).
    static double seekTarget(const MontageSegment& s) { return s.start < 0.002f ? 0.004 : static_cast<double>(s.start); }

    void startSegment(int k) {
        cur_ = k;
        acc_ = 0.0f;
        bannerT_ = kBannerTime;
        if (k >= count()) {
            load_.cancel();  // a run being built for a segment left
            building_.reset();
            finishing_ = false;
            opened_ = true;
            phase_ = Phase::Done;
            playing_ = false;
            g_.ui.setFocus("montage/play");
            return;
        }
        const MontageSegment& s = segs()[static_cast<size_t>(k)];
        std::shared_ptr<const ReplayData> rd;
        if (!s.hasReplay()) return card(noReplayText(s));
        if (auto it = loaded_.errors.find(s.file); it != loaded_.errors.end()) return card(it->second);
        if (auto it = loaded_.replays.find(s.file); it != loaded_.replays.end()) rd = it->second;
        if (!rd) return card("Replay introuvable sur ce PC.");
        const double target = seekTarget(s);
        // The same run going on (its next segment): the playback continues where it is.
        const bool reuse = playback_ && playFile_ == s.file && playTraining_ == s.training && !playback_->desynced() &&
                           static_cast<double>(playback_->runTime()) <= target + 0.0005;
        if (!reuse) return startBuild(s, rd, target);  // 2.126: off the main thread
        load_.cancel();  // a run being built for another segment
        building_.reset();
        finishing_ = false;
        playback_->show();  // (a run taken from its worker and left before it was shown)
        playback_->seekTime(target);
        phase_ = Phase::Seeking;
        if (playback_->advanceFor(kSeekMs)) arrivedAtStart();
    }

    void card(const std::string& why) {
        load_.cancel();  // a run being built for another segment
        building_.reset();
        finishing_ = false;
        opened_ = true;
        phase_ = Phase::Card;
        cardT_ = kCardTime;
        cardWhy_ = why;
    }

    void arrivedAtStart() {
        opened_ = true;
        const MontageSegment& s = segs()[static_cast<size_t>(cur_)];
        if (playback_->desynced()) return card(desyncText());
        if (static_cast<double>(playback_->runTime()) + 0.0005 < seekTarget(s))
            return card("Ce replay s'arrête avant le début du segment : il ne peut pas le montrer.");
        playback_->world().update(0.0f);
        phase_ = Phase::Playing;
        acc_ = 0.0f;
    }

    void stepOne() {
        const MontageSegment& s = segs()[static_cast<size_t>(cur_)];
        bool ok = playback_->step();
        if (playback_->desynced()) return card(desyncText());
        // The segment ends at the step its run reached its end (its split, its finish).
        if (static_cast<double>(playback_->runTime()) + 0.0005 >= static_cast<double>(s.end) || !ok) next();
    }

    static std::string desyncText() {
        return "Ce replay ne se rejoue plus à l'identique (moteur d'une autre version du jeu) : ce segment est passé, son temps compté.";
    }

    static std::string noReplayText(const MontageSegment& s) {
        if (s.duration < 0.0f) return "Temps inconnu : aucune course complète ni aucun entraînement n'a fait ce segment seul.";
        return "Pas de replay pour ce meilleur temps (d'avant la version 2.60.3, ou repris d'un autre ordinateur) : battez-le, en course ou à "
               "l'entraînement, pour l'ajouter.";
    }

    /// « Segment 2 · entraînement du 17/11 · 0:23,45 ».
    std::string segmentLine(int k) const {
        const MontageSegment& s = segs()[static_cast<size_t>(k)];
        if (req_.tas) return "Segment du TAS · machine · " + formatGhostTime(s.duration);
        // 2.91: where its best was done (Partie, Entraînement, Enchaînement, StartPos, En ligne).
        std::string where = i18n::tr(bestSourceLabel(s.source));
        if (std::string d = dayMonth(s.date); !d.empty()) where += " · " + d;
        return "Segment " + std::to_string(k + 1) + " · " + where + " · " + (s.duration > 0.0f ? formatGhostTime(s.duration) : std::string("temps inconnu"));
    }
    std::string segmentName(int k) const {
        return k >= 0 && k < static_cast<int>(req_.names.size()) ? req_.names[static_cast<size_t>(k)] : "Segment " + std::to_string(k + 1);
    }

    /// The chronometer: the best times of the segments before, and the one shown so far.
    float chrono() const {
        float t = doneSum_;
        if (phase_ == Phase::Playing && cur_ < count()) {
            const MontageSegment& s = segs()[static_cast<size_t>(cur_)];
            t += std::clamp(playback_->runTime() - s.start, 0.0f, std::max(0.0f, s.duration));
        }
        return t;
    }

    void togglePlay() {
        if (phase_ == Phase::Done) {
            goTo(0);
            playing_ = true;
            return;
        }
        playing_ = !playing_;
    }

    // ------------------------------------------------------------- drawing

    float px(float size) const { return g_.ui.s(fz(g_.ui, size)); }

    void layout() {
        UIContext& ui = g_.ui;
        const float stripH = ui.s(14) + px(20) * 1.5f + ui.s(12) + ui.s(10) + ui.s(14) + ui.s(50) + ui.s(14);
        stripRect_ = {0, ui.screenH() - stripH, ui.screenW(), stripH};
        hudRects_.clear();
    }

    /// The game's HUD (vitals and powers at their usual places), clear of the chronometer.
    void drawGameHud(const WorldView& view) {
        GameWorld& w = playback_->world();
        if (w.cinematic().active() || w.state() != WorldState::Playing) return;
        UIContext& ui = g_.ui;
        GameplaySettings hs = g_.settings.gameplay;
        hs.focusMode = false;
        hs.showTimer = false;
        hs.progressBar = 0;
        hs.showMessages = false;
        hs.focusMessages = false;
        hs.showInputHints = false;
        for (HudElement e : {HudElement::Splits, HudElement::Enemies, HudElement::Ambush, HudElement::Collectibles, HudElement::Boss}) hs.hud[e].visible = false;
        for (HudElement e : {HudElement::Vitals, HudElement::Powers}) hs.hud[e].custom = false;
        for (HudElement e : {HudElement::Vitals, HudElement::Powers}) {
            if (!hudVisible(hs, e)) continue;
            Rect a = hud_.area(ui, w, e, hud_.place(ui, w, hs, e));
            if (a.w <= 0.0f) continue;
            // Never under the chronometer nor the controls: that block is left out then.
            if (a.intersects(chronoRect_) || a.bottom() > stripRect_.y) {
                setHudVisible(hs, e, false);
                continue;
            }
            hudRects_.push_back(a.expanded(ui.s(6)));
        }
        hud_.render(ui, w, view, nullptr, hs);
    }

    /// Top right: the Sum of Best's chronometer, the record and what is left to gain.
    void drawChrono() {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const UITheme& th = ui.theme();
        const float m = ui.s(16), pad = ui.s(16);
        const float maxW = std::min(ui.s(420), ui.screenW() * 0.42f);
        const float tf = fz(ui, 14), cf = 34.0f, lf = fz(ui, 15);
        const std::string title = req_.tas ? "SEGMENT DU TAS · MACHINE" : "SOMME DES MEILLEURS";
        const Color titleColor = req_.tas ? tasui::kTas : kGold;
        const std::string clock = formatGhostTime(chrono());
        std::string line1 = req_.plan.total > 0.0f ? "sur " + formatGhostTime(req_.plan.total) : "somme incomplète";
        if (req_.plan.pbTime > 0.0f) line1 += " · record " + formatGhostTime(req_.plan.pbTime);
        std::string line2;
        if (float gain = req_.plan.possibleGain(); gain >= 0.0f) line2 = formatGhostDelta(-gain) + " possible";
        float w = std::max({ui.text().measure(title, FontFace::Bold, ui.s(tf)).x, ui.text().measure(clock, FontFace::Title, ui.s(cf)).x,
                            ui.text().measure(line1, FontFace::Body, ui.s(lf)).x, ui.text().measure(line2, FontFace::Body, ui.s(lf)).x}) +
                  2 * pad;
        w = std::min(w, maxW);
        const float inner = w - 2 * pad;
        const float cfit = ui.fitFont(clock, FontFace::Title, cf, inner, 0.6f);
        const float h = pad + ui.s(tf) * 1.4f + ui.s(cfit) * 1.25f + ui.s(lf) * 1.45f + (line2.empty() ? 0.0f : ui.s(lf) * 1.45f) + pad * 0.6f;
        chronoRect_ = {ui.screenW() - m - w, m, w, h};
        art.panel(chronoRect_, ui.s(12), Color{6, 10, 22, 225});
        art.rim(chronoRect_, ui.s(12), titleColor.withAlpha(150), std::max(1.0f, ui.s(1.5f)));
        float x = chronoRect_.x + pad, y = chronoRect_.y + pad;
        ui.label(ui.elide(title, FontFace::Bold, tf, inner), {x, y}, tf, titleColor, Align::Left, FontFace::Bold);
        y += ui.s(tf) * 1.4f;
        ui.label(clock, {x, y}, cfit, th.text, Align::Left, FontFace::Title);
        y += ui.s(cfit) * 1.25f;
        ui.label(ui.elide(line1, FontFace::Body, lf, inner), {x, y}, lf, th.textDim);
        y += ui.s(lf) * 1.45f;
        if (!line2.empty()) ui.label(ui.elide(line2, FontFace::Body, lf, inner), {x, y}, lf, th.success);
    }

    /// The top of the free part of the screen: under the HUD blocks and the chronometer.
    float freeTop() const {
        float top = chronoRect_.bottom();
        for (const Rect& r : hudRects_) top = std::max(top, r.bottom());
        return top + g_.ui.s(16);
    }

    /// A box of lines centred in the part of the screen left free, at `y`.
    struct Line {
        std::string text;
        FontFace face;
        float size;
        Color color;
    };
    Rect drawBox(const std::vector<Line>& lines, float y, float alpha, Color border, float wrapW = 0.0f, const std::string& wrapped = {},
                 float wrapSize = 0.0f, Color wrapColor = {}) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const float pad = ui.s(18);
        const float maxW = std::min(ui.screenW() - 2 * ui.s(24), ui.s(860));
        float w = 0.0f, h = 0.0f;
        for (const Line& l : lines) {
            w = std::max(w, ui.text().measure(l.text, l.face, ui.s(l.size)).x);
            h += ui.s(l.size) * 1.45f;
        }
        Vec2 ws;
        if (!wrapped.empty()) {
            ws = ui.text().measureWrapped(wrapped, FontFace::Body, ui.s(wrapSize), std::min(wrapW, maxW - 2 * pad));
            w = std::max(w, ws.x);
            h += ui.s(8) + ws.y;
        }
        w = std::min(w + 2 * pad, maxW);
        const float inner = w - 2 * pad;
        Rect box{(ui.screenW() - w) * 0.5f, y, w, h + 2 * pad};
        // Never under the controls: moved up when the window is short.
        if (box.bottom() > stripRect_.y - ui.s(8)) box.y = std::max(ui.s(8), stripRect_.y - ui.s(8) - box.h);
        auto a = [&](Color c) { return c.withAlpha(static_cast<uint8_t>(static_cast<float>(c.a) * alpha)); };
        art.panel(box, ui.s(12), a(Color{6, 10, 22, 230}));
        art.rim(box, ui.s(12), a(border), std::max(1.0f, ui.s(1.5f)));
        float ly = box.y + pad;
        for (const Line& l : lines) {
            float f = ui.fitFont(l.text, l.face, l.size, inner, 0.75f);
            ui.label(ui.elide(l.text, l.face, f, inner), {box.center().x, ly + ui.s(l.size) * 0.72f}, f, a(l.color), Align::Center, l.face, VAlign::Middle);
            ly += ui.s(l.size) * 1.45f;
        }
        // Drawn at its measured width (the same lines), the block centred.
        if (!wrapped.empty()) ui.labelWrapped(wrapped, {box.x + pad + (inner - ws.x) * 0.5f, ly + ui.s(8)}, ws.x + 1.0f, wrapSize, a(wrapColor));
        return box;
    }

    void drawBanner() {
        UIContext& ui = g_.ui;
        if (cur_ >= count()) return;
        const float alpha = std::clamp(bannerT_ / 0.5f, 0.0f, 1.0f);
        const MontageSegment& s = segs()[static_cast<size_t>(cur_)];
        const Color c = req_.tas ? tasui::kTas : s.training ? ui.theme().accent : kGold;
        drawBox({{segmentLine(cur_), FontFace::Bold, fz(ui, 22), c}, {segmentName(cur_), FontFace::Body, fz(ui, 16), ui.theme().text}}, freeTop(), alpha, c);
    }

    void drawSeeking() {
        UIContext& ui = g_.ui;
        if (bannerT_ > 0.0f) return;  // the banner says it already
        // 2.126: a run being built by its worker: its bar (the world, then the steps simulated up to the segment).
        const float k = phase_ == Phase::Building ? (finishing_ ? 1.0f : load_.fraction()) : playback_->seekProgress();
        std::string t = "Préparation du segment… " + std::to_string(static_cast<int>(k * 100.0f)) + " %";
        drawBox({{t, FontFace::Bold, fz(ui, 18), ui.theme().text}}, freeTop(), 1.0f, ui.theme().accent);
    }

    void drawCard() {
        UIContext& ui = g_.ui;
        const MontageSegment& s = segs()[static_cast<size_t>(cur_)];
        std::string add = s.duration > 0.0f ? "Son temps est ajouté au chronomètre." : "";
        std::string text = cardWhy_ + (add.empty() ? "" : " " + add);
        drawBox({{segmentLine(cur_), FontFace::Bold, fz(ui, 22), ui.theme().warm}, {segmentName(cur_), FontFace::Body, fz(ui, 16), ui.theme().text}},
                std::max(freeTop(), ui.screenH() * 0.3f), 1.0f, ui.theme().warm, ui.s(640), text, fz(ui, 16), ui.theme().textDim);
    }

    void drawEnd() {
        UIContext& ui = g_.ui;
        const MontagePlan& p = req_.plan;
        if (req_.tas) {
            // A segment of the TAS: the machine's time on it, never a Sum of Best.
            drawBox({{"Fin du segment du TAS", FontFace::Bold, fz(ui, 24), tasui::kTas},
                     {"Temps de la machine : " + formatGhostTime(p.total), FontFace::Bold, fz(ui, 20), ui.theme().text},
                     {"Meilleur temps trouvé par la machine, hors classement", FontFace::Body, fz(ui, 15), ui.theme().textDim}},
                    std::max(freeTop(), ui.screenH() * 0.3f), 1.0f, tasui::kTas);
            return;
        }
        std::string sum = p.total > 0.0f ? "Somme des meilleurs : " + formatGhostTime(p.total) : "Somme des meilleurs incomplète : " + formatGhostTime(doneSum_);
        std::vector<Line> lines{{"Fin des meilleurs segments", FontFace::Bold, fz(ui, 24), kGold}, {sum, FontFace::Bold, fz(ui, 20), ui.theme().text}};
        if (p.pbTime > 0.0f) {
            std::string rec = "Record : " + formatGhostTime(p.pbTime);
            if (float gain = p.possibleGain(); gain >= 0.0f) rec += " · " + formatGhostDelta(-gain) + " possible";
            lines.push_back({rec, FontFace::Body, fz(ui, 17), ui.theme().textDim});
        }
        int training = 0;
        for (const MontageSegment& s : segs()) training += s.source != BestSource::Run && s.source != BestSource::Online ? 1 : 0;
        std::string shown = std::to_string(p.withReplay) + " segment" + (p.withReplay > 1 ? "s" : "") + " sur " + std::to_string(count()) + " en replay";
        if (training > 0) shown += " · " + std::to_string(training) + " d'entraînement";
        lines.push_back({shown, FontFace::Body, fz(ui, 15), ui.theme().textDim});
        drawBox(lines, std::max(freeTop(), ui.screenH() * 0.3f), 1.0f, kGold);
    }

    /// Bottom: what is shown, where in the montage, and the controls.
    void drawStrip() {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const UITheme& th = ui.theme();
        const Rect& s = stripRect_;
        art.gradientV({s.x, s.y - ui.s(24), s.w, ui.s(24)}, Color{4, 8, 18, 0}, Color{4, 8, 18, 235});
        art.flat(s, 0.0f, Color{4, 8, 18, 235});
        const float x0 = s.x + ui.s(24), x1 = s.right() - ui.s(24), w = x1 - x0;
        float y = s.y + ui.s(14);
        // Title, and whether the replay plays exactly.
        std::string mode;
        Color mc = th.textDim;
        if (playback_ && (phase_ == Phase::Playing || phase_ == Phase::Seeking)) {
            if (playback_->desynced()) {
                mode = "Désynchronisé";
                mc = th.danger;
            } else {
                mode = "Rejoué à l'identique · " + std::to_string(playback_->checksPassed()) + " contrôles vérifiés";
                mc = th.success;
            }
        }
        const float tf = fz(ui, 20), mf0 = fz(ui, 15);
        const float modeRoom = w * 0.5f;
        const float mf = ui.fitFont(mode, FontFace::Bold, mf0, modeRoom, 0.8f);
        std::string modeShown = ui.elide(mode, FontFace::Bold, mf, modeRoom);
        const float modeW = modeShown.empty() ? 0.0f : ui.text().measure(modeShown, FontFace::Bold, ui.s(mf)).x + ui.s(24);
        const float cy = y + px(20) * 0.75f;
        const std::string title = "MEILLEURS SEGMENTS - " + (req_.levelName.empty() ? req_.levelId : req_.levelName);  // the title font has no « · »
        ui.label(ui.elide(title, FontFace::Title, tf, w - modeW), {x0, cy}, tf, kGold, Align::Left, FontFace::Title, VAlign::Middle);
        if (!modeShown.empty()) ui.label(modeShown, {x1, cy}, mf, mc, Align::Right, FontFace::Bold, VAlign::Middle);
        y += px(20) * 1.5f + ui.s(12);
        // The segments, as long as their best times; the current one lit, those without a replay dim.
        {
            Rect bar{x0, y, w, ui.s(10)};
            const float total = std::max(0.001f, sumBefore(count()));
            float bx = bar.x;
            const float gap = std::max(1.0f, ui.s(2));
            for (int i = 0; i < count(); ++i) {
                const MontageSegment& sg = segs()[static_cast<size_t>(i)];
                float sw = sg.duration > 0.0f ? bar.w * sg.duration / total : 0.0f;
                if (sw <= 0.0f) continue;
                Color c = !sg.hasReplay() ? Color{60, 66, 84, 255} : i < cur_ ? kGold.withAlpha(200) : i == cur_ ? kGold : Color{40, 50, 80, 255};
                Rect piece{bx, bar.y, std::max(1.0f, sw - gap), bar.h};
                art.panel(piece, ui.s(3), c);
                if (i == cur_ && phase_ == Phase::Playing && sg.duration > 0.0f) {
                    float k = std::clamp((playback_->runTime() - sg.start) / sg.duration, 0.0f, 1.0f);
                    art.flat({piece.x + piece.w * k - ui.s(1), bar.y - ui.s(3), std::max(1.0f, ui.s(2)), bar.h + ui.s(6)}, 0.0f, Color::white());
                }
                bx += sw;
            }
            y += ui.s(10) + ui.s(14);
        }
        // Controls: the segment before, play / pause, the next one, the speed; « Retour » on the right.
        const float bh = ui.s(50), gap = ui.s(12);
        UIContext::ButtonStyle st;
        st.small = true;
        const float backW = std::min(ui.s(180), w * 0.2f);
        const float room = w - backW - gap;
        const float bw = std::min(ui.s(230), (room - 3 * gap) / 4.0f);
        float bx = x0;
        UIContext::ButtonStyle prevSt = st;
        prevSt.enabled = cur_ > 0;
        if (ui.button("montage/prev", {bx, y, bw, bh}, "Segment précédent", prevSt) && prevSt.enabled) goTo(cur_ - 1);
        bx += bw + gap;
        UIContext::ButtonStyle playSt = st;
        playSt.primary = true;
        const std::string playText = phase_ == Phase::Done ? "Revoir" : playing_ ? "Pause" : "Lecture";
        if (ui.button("montage/play", {bx, y, bw, bh}, playText, playSt)) togglePlay();
        bx += bw + gap;
        UIContext::ButtonStyle nextSt = st;
        nextSt.enabled = cur_ < count();
        if (ui.button("montage/next", {bx, y, bw, bh}, "Segment suivant", nextSt) && nextSt.enabled) next();
        bx += bw + gap;
        if (ui.button("montage/speed", {bx, y, bw, bh}, kSpeedLabels[static_cast<size_t>(speedIdx_)], st))
            speedIdx_ = (speedIdx_ + 1) % static_cast<int>(kSpeeds.size());
        if (ui.button("montage/back", {x1 - backW, y, backW, bh}, "Retour", st)) closeRequested_ = true;
    }

    void handleShortcuts() {
        UIContext& ui = g_.ui;
        InputManager& in = g_.app.input();
        if (closeRequested_ || ui.backPressed()) {
            g_.app.popScene();
            return;
        }
        if (!ui.acceptsInput() || ui.editingText()) return;
        // 2.93: the replay viewer's keys (Paramètres › Contrôles › « Replays »): play / pause (K, X),
        // back / forward (J / L: the segment before, the next one).
        auto key = [&](Action a) { return in.keyPressedFor(a, true); };
        if (key(Action::ReplayPlay) || in.padPressed(Action::ReplayPlay)) togglePlay();
        if (key(Action::ReplayBack) && cur_ > 0) goTo(cur_ - 1);
        if (key(Action::ReplayForward) && cur_ < count()) next();
        if (in.menuPressed(Action::MenuTabPrev) && cur_ > 0) goTo(cur_ - 1);
        if (in.menuPressed(Action::MenuTabNext) && cur_ < count()) next();
    }

    GameServices& g_;
    SobMontageRequest req_;
    LevelData level_;
    bool mounted_ = false;
    std::string status_;
    bool failed_ = false;
    // 2.126: the loading (ui/screens/LoadingScreen.h).
    BackgroundLoad load_;
    std::shared_ptr<MontageOpen> opening_;    // the level and the replays, the worker's until it has ended
    std::shared_ptr<SegmentBuild> building_;  // a run, the worker's until it has ended
    bool finishing_ = false;                  // the main thread's part of a run built (textures, terrain)
    bool fullShown_ = false;                  // the bar drawn full once
    LoadingFinish finish_;
    bool opened_ = false;  // the first segment shown (the loading screen until then)
    Loaded loaded_;
    bool ready_ = false;
    // The replay shown now.
    std::shared_ptr<const ReplayData> replay_;
    std::unique_ptr<ReplayPlayback> playback_;
    std::string playFile_;
    bool playTraining_ = false;
    uint32_t gen_ = 0;
    std::unique_ptr<GameRenderer> renderer_;  // prepared by the first run's worker
    Hud hud_;
    FpsPill fps_;  // 2.132: « Afficher les FPS »
    PowerKeyMap powerKeys_;
    bool powerKeysReady_ = false;
    // Where the montage is.
    Phase phase_ = Phase::Card;
    int cur_ = 0;
    float doneSum_ = 0.0f;
    float cardT_ = 0.0f;
    std::string cardWhy_;
    float bannerT_ = 0.0f;
    bool playing_ = true;
    int speedIdx_ = 1;
    float acc_ = 0.0f;
    bool closeRequested_ = false;
    // Layout of the last frame.
    Rect stripRect_, chronoRect_;
    std::vector<Rect> hudRects_;
};

}  // namespace

std::unique_ptr<Scene> makeSobMontage(GameServices& g, SobMontageRequest req) { return std::make_unique<SobMontageScene>(g, std::move(req)); }

}  // namespace cosmic
