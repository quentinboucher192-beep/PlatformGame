#pragma once

#include <SDL3/SDL.h>

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/FramePacer.h"
#include "engine/core/Scene.h"
#include "engine/core/SystemProbe.h"
#include "engine/input/InputManager.h"
#include "engine/rendering/Renderer.h"
#include "engine/rendering/Text.h"
#include "engine/resources/ResourceManager.h"

namespace cosmic {

struct AppConfig {
    std::string title = "Cosmic Platformer";
    int width = 1600;
    int height = 900;
    bool fullscreen = false;
    bool vsync = true;
    /// « Images par seconde » (FramePacer.h): kFpsUnlimited, kFpsVSync or a cap. kFpsVSync and
    /// `vsync` both ask for the vertical synchronisation.
    int fpsLimit = kFpsUnlimited;
    bool headless = false;  // automated runs: hidden window, no audio device needed
};

/// Owns the window and every engine service, runs the main loop with a fixed-step
/// simulation (120 Hz) and variable-rate rendering, and manages the scene stack with
/// fade transitions.
class Application {
public:
    static constexpr float kFixedHz = 120.0f;
    static constexpr float kFixedDt = 1.0f / kFixedHz;

    bool init(const AppConfig& config);
    void run();
    void shutdown();
    void quit() { running_ = false; }

    // Services
    Renderer& renderer() { return renderer_; }
    TextRenderer& text() { return text_; }
    InputManager& input() { return input_; }
    AudioSystem& audio() { return audio_; }
    ResourceManager& resources() { return resources_; }
    SDL_Window* window() const { return window_; }

    // Scene stack (operations are deferred to the start of the next frame)
    void pushScene(std::unique_ptr<Scene> scene);
    void popScene();
    /// Replaces the whole stack with `scene` after a fade to black.
    void switchScene(std::unique_ptr<Scene> scene, float fade = 0.35f);
    /// Replaces the top scene after a fade.
    void replaceTop(std::unique_ptr<Scene> scene, float fade = 0.35f);
    Scene* topScene() const { return scenes_.empty() ? nullptr : scenes_.back().get(); }
    size_t sceneCount() const { return scenes_.size(); }
    /// 2.81: a scene of the stack holds the notifications (a run, a raid, a story: the player is in a level, even
    /// under its pause menu).
    bool anySceneHoldsNotifications() const {
        for (const auto& s : scenes_)
            if (s && s->holdsNotifications()) return true;
        return false;
    }
    bool transitioning() const { return fadeState_ != Fade::None; }
    /// 2.149: the scenes of the stack, the bottom one first (the « moment sûr » of the texture updates reads their
    /// names, Scene::safeMomentName), and whether a change of the stack waits for the next frame.
    std::vector<const Scene*> sceneStack() const {
        std::vector<const Scene*> out;
        out.reserve(scenes_.size());
        for (const auto& s : scenes_) out.push_back(s.get());
        return out;
    }
    bool stackChangePending() const { return !pending_.empty() || fadeTarget_ != nullptr; }
    /// The screen shown when a « Retour » takes away the last scene (the main menu): only
    /// quit() closes the game, never an empty stack.
    void setRootScene(std::function<std::unique_ptr<Scene>()> make) { rootScene_ = std::move(make); }

    // Window
    void setFullscreen(bool on);
    bool fullscreen() const { return fullscreen_; }
    void setVSync(bool on);
    /// « Images par seconde »: kFpsUnlimited (no synchronisation, no wait), kFpsVSync, or a cap
    /// (FramePacer). Never touches the simulation: it stays at kFixedHz, the drawn positions
    /// interpolated between its steps.
    void setFrameRateLimit(int limit);
    int frameRateLimit() const { return fpsLimit_; }
    void setWindowSize(int w, int h);

    // Diagnostics
    bool debugOverlay = false;
    float fps() const { return fps_; }
    float frameTime() const { return frameMs_; }
    void requestScreenshot(const std::string& path) { screenshotPath_ = path; }

    // Automated runs (tests / headless verification): quit after N frames and save
    // screenshots at chosen frames.
    int maxFrames = 0;
    std::vector<std::pair<int, std::string>> scheduledScreenshots;
    uint64_t frameIndex() const { return frame_; }
    /// Automated checks (tests): `n` more frames of the main loop, then back to the caller (it
    /// may be called again, the scenes kept).
    void runFrames(int n) {
        maxFrames = static_cast<int>(frame_) + n;
        running_ = true;
        run();
    }
    /// Simulated frame delta used in headless mode (deterministic).
    float headlessDt = 1.0f / 60.0f;
    /// Headless runs that talk to a real server: frames paced at real time (tests).
    bool headlessRealtime = false;
    bool headless() const { return config_.headless; }

    /// Hook called every frame after the scenes updated (background services).
    std::function<void(float)> onUpdate;
    /// F11 / Alt+Entrée switched the full screen: the game keeps its setting in step (so that
    /// leaving the settings, which apply the saved value, never undoes it).
    std::function<void(bool on)> onFullscreenToggled;
    /// Before each scene is drawn: `covered` when another scene is above it (the UI then
    /// ignores input for it), and once more with false before the overlays.
    std::function<void(bool covered)> onSceneRender;
    /// Hook called every frame after the scenes rendered (debug overlay, toasts).
    std::function<void()> onOverlay;
    /// Hook for global hotkeys (returns true if consumed).
    std::function<bool(const SDL_Event&)> onGlobalEvent;

private:
    enum class Fade { None, Out, In };
    struct PendingOp {
        enum Kind { Push, Pop, Switch, ReplaceTop } kind;
        std::unique_ptr<Scene> scene;
        float fade = 0.35f;
    };
    void applyPending();
    /// 2.144: the scenes leaving the stack go through Scene::onDiscard (one may keep itself), then are destroyed.
    static void discard(std::unique_ptr<Scene> scene);
    void discardAll();
    void discardTop();
    void processEvents();
    void renderFrame(float alpha);
    void saveScreenshot(const std::string& path);

    AppConfig config_;
    SDL_Window* window_ = nullptr;
    Renderer renderer_;
    TextRenderer text_;
    InputManager input_;
    AudioSystem audio_;
    ResourceManager resources_;
    std::vector<std::unique_ptr<Scene>> scenes_;
    std::function<std::unique_ptr<Scene>()> rootScene_;
    std::vector<PendingOp> pending_;
    std::unique_ptr<Scene> fadeTarget_;
    PendingOp::Kind fadeKind_ = PendingOp::Switch;
    Fade fadeState_ = Fade::None;
    float fadeT_ = 0.0f, fadeDur_ = 0.35f;
    bool running_ = false;
    bool fullscreen_ = false;
    bool cursorHidden_ = false;
    void updateCursor();
    float fps_ = 0.0f, frameMs_ = 0.0f;
    uint64_t frame_ = 0;
    std::string screenshotPath_;
    int fpsLimit_ = kFpsUnlimited;
    FramePacer pacer_;
    /// The end of a frame: waits for the cap's deadline (sleeping, then precisely), if any.
    void paceFrame();
    /// 2.132: once a second, what the reports tell of the game's resources and memory (DiagState.h).
    void publishDiagnostics();
public:
    /// 2.143 (the reports' « top_textures »): the largest textures, « path WxH N Mo », whole items within `room` characters.
    static std::string topTexturesText(const std::vector<ResourceManager::Budget::Item>& biggest, size_t room);
private:
    uint64_t diagAtNs_ = 0, memoryNotedNs_ = 0;
    /// 2.145.2: publishDiagnostics' calls; the system's measures (heap, memory, display) every kSystemDiagEvery of them.
    uint64_t diagCalls_ = 0;
    static constexpr uint64_t kSystemDiagEvery = 5;
    /// 2.146.1 (docs/PERFORMANCE.md « Mesure de la mémoire »): the process's memory and the heap's summary measured by
    /// a thread of their own (SystemProbe.h), never by this one; publishDiagnostics() reads each new measure once.
    SystemProbe probe_;
    uint64_t probeSerial_ = 0;
    /// The release of unused textures (ResourceManager::releaseUnused): its clock (the app's time) and next pass.
    double resourceClock_ = 0.0, resourceReleaseAt_ = 0.0;
    uint64_t textureBytes_ = 0;  // what the textures weighed at the last publishDiagnostics()
    static constexpr double kTextureGrace = 60.0, kShortTextureGrace = 10.0;
    /// 2.143: an image still held but not drawn for this long gives its pixels back (ResourceManager::releaseUnused).
    static constexpr double kIdlePixels = 45.0, kShortIdlePixels = 15.0;
    /// 2.143.1: the computer has memory to spare (less than kLowMemoryLoad % in use and kLowMemoryFree free): the images
    /// are kept longer (no read again a minute later), the small ones longest.
    bool lowMemory_ = true;
    static constexpr int kLowMemoryLoad = 85;
    bool hiresShort_ = false;  // 2.237: ResourceManager::setShortOfMemory (lowMemory_, with a margin to leave it)
    static constexpr uint64_t kLowMemoryFree = 1536ull << 20;
    static constexpr double kRoomyTextureGrace = 180.0, kRoomyIdlePixels = 180.0;
    static constexpr double kSmallTextureGrace = 120.0, kRoomySmallTextureGrace = 600.0;
    /// 2.143.1: the heap's free memory given back to the system (sysinfo::trimHeap, by a worker): at most this often,
    /// when the heap keeps at least kTrimFreeBytes it does not use.
    double trimAt_ = 0.0;
    static constexpr double kTrimEverySeconds = 20.0;
    static constexpr uint64_t kTrimFreeBytes = 48ull << 20;
    std::shared_ptr<std::atomic<bool>> trimming_ = std::make_shared<std::atomic<bool>>(false);
    void trimHeapSoon();
public:
    /// 2.143.1: a line of the log telling where the memory is (at each screen switch: the reports keep the last lines).
    /// 2.146.1: what the system says measured and written by the probe's thread (SystemProbe.h), unless `now` (the end
    /// of the session: written before the game closes).
    void logMemory(const char* where, bool now = false);
private:
    /// 2.143: about this many milliseconds per frame giving prefetched images to the graphics card (at least one).
    static constexpr double kPrefetchMsPerFrame = 3.0;
    static constexpr uint64_t kHeavyTextureBytes = 512ull << 20;
};

}  // namespace cosmic
