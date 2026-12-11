#pragma once

// 2.126 — opening a run to watch never blocks the main thread (docs/GHOST_RACING.md § « Lecteur de replay avancé »).
//
// What can be done elsewhere — a replay read and checked, the level read and parsed, its fingerprints, its world
// built, the simulation caught up to the moment asked, the copies of the level kept behind it (points de reprise) —
// runs on a worker thread of its own (BackgroundLoad). The worker owns everything it builds: nothing is shared with
// the main thread but the job's progress (atomics and a mutex) until the worker has ended and been joined; then the
// screen takes the result. What only the main thread may do (textures, the terrain's render targets) is done after,
// a few milliseconds per image.
//
// Meanwhile the screen shows the loading screen (drawLoadingScreen): its title (« Chargement du TAS… »), what is
// loaded, a real progress bar (from the steps done and the steps simulated, never a bar going round), the step under
// way (« Lecture du replay », « Préparation du niveau », « Avance jusqu'à 0:42,5 »…) and « Annuler » (Échap, B, a
// click), which stops the worker cleanly and goes back. A loading that fails shows its error instead of the bar, and
// « Retour ». Every text is measured into the room left by what is placed before it, at any window size.

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "engine/core/Math.h"

namespace cosmic {

class GameRenderer;
class Renderer;
class ResourceManager;
class Scene;
class UIContext;

class BackgroundLoad {
public:
    /// What the worker reports, and how it learns that it was cancelled (thread-safe).
    class Progress {
    public:
        /// A new step: its label (French, translated when drawn) and the part of the bar it covers.
        void step(const std::string& label, float from, float to);
        /// How far the step under way is (0..1).
        void within(float f);
        /// « Annuler » chosen (or the screen left): the worker stops as soon as it can.
        bool cancelled() const;

    private:
        friend class BackgroundLoad;
        struct State;
        explicit Progress(State& s) : s_(s) {}
        State& s_;
    };
    /// The work, on the worker thread: "" once done, else what went wrong (French, shown instead of the bar).
    using Work = std::function<std::string(Progress&)>;

    BackgroundLoad();
    ~BackgroundLoad();  // cancels and waits for the worker
    BackgroundLoad(const BackgroundLoad&) = delete;
    BackgroundLoad& operator=(const BackgroundLoad&) = delete;

    /// Starts `work` on its own thread (a job already running is cancelled first).
    void start(Work work);
    /// The worker runs (started, not ended yet).
    bool running() const;
    /// Called by the main thread each image: true once, when the worker has ended (it is joined then: what it built
    /// can be taken).
    bool poll();
    bool ended() const { return ended_; }
    /// Ended with an error (or cancelled).
    bool failed() const;
    std::string error() const;
    /// The bar (0..1) and the step under way.
    float fraction() const;
    std::string step() const;
    /// Asks the worker to stop and waits for it (the step under way ends first). Nothing it built is kept.
    void cancel();

private:
    std::shared_ptr<Progress::State> state_;
    std::thread thread_;
    bool ended_ = false;
    bool notStarted_ = false;  // no thread to be had: poll() tells the failure once
};

/// The main thread's part of a loading, once its worker has ended: the textures the worker asked for get their pixels
/// (ResourceManager::finishDeferred), then the terrain it laid out is baked (GameRenderer::bakeTerrain), a few
/// milliseconds per image. Its share of the bar (done()) only grows.
class LoadingFinish {
public:
    void begin(ResourceManager& res, const GameRenderer* renderer);
    /// One image's part: true once everything is made.
    bool step(ResourceManager& res, Renderer& r, GameRenderer* renderer, double texturesMs = 4.0, double terrainMs = 6.0);
    float done() const { return done_; }

private:
    size_t total_ = 0;
    float done_ = 0.0f;
};

/// What the loading screen shows.
struct LoadingView {
    std::string title;      // « Chargement du TAS… »
    std::string detail;     // what is loaded, one line (« TAS · ANY% · meilleur temps trouvé par la machine »); may be empty
    bool detailVerbatim = false;  // a player's name or words: never translated
    float fraction = 0.0f;  // 0..1
    std::string step;       // the step under way
    std::string error;      // a loading that failed: shown instead of the bar
};

/// The loading screen over the whole window; true when « Annuler » (« Retour » once failed) was chosen: the button
/// (a click, Entrée / A on it), Échap or B. `id`: the widgets' prefix.
bool drawLoadingScreen(UIContext& ui, const LoadingView& v, const std::string& id = "loading");

/// What the loading screen drew last (tests: nothing overlaps, everything inside its panel): the panel, then each
/// text, bar and button, named.
struct LoadingPieces {
    Rect frame;
    std::vector<std::pair<std::string, Rect>> items;
    float fraction = 0.0f;  // the bar drawn
    std::string step, error;
    uint64_t frames = 0;  // loading screens drawn since the game started
};
const LoadingPieces& loadingScreenPieces();

/// Tests: a replay viewer (ui/screens/ReplayScene.cpp) once loaded and shown: the step it shows and the digest of its
/// simulation's state (false while it loads, or when it shows a recorded trajectory).
bool replayViewerState(Scene& s, uint32_t& tick, uint64_t& hash);

/// « 0:42,5 »: a moment of a run as the loading screen says it (« Avance jusqu'à 0:42,5 »).
std::string loadingMoment(double seconds);

}  // namespace cosmic
