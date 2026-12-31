#include "engine/core/Application.h"
#include "CosmicVersion.h"

#include <SDL3_image/SDL_image.h>
#include <SDL3_ttf/SDL_ttf.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <optional>
#include <thread>
#include <typeinfo>
#include <vector>

#include "engine/core/DiagState.h"
#include "engine/core/Diagnostics.h"
#include "engine/core/I18n.h"
#include "engine/core/Log.h"
#include "engine/core/MemoryHolders.h"
#include "engine/core/Paths.h"
#include "engine/core/Perf.h"
#include "engine/core/ReportExtras.h"
#include "engine/core/SystemStats.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/Tasks.h"

namespace cosmic {

bool Application::init(const AppConfig& config) {
    config_ = config;
    // « Images par seconde » (docs/PERFORMANCE.md): the vertical synchronisation only when asked for.
    const bool vsync = config.vsync || config.fpsLimit == kFpsVSync;
    fpsLimit_ = vsync ? kFpsVSync : (config.fpsLimit > 0 ? config.fpsLimit : kFpsUnlimited);
    pacer_.setLimit(config.headless ? 0 : (fpsLimit_ > 0 ? fpsLimit_ : 0));
    SDL_SetAppMetadata("Cosmic Platformer", COSMIC_VERSION_STRING, "com.cosmicstudio.cosmicplatformer");
    SDL_SetHint(SDL_HINT_RENDER_VSYNC, vsync ? "1" : "0");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_EVENTS)) {
        Log::error("SDL_Init failed: {}", SDL_GetError());
        return false;
    }
    if (!config.headless && !SDL_InitSubSystem(SDL_INIT_AUDIO)) Log::warn("Audio subsystem unavailable: {}", SDL_GetError());

    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (config.headless) flags |= SDL_WINDOW_HIDDEN;
    window_ = SDL_CreateWindow(config.title.c_str(), config.width, config.height, flags);
    if (!window_) {
        Log::error("SDL_CreateWindow failed: {}", SDL_GetError());
        return false;
    }
    SDL_SetWindowMinimumSize(window_, 960, 540);
    if (!renderer_.init(window_, vsync && !config.headless)) return false;
    setFullscreen(config.fullscreen && !config.headless);

    if (!TTF_Init()) Log::error("TTF_Init failed: {}", SDL_GetError());
    auto font = [](const char* f) { return Paths::toUtf8(Paths::assetsDir() / "fonts" / f); };
    text_.init(renderer_, font("Orbitron.ttf"), font("ChakraPetch-Regular.ttf"), font("ChakraPetch-SemiBold.ttf"));

    if (!config.headless) audio_.init();
    resources_.init(&renderer_, &audio_);
    // 2.143.1 (docs/PERFORMANCE.md « Mémoire et chargements »): in the game, a texture drawn before its pixels are decoded
    // never waits for them (a worker decodes them); the automated checks (headless) wait, their captures exact.
    resources_.setDrawWaits(config.headless);
    resources_.setSmallTextureGrace(kSmallTextureGrace);
    input_.init();

    // Window icon
    if (auto p = resources_.resolve("ui/app_icon.png")) {
        if (SDL_Surface* icon = IMG_Load(Paths::toUtf8(*p).c_str())) {
            SDL_SetWindowIcon(window_, icon);
            SDL_DestroySurface(icon);
        }
    }
    running_ = true;
    return true;
}

void Application::shutdown() {
    for (auto it = scenes_.rbegin(); it != scenes_.rend(); ++it) (*it)->onExit();
    scenes_.clear();
    pending_.clear();
    fadeTarget_.reset();
    resources_.shutdown();
    text_.shutdown();
    input_.shutdown();
    audio_.shutdown();
    renderer_.shutdown();
    if (window_) SDL_DestroyWindow(window_);
    window_ = nullptr;
    TTF_Quit();
    SDL_Quit();
}

void Application::pushScene(std::unique_ptr<Scene> scene) { pending_.push_back({PendingOp::Push, std::move(scene)}); }
void Application::popScene() { pending_.push_back({PendingOp::Pop, nullptr}); }
void Application::switchScene(std::unique_ptr<Scene> scene, float fade) {
    pending_.push_back({PendingOp::Switch, std::move(scene), fade});
}
void Application::replaceTop(std::unique_ptr<Scene> scene, float fade) {
    pending_.push_back({PendingOp::ReplaceTop, std::move(scene), fade});
}

void Application::discard(std::unique_ptr<Scene> scene) {
    if (Scene* s = scene.get()) s->onDiscard(scene);
}

void Application::discardAll() {
    std::vector<std::unique_ptr<Scene>> gone;
    gone.swap(scenes_);
    for (auto it = gone.rbegin(); it != gone.rend(); ++it) discard(std::move(*it));
}

void Application::discardTop() {
    if (scenes_.empty()) return;
    std::unique_ptr<Scene> top = std::move(scenes_.back());
    scenes_.pop_back();
    discard(std::move(top));
}

void Application::applyPending() {
    // Fades delay switch / replace operations: the swap happens at full black.
    if (fadeState_ != Fade::None) return;
    if (pending_.empty()) return;
    PERF_SCOPE("Changement d'écran");
    struct TopName {  // the performance context follows the scene on top (docs/PERFORMANCE.md)
        Application& app;
        ~TopName() {
            if (const Scene* top = app.topScene()) {
                const std::string name = perf::typeName(typeid(*top));
                perf::setScene(name);
                app.logMemory(name.c_str());  // 2.143.1: where the memory is, at each screen (the reports keep the log)
            }
        }
    } topName{*this};
    while (!pending_.empty()) {
        PendingOp op = std::move(pending_.front());
        pending_.erase(pending_.begin());
        switch (op.kind) {
            case PendingOp::Push:
                if (op.scene) {
                    op.scene->attach(this);
                    scenes_.push_back(std::move(op.scene));
                    scenes_.back()->onEnter();
                }
                break;
            case PendingOp::Pop:
                if (!scenes_.empty()) {
                    scenes_.back()->onExit();
                    discardTop();
                    if (!scenes_.empty()) scenes_.back()->onResume();
                    // A « Retour » from a screen that replaced the whole stack: back to the
                    // root screen (main menu) instead of an empty stack, which would end the game.
                    else if (rootScene_ && running_) {
                        if (std::unique_ptr<Scene> root = rootScene_()) {
                            root->attach(this);
                            scenes_.push_back(std::move(root));
                            scenes_.back()->onEnter();
                        }
                    }
                }
                break;
            case PendingOp::Switch:
            case PendingOp::ReplaceTop:
                if (op.fade > 0.0f && !scenes_.empty()) {
                    fadeTarget_ = std::move(op.scene);
                    fadeKind_ = op.kind;
                    fadeState_ = Fade::Out;
                    fadeT_ = 0.0f;
                    fadeDur_ = op.fade;
                    return;
                }
                if (op.kind == PendingOp::Switch) {
                    for (auto it = scenes_.rbegin(); it != scenes_.rend(); ++it) (*it)->onExit();
                    discardAll();
                } else if (!scenes_.empty()) {
                    scenes_.back()->onExit();
                    discardTop();
                }
                if (op.scene) {
                    op.scene->attach(this);
                    scenes_.push_back(std::move(op.scene));
                    scenes_.back()->onEnter();
                }
                break;
        }
    }
}

void Application::processEvents() {
    input_.beginFrame();
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        SDL_ConvertEventToRenderCoordinates(renderer_.sdl(), &e);
        // 2.229: the graphics card was reset (Direct3D lost its device: a driver that stopped answering, a GPU short of
        // memory). Every texture made before is dead from now on (Texture::stale()), whatever screen is shown.
        if (e.type == SDL_EVENT_RENDER_DEVICE_RESET) {
            renderer_.deviceReset();
            const size_t images = resources_.deviceReset();
            Log::warn("Carte graphique réinitialisée : {} image(s) relue(s), textes, terrain et cibles refaits", images);
        }
        if (e.type == SDL_EVENT_QUIT) {
            running_ = false;
            continue;
        }
        // 2.93: F11, F3 and F12 are the player's (Paramètres › Contrôles › « Partout »): a key of the
        // keyboard, never a menu's; none while a key is being chosen (it may be that one), none of the
        // letters while typing (Alt+Entrée stays the full screen's, fixed).
        const SDL_Scancode sc = e.type == SDL_EVENT_KEY_DOWN ? e.key.scancode : SDL_SCANCODE_UNKNOWN;
        auto bound = [&](Action a) {
            if (sc == SDL_SCANCODE_UNKNOWN || input_.capturing()) return false;
            if (input_.textInputActive() && !(sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12) && !(sc >= SDL_SCANCODE_F13 && sc <= SDL_SCANCODE_F24))
                return false;
            for (SDL_Scancode k : input_.bindings().keys[static_cast<int>(a)])
                if (k == sc) return true;
            return false;
        };
        if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
            if (bound(Action::Fullscreen) || (e.key.scancode == SDL_SCANCODE_RETURN && (e.key.mod & SDL_KMOD_ALT))) {
                setFullscreen(!fullscreen_);
                if (onFullscreenToggled) onFullscreenToggled(fullscreen_);
                continue;
            }
            if (bound(Action::DebugOverlay)) {
                debugOverlay = !debugOverlay;
                continue;
            }
            if (bound(Action::Screenshot)) {
                screenshotPath_ = Paths::toUtf8(Paths::screenshotsDir() /
                                                ("cosmic_" + std::to_string(SDL_GetTicks()) + ".png"));
                continue;
            }
        }
        if (onGlobalEvent && onGlobalEvent(e)) continue;
        input_.handleEvent(e);
        if (!scenes_.empty() && fadeState_ == Fade::None) scenes_.back()->handleEvent(e);
    }
}

void Application::run() {
    Uint64 last = SDL_GetPerformanceCounter();
    const double freq = static_cast<double>(SDL_GetPerformanceFrequency());
    double accumulator = 0.0;
    float fpsTimer = 0.0f;
    int fpsFrames = 0;

    while (running_) {
        // A frame starts (the watchdog's heartbeat); 2.145: with the page faults so far (a hitch's count, its report).
        if (perf::onMainThread()) {
            perf::monitor().tick(perf::nowNs(), sysinfo::pageFaults());
            // 2.237: a game crawling for half a minute writes its « lenteur » report now (by the probe's thread).
            diag::checkSustainedSlow([this](std::function<void()> job) { return probe_.post(std::move(job)); });
        }
        applyPending();
        if (scenes_.empty() && fadeState_ == Fade::None && pending_.empty()) break;
        updateCursor();

        Uint64 now = SDL_GetPerformanceCounter();
        double dt = static_cast<double>(now - last) / freq;
        last = now;
        if (config_.headless) {
            if (headlessRealtime) {
                double spent = static_cast<double>(SDL_GetPerformanceCounter() - now) / freq;
                (void)spent;
                Uint64 target = static_cast<Uint64>(headlessDt * 1000.0f);
                if (dt * 1000.0 < static_cast<double>(target)) SDL_Delay(static_cast<Uint32>(target - static_cast<Uint64>(dt * 1000.0)));
            }
            dt = headlessDt;
        }
        dt = std::min(dt, 0.1);  // breakpoint / window drag protection
        frameMs_ = static_cast<float>(dt * 1000.0);
        fpsTimer += static_cast<float>(dt);
        ++fpsFrames;
        if (fpsTimer >= 0.5f) {
            fps_ = fpsFrames / fpsTimer;
            fpsTimer = 0.0f;
            fpsFrames = 0;
        }

        {
            perf::PhaseScope phase(perf::Phase::Events);
            processEvents();
            input_.update(static_cast<float>(dt));
        }

        // Transition fade progression
        if (fadeState_ != Fade::None) {
            fadeT_ += static_cast<float>(dt);
            if (fadeState_ == Fade::Out && fadeT_ >= fadeDur_) {
                if (fadeKind_ == PendingOp::Switch) {
                    for (auto it = scenes_.rbegin(); it != scenes_.rend(); ++it) (*it)->onExit();
                    discardAll();
                } else if (!scenes_.empty()) {
                    scenes_.back()->onExit();
                    discardTop();
                }
                if (fadeTarget_) {
                    PERF_SCOPE("Changement d'écran");
                    fadeTarget_->attach(this);
                    scenes_.push_back(std::move(fadeTarget_));
                    scenes_.back()->onEnter();
                    const std::string name = perf::typeName(typeid(*scenes_.back()));
                    perf::setScene(name);
                    logMemory(name.c_str());  // 2.143.1
                }
                fadeState_ = Fade::In;
                fadeT_ = 0.0f;
                // Do not count the loading time of the new scene in the next frame.
                last = SDL_GetPerformanceCounter();
                accumulator = 0.0;
            } else if (fadeState_ == Fade::In && fadeT_ >= fadeDur_) {
                fadeState_ = Fade::None;
            }
        }

        // Fixed-step simulation of the top scene (and the scenes below an overlay that asks for it).
        accumulator += dt;
        int steps = 0;
        std::optional<perf::PhaseScope> simPhase;
        if (accumulator >= kFixedDt) simPhase.emplace(perf::Phase::Simulation);
        while (accumulator >= kFixedDt && steps < 8) {
            for (size_t i = 0; i < scenes_.size(); ++i) {
                bool top = i + 1 == scenes_.size();
                bool belowUpdates = !top && scenes_[i + 1]->isOverlay() && scenes_[i + 1]->updatesSceneBelow();
                if (top || belowUpdates || scenes_[i]->updatesWhenCovered()) scenes_[i]->fixedUpdate(kFixedDt);
            }
            accumulator -= kFixedDt;
            ++steps;
        }
        if (steps == 8) accumulator = 0.0;
        simPhase.reset();
        // The drawn positions between the two last steps (display only: the simulation never sees it).
        float alpha = static_cast<float>(accumulator / kFixedDt);

        {
            perf::PhaseScope phase(perf::Phase::Update);
            for (size_t i = 0; i < scenes_.size(); ++i) {
                bool top = i + 1 == scenes_.size();
                bool belowUpdates = !top && scenes_[i + 1]->isOverlay() && scenes_[i + 1]->updatesSceneBelow();
                if (top || belowUpdates || scenes_[i]->updatesWhenCovered()) scenes_[i]->update(static_cast<float>(dt));
            }
            audio_.updateLoops();
            if (onUpdate) onUpdate(static_cast<float>(dt));
            // 2.143 (docs/PERFORMANCE.md « Mémoire et chargements »): what a screen prefetched (a raid zone being entered),
            // decoded by the workers meanwhile, given to the graphics card a few at a time before this frame is drawn.
            resources_.pumpPrefetch(kPrefetchMsPerFrame);
            audio_.pumpPrefetch();
        }

        renderFrame(alpha);
        // Between two frames (no draw under way), about once a second: the textures and animations of the screens
        // closed a while ago, that nothing holds any more, released (sooner when they weigh a lot: a PC short of
        // memory failed to decode the next one). The app's time, not the wall clock: the same in a headless run.
        resourceClock_ += dt;
        Texture::setUseClock(static_cast<uint32_t>(resourceClock_));  // 2.143: when each image is drawn (Texture::usedAt)
        if (resourceClock_ >= resourceReleaseAt_) {
            // 2.145.2: named in the reports (it ran outside the loop's phases: « Boucle : hors des phases »).
            PERF_SCOPE("Ressources : libération des inutilisées");
            resourceReleaseAt_ = resourceClock_ + 1.0;
            // 2.143.1: kept longer while the computer has memory to spare (a texture released is read again when it is
            // next asked for: the « Ressources libérées » every few seconds of a PC with room), sooner when it has none.
            const bool heavy = textureBytes_ > kHeavyTextureBytes;
            const double grace = heavy ? kShortTextureGrace : lowMemory_ ? kTextureGrace : kRoomyTextureGrace;
            resources_.setSmallTextureGrace(heavy ? kShortTextureGrace : lowMemory_ ? kSmallTextureGrace : kRoomySmallTextureGrace);
            // 2.143: an image still held but not drawn for a while (a raid zone left, a world never shown) gives its
            // pixels back (read again when it is next drawn); sooner when the images weigh a lot. 2.143.1: never one the
            // screen pinned (the zone shown, its bosses' phases), later when memory is not short.
            const double idle = textureBytes_ > kHeavyTextureBytes / 2 ? kShortIdlePixels : lowMemory_ ? kIdlePixels : kRoomyIdlePixels;
            const size_t dropped = resources_.pixelsDropped();
            const size_t n = resources_.releaseUnused(resourceClock_, grace, idle);
            if (n) Log::info("Ressources libérées : {} (inutilisées depuis {} s)", n, static_cast<int>(grace));
            const size_t d = resources_.pixelsDropped() - dropped;
            if (d) Log::info("Images rendues à la mémoire : {} (non dessinées depuis {} s)", d, static_cast<int>(idle));
            if (n || d) trimHeapSoon();
        }
        if (const uint64_t t = SDL_GetTicksNS(); t - diagAtNs_ >= 1'000'000'000ull) {
            diagAtNs_ = t;
            PERF_SCOPE("Mesure de la mémoire");  // 2.145.2: named in the reports, like the release above
            publishDiagnostics();
        }
        ++frame_;
        if (maxFrames > 0 && frame_ >= static_cast<uint64_t>(maxFrames)) running_ = false;
        if (!config_.headless) paceFrame();
    }
}

void Application::trimHeapSoon() {
    // 2.143.1: what was freed (textures' pixels, a world, a cache) given back to the system by a worker, at most every
    // kTrimEverySeconds, when the heap keeps enough of it unused; never twice at once. 2.146.1: the heap's summary read
    // by the probe's thread too (SystemProbe.h), never by this one.
    if (resourceClock_ < trimAt_ || trimming_->load()) return;
    trimAt_ = resourceClock_ + kTrimEverySeconds;
    trimming_->store(true);
    const bool posted = probe_.post([flag = trimming_] {
        const sysinfo::Heap h = sysinfo::heap();
        if (h.valid && h.committed >= h.used + kTrimFreeBytes) sysinfo::trimHeap();
        flag->store(false);
    });
    if (!posted) trimming_->store(false);
}

void Application::logMemory(const char* where, bool now) {
    // What this thread holds (the textures, the sounds, the holders the game registered — memory::addHolder: the online
    // answers kept, a raid's worlds…), counted here; what the system says (the process's memory, the heap's summary)
    // measured by the probe's thread, which writes the line (2.146.1: never a call to the system on this thread).
    const ResourceManager::Budget b = resources_.budget(0);
    std::string held;
    for (const memory::Held& x : memory::measureHolders()) {
        held += ", " + std::string(x.key) + " " + std::to_string(x.measure.bytes >> 20);
        if (x.countKey && x.measure.count >= 0) held += " (" + std::to_string(x.measure.count) + ")";
    }
    std::string ours = "textures " + std::to_string(Texture::liveBytes(Texture::Kind::Image) >> 20) + " Mo (dont ×2 / ×4 " +
                       std::to_string(Texture::hiresBytes() >> 20) + " ; + textes " +
                       std::to_string(Texture::liveBytes(Texture::Kind::Text) >> 20) + ", cibles " +
                       std::to_string(Texture::liveBytes(Texture::Kind::Target) >> 20) + ", terrain " +
                       std::to_string(Texture::liveBytes(Texture::Kind::Terrain) >> 20) + "), pixels décodés " +
                       std::to_string(b.decodedBytes >> 20) + " Mo, sons " + std::to_string(audio_.cachedBytes() >> 20) + " Mo";
    auto write = [where = std::string(where), ours = std::move(ours), held = std::move(held), heap = now || diag::monitoring()] {
        const sysinfo::Memory m = sysinfo::memory();
        const sysinfo::Heap h = heap ? sysinfo::heap() : sysinfo::Heap{};
        const std::string tas = h.valid ? std::to_string(h.used >> 20) + " / " + std::to_string(h.committed >> 20) + " Mo" : "non mesuré";
        Log::info("Mémoire ({}) : engagée {} Mo, travail {} Mo, tas {}, {}, libre {} Mo{}", where, m.commit >> 20, m.workingSet >> 20, tas, ours,
                  m.availPhys >> 20, held);
    };
    if (now) write();
    else probe_.post(std::move(write));
}

void Application::publishDiagnostics() {
    // What the reports tell of the game's budgets (docs/PERFORMANCE.md « Ce qu'un rapport contient »): kept in the
    // context's fixed slots, read by a crash handler, the watchdog or a report without asking this thread.
    const ResourceManager::Budget b = resources_.budget(8);
    textureBytes_ = b.textureBytes;
    diag::setContext("textures", static_cast<int64_t>(b.textures));
    diag::setContext("texture_mb", static_cast<int64_t>(b.textureBytes >> 20));
    // 2.143: the other holders of memory — textures handed out never drawn (no pixels), the terrain's chunks, the
    // texts' textures, the sounds.
    diag::setContext("textures_waiting", static_cast<int64_t>(b.waiting));
    diag::setContext("terrain_chunks", static_cast<int64_t>(Texture::liveCount(Texture::Kind::Terrain)));
    diag::setContext("terrain_mb", static_cast<int64_t>(Texture::liveBytes(Texture::Kind::Terrain) >> 20));
    diag::setContext("text_mb", static_cast<int64_t>(Texture::liveBytes(Texture::Kind::Text) >> 20));
    // 2.151 (docs/ASSET_OVERRIDES.md « Haute résolution »): the images held at ×2 / ×4, those of such files reduced to ×1.
    diag::setContext("hires_mb", static_cast<int64_t>(b.hiresBytes >> 20));
    diag::setContext("hires_textures", static_cast<int64_t>(b.hires));
    diag::setContext("hires_reduced", static_cast<int64_t>(b.reduced));
    diag::setContext("hires_guard", static_cast<int64_t>(resources_.hiresGuarded() ? 1 : 0));
    diag::setContext("animations", static_cast<int64_t>(b.animations));
    diag::setContext("sounds", static_cast<int64_t>(audio_.cachedSounds()));
    diag::setContext("sound_mb", static_cast<int64_t>(audio_.cachedBytes() >> 20));
    diag::setContext("draw_calls", renderer_.drawCallsLastFrame());
    diag::setContext("fps", static_cast<int64_t>(fps_ + 0.5f));
    diag::setContext("top_textures", topTexturesText(b.biggest, 239));
    // 2.143.1: every holder of memory (docs/PERFORMANCE.md « Mémoire et chargements »): the images on the graphics card
    // outside the caches too (a screen's own previews), what screens draw into, the pixels decoded not sent yet, the
    // jobs of the decoders, the visible boxes kept, the fonts, the heap (used / held from the system), and what the
    // game registered (memory::addHolder: the online answers kept, a raid's worlds, the replays…).
    diag::setContext("images_mb", static_cast<int64_t>(Texture::liveBytes(Texture::Kind::Image) >> 20));
    diag::setContext("target_mb", static_cast<int64_t>(Texture::liveBytes(Texture::Kind::Target) >> 20));
    diag::setContext("decoded_mb", static_cast<int64_t>((b.decodedBytes + b.boxesBytes) >> 20));
    diag::setContext("decoding", std::to_string(b.queued) + "+" + std::to_string(b.decoding) + "+" + std::to_string(b.sending) + " pin=" +
                                     std::to_string(b.pinned) + " fonts=" + std::to_string(text_.openFonts()));
    // 2.145.2: what asks the system (the heap's summary, the process's memory, the display) every kSystemDiagEvery
    // calls only (about 5 s): measured each second, it cost a slow PC a frame of 25 to 90 ms each time (reports of
    // the 12/12, « Boucle : hors des phases » every second in coop and in raid). The first call measures everything.
    // 2.146.1 (docs/PERFORMANCE.md « Mesure de la mémoire »): measured by the probe's thread (SystemProbe.h), never by
    // this one (the heap's summary still cost a PC short of memory 10 to 56 ms every 5 s); each new measure published
    // once, a second after it was asked at most. The heap's summary only while « Surveillance des performances » is on.
    const bool system = diagCalls_++ % kSystemDiagEvery == 0;
    if (system) probe_.request(diag::monitoring());
    const SystemProbe::Result probed = probe_.latest();
    const bool fresh = probed.serial != probeSerial_;
    probeSerial_ = probed.serial;
    const sysinfo::Heap h = fresh ? probed.heap : sysinfo::Heap{};
    if (h.valid) diag::setContext("heap_mb", std::to_string(h.used >> 20) + " / " + std::to_string(h.committed >> 20));
    else if (fresh) diag::clearContext("heap_mb");  // not measured (the monitoring off): never a stale figure
    {
        // A holder gone (its screen left): its keys leave the context too, never a stale weight.
        static std::vector<const char*> published;  // main thread only
        std::vector<const char*> now;
        for (const memory::Held& held : memory::measureHolders()) {
            diag::setContext(held.key, static_cast<int64_t>(held.measure.bytes >> 20));
            now.push_back(held.key);
            if (held.countKey && held.measure.count >= 0) {
                diag::setContext(held.countKey, held.measure.count);
                now.push_back(held.countKey);
            }
        }
        for (const char* k : published)
            if (std::find_if(now.begin(), now.end(), [k](const char* n) { return std::strcmp(n, k) == 0; }) == now.end()) diag::clearContext(k);
        published = std::move(now);
    }
    // 2.143.1: what the screen is (a 4K panel at 200 %: the desktop's pixels, its scale, the window's pixels — what each
    // frame fills), the « window= » of the settings being what is drawn.
    if (system && window_ && !config_.headless) {
        const SDL_DisplayID d = SDL_GetDisplayForWindow(window_);
        const SDL_DisplayMode* mode = d ? SDL_GetDesktopDisplayMode(d) : nullptr;
        int pw = 0, ph = 0;
        SDL_GetWindowSizeInPixels(window_, &pw, &ph);
        char buf[96];
        std::snprintf(buf, sizeof buf, "desktop=%dx%d scale=%.2f window_px=%dx%d", mode ? mode->w : 0, mode ? mode->h : 0,
                      static_cast<double>(SDL_GetWindowDisplayScale(window_)), pw, ph);
        diag::setContext("screen", buf);
    }
    diag::setContext("settings", "fps_limit=" + std::to_string(fpsLimit_) + " fullscreen=" + (fullscreen_ ? "1" : "0") +
                                     " window=" + std::to_string(renderer_.width()) + "x" + std::to_string(renderer_.height()) +
                                     " lang=" + (i18n::language() == Language::English ? "en" : "fr"));
    const sysinfo::Memory m = fresh ? probed.memory : sysinfo::Memory{};
    if (m.valid) {
        diag::setContext("mem_working_mb", static_cast<int64_t>(m.workingSet >> 20));
        diag::setContext("mem_commit_mb", static_cast<int64_t>(m.commit >> 20));
        diag::setContext("mem_free_mb", static_cast<int64_t>(m.availPhys >> 20));
        // What the commit holds outside the heap and the images (the graphics driver's own, the code, the threads' stacks,
        // what other programs put in the game): the report's « non détaillée », never guessed.
        if (h.valid) {
            uint64_t known = h.committed;
            for (int k = 0; k < static_cast<int>(Texture::Kind::Count); ++k) known += Texture::liveBytes(static_cast<Texture::Kind>(k));
            diag::setContext("mem_other_mb", static_cast<int64_t>(m.commit > known ? (m.commit - known) >> 20 : 0));
        } else {
            diag::clearContext("mem_other_mb");
        }
        // 2.143.1: short of memory (a PC whose RAM is 85 % used, or with less than 1,5 Go free): images released sooner.
        lowMemory_ = (m.loadPercent >= 0 && m.loadPercent >= kLowMemoryLoad) || (m.availPhys > 0 && m.availPhys < kLowMemoryFree);
        // 2.237: « Activées » kept to Auto's budget meanwhile; until the PC has clearly more again (the images given back
        // free some of it: never back and forth).
        hiresShort_ = hiresShort_ ? (m.loadPercent >= 0 && m.loadPercent >= kLowMemoryLoad - 10) || (m.availPhys > 0 && m.availPhys < 2 * kLowMemoryFree)
                                  : lowMemory_;
        resources_.setShortOfMemory(hiresShort_);
    }
    // The memory's history (each report shows it): every five minutes of the session.
    const uint64_t now = SDL_GetTicksNS();
    if (memoryNotedNs_ == 0) memoryNotedNs_ = now;
    if (now - memoryNotedNs_ >= 300'000'000'000ull) {
        memoryNotedNs_ = now;
        probe_.post([] { reports::noteMemory("périodique"); });  // 2.146.1: by the probe's thread
    }
}

std::string Application::topTexturesText(const std::vector<ResourceManager::Budget::Item>& biggest, size_t room) {
    // « sprites/enemies/titanus_p2.png 4096x1792 28 Mo, … »: the largest first, whole items only (a slot of the context
    // holds `room` characters); the size in Mo rounded to the nearest.
    std::string top;
    for (const ResourceManager::Budget::Item& i : biggest) {
        const std::string item = i.name + " " + std::to_string(i.w) + "x" + std::to_string(i.h) + " " +
                                 std::to_string((i.bytes() + (1u << 19)) >> 20) + " Mo";
        if (top.size() + item.size() + 2 > room) break;
        top += (top.empty() ? "" : ", ") + item;
    }
    return top;
}

void Application::paceFrame() {
    // A minimised window draws nothing anyone sees: kFpsBackground at most (never a core spent on it).
    int want = fpsLimit_ > 0 ? fpsLimit_ : 0;
    const bool minimised = window_ && (SDL_GetWindowFlags(window_) & SDL_WINDOW_MINIMIZED);
    if (minimised) want = want > 0 ? std::min(want, kFpsBackground) : kFpsBackground;
    // 2.236.1: those frames, slowed on purpose, kept out of the measurements (a report read « 32 images/s » for a window
    // left minimised ten minutes on the notifications).
    if (perf::onMainThread()) perf::monitor().setHidden(minimised, perf::nowNs());
    if (want != pacer_.limit()) pacer_.setLimit(want);
    if (!pacer_.active()) return;
    const FramePacer::Wait w = pacer_.plan(SDL_GetTicksNS());
    if (w.untilNs == 0) return;
    perf::PhaseScope phase(perf::Phase::Wait);
    if (w.sleepNs > 0) SDL_DelayNS(w.sleepNs);
    // The last moment: the clock checked (sleeps are rounded up by the system), the core yielded meanwhile.
    while (SDL_GetTicksNS() < w.untilNs) SDL_DelayNS(0);
}

void Application::setFrameRateLimit(int limit) {
    limit = limit == kFpsVSync ? kFpsVSync : (limit > 0 ? limit : kFpsUnlimited);
    fpsLimit_ = limit;
    if (!config_.headless && renderer_.sdl()) renderer_.setVSync(limit == kFpsVSync);
    pacer_.setLimit(config_.headless ? 0 : (limit > 0 ? limit : 0));
}

void Application::renderFrame(float alpha) {
    std::optional<perf::PhaseScope> phase(std::in_place, perf::Phase::Render);
    renderer_.beginFrame({8, 10, 22, 255});
    // Render from the deepest non-covered scene up.
    size_t first = scenes_.empty() ? 0 : scenes_.size() - 1;
    while (first > 0 && scenes_[first]->isOverlay()) --first;
    for (size_t i = first; i < scenes_.size(); ++i) {
        if (onSceneRender) onSceneRender(i + 1 != scenes_.size());
        scenes_[i]->render(i + 1 == scenes_.size() ? alpha : 1.0f);
    }
    if (onSceneRender) onSceneRender(false);

    if (debugOverlay && !scenes_.empty()) scenes_.back()->renderDebug();
    if (onOverlay) onOverlay();

    if (fadeState_ != Fade::None) {
        float a = std::clamp(fadeState_ == Fade::Out ? fadeT_ / fadeDur_ : 1.0f - fadeT_ / fadeDur_, 0.0f, 1.0f);
        a = a * a * (3.0f - 2.0f * a);  // 2.159: eased
        const float w = static_cast<float>(renderer_.width()), h = static_cast<float>(renderer_.height());
        renderer_.fillRect({0, 0, w, h}, Color{4, 6, 14, 255}.withAlphaF(a));
        // 2.159: near full black, a light line opens across the middle (the jump to the next screen).
        if (const float k = std::max(0.0f, a - 0.55f) / 0.45f; k > 0.0f) {
            const float half = w * (0.08f + 0.42f * k), th = std::max(1.0f, h / 360.0f);
            const Color c{120, 240, 255, static_cast<uint8_t>(150.0f * k)};
            HudArt art(renderer_);  // the frame « bande » of ui/hud_parts.png: bright in its middle, nothing at its ends
            art.sprite("bande", Rect{w * 0.5f - half, h * 0.5f - th * 0.5f, 2.0f * half, th}, c);
            renderer_.drawGlow({w * 0.5f, h * 0.5f}, h * 0.06f * k, c.withAlphaF(0.35f * k));
        }
    }

    for (auto it = scheduledScreenshots.begin(); it != scheduledScreenshots.end();) {
        if (static_cast<uint64_t>(it->first) == frame_) {
            saveScreenshot(it->second);
            it = scheduledScreenshots.erase(it);
        } else {
            ++it;
        }
    }
    if (!screenshotPath_.empty()) {
        saveScreenshot(screenshotPath_);
        screenshotPath_.clear();
    }
    text_.endFrame();
    {
        // 2.145 (docs/PERFORMANCE.md « « Rendu » en détail »): the frame's queued drawing handed to the graphics driver
        // here (SDL_FlushRenderer), so that « Affichage à l'écran » is only the wait for the graphics card and the screen.
        PERF_SCOPE(perf::kRenderSubmit);
        if (renderer_.sdl()) renderer_.flush();
    }
    phase.emplace(perf::Phase::Present);
    renderer_.present();
}

void Application::saveScreenshot(const std::string& path) {
    SDL_Surface* s = SDL_RenderReadPixels(renderer_.sdl(), nullptr);
    if (!s) {
        Log::error("Screenshot failed: {}", SDL_GetError());
        return;
    }
    if (IMG_SavePNG(s, path.c_str()))
        Log::info("Screenshot saved: {}", path);
    else
        Log::error("Cannot save screenshot {}: {}", path, SDL_GetError());
    SDL_DestroySurface(s);
}

void Application::setFullscreen(bool on) {
    fullscreen_ = on;
    // Borderless fullscreen on the desktop resolution (F11): never an exclusive video mode,
    // so no flicker, no resolution change and alt-tab stays instant.
    if (on) SDL_SetWindowFullscreenMode(window_, nullptr);
    SDL_SetWindowFullscreen(window_, on);
}

void Application::updateCursor() {
    // The pointer is hidden while a level is being played (the scene on top says so) and comes
    // back with any menu (pause, results...). Display only: never part of the simulation.
    const Scene* top = topScene();
    const bool hide = !config_.headless && top && top->hidesCursor();
    if (hide == cursorHidden_) return;
    cursorHidden_ = hide;
    if (hide) SDL_HideCursor(); else SDL_ShowCursor();
}

void Application::setVSync(bool on) { setFrameRateLimit(on ? kFpsVSync : kFpsUnlimited); }

void Application::setWindowSize(int w, int h) {
    if (!fullscreen_) {
        SDL_SetWindowSize(window_, w, h);
        SDL_SetWindowPosition(window_, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
}

}  // namespace cosmic
