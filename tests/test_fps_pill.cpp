// « Afficher les FPS » (Paramètres › Graphismes, docs/PERFORMANCE.md « Le compteur d'images »): the pill of the frames
// per second, of the time of a frame and of the « 1 % bas » in every scene where a run is played or watched — alone,
// the tutorial, a section's training, a boss's training, a challenge, a team on one PC and online, a raid, a replay —
// at 1280 × 720 and 1920 × 1080, in French and in English: drawn, inside the screen, its texts inside it, no other
// text of the frame under it or over it. Display only: the setting changes nothing of a run.

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Perf.h"
#include "engine/rendering/Text.h"
#include "game/GameServices.h"
#include "game/coop/CoopLink.h"
#include "game/gameplay/BossTraining.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/DailyChallenges.h"
#include "game/online/LevelFingerprint.h"
#include "game/online/Replay.h"
#include "saves/Settings.h"
#include "tests/TestFramework.h"
#include "ui/screens/CoopGameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/FpsPill.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

/// A headless game at `w` x `h` in `lang`, « Afficher les FPS » on, the texts of each frame recorded.
struct Rig {
    struct Drawn {
        std::string text;
        Rect box, clip;
        uint64_t frame = 0;
    };
    Application app;
    std::unique_ptr<GameServices> g;
    std::vector<Drawn> drawn;
    uint64_t frameNo = 0;
    Rig(int w, int h, Language lang) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = w;
        cfg.height = h;
        cfg.vsync = false;
        app.init(cfg);
        app.headlessDt = 1.0f / 30.0f;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        app.onSceneRender = [this](bool covered) { g->ui.sceneInput = !covered; };
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->progression.asterionFilmSeen = true;
        g->settings.language = i18n::code(lang);
        g->settings.graphics.showFps = true;
        g->applySettings();
        app.text().setListener([this](std::string_view s, const Rect& box, const Rect& clip) {
            if (drawn.size() > 20000) drawn.erase(drawn.begin(), drawn.begin() + 10000);
            drawn.push_back({std::string(s), box, clip, frameNo});
        });
    }
    ~Rig() {
        app.text().setListener(nullptr);
        g->settings.graphics.showFps = false;
        g->online.shutdown();
        app.shutdown();
        app.onSceneRender = nullptr;
        i18n::setLanguage(Language::French);
    }
};

bool overlaps(const Rect& a, const Rect& b) {
    return a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f;
}
bool inside(const Rect& in, const Rect& out) {
    return in.x >= out.x - 0.5f && in.y >= out.y - 0.5f && in.right() <= out.right() + 0.5f && in.bottom() <= out.bottom() + 0.5f;
}

/// The part of `box` its clip lets show (empty: none).
Rect visible(const Rect& box, const Rect& clip) {
    if (clip.w <= 0.0f || clip.h <= 0.0f) return box;
    const float x0 = std::max(box.x, clip.x), y0 = std::max(box.y, clip.y);
    const float x1 = std::min(box.right(), clip.right()), y1 = std::min(box.bottom(), clip.bottom());
    if (x1 <= x0 || y1 <= y0) return {};
    return {x0, y0, x1 - x0, y1 - y0};
}

/// A few seconds of Sylvanox 1 played by hand (to the right, a jump now and then), as a replay.
std::optional<ReplayData> shortReplay(GameServices& g) {
    auto level = g.content.loadLevel("sylvanox_01");
    if (!level) return std::nullopt;
    WorldServices s{g.app.resources(), g.app.audio(), g.content, nullptr, 0.0f, 0.0f};
    GameWorld w(s, WorldMode::Play);
    w.load(*level);
    w.seedGameplay(levelSeed(level->id));
    ReplayRecorder rec;
    rec.begin(level->id, fingerprintGameplay(g.content, *level), makeUuidV4(), w.gameplaySeed());
    for (int i = 0; i < 120 * 6; ++i) {
        PlayerInput in;
        in.move = {1.0f, 0.0f};
        in.held[static_cast<int>(Action::MoveRight)] = true;
        if (i % 90 < 20) in.held[static_cast<int>(Action::Jump)] = true;
        InputFrame f = InputFrame::fromPlayerInput(in);
        rec.recordInput(f);
        stepWorld(w, f, kSimDt);
        rec.tick(w);
    }
    rec.finish(w, w.timer().elapsed());
    return rec.take();
}

struct Case {
    const char* name;
    std::function<std::unique_ptr<Scene>(GameServices&)> make;
    int frames = 90;
};

std::vector<Case> cases() {
    std::vector<Case> out;
    out.push_back({"seul", [](GameServices& g) { return makeGameScene(g, "sylvanox_01"); }});
    out.push_back({"didacticiel", [](GameServices& g) { return makeTutorialRun(g); }});
    out.push_back({"segment", [](GameServices& g) -> std::unique_ptr<Scene> {
                       auto level = g.content.loadLevel("sylvanox_01");
                       if (!level) return nullptr;
                       PlayOptions o;
                       o.training = true;
                       float firstX = 1e9f;
                       for (const LevelObject& ob : level->objects) {
                           if (ob.type == "checkpoint" && ob.rect.x < firstX) {
                               firstX = ob.rect.x;
                               o.trainingEnd = ob.id;
                           }
                           if (ob.type == "player_start") o.spawn = ob.rect.bottomCenter();
                       }
                       return makeGameScene(g, "sylvanox_01", o);
                   }});
    out.push_back({"boss", [](GameServices& g) -> std::unique_ptr<Scene> {
                       auto level = g.content.loadLevel("sylvanox_01");
                       if (!level) return nullptr;
                       BossTrainingSetup s;
                       for (const LevelObject& ob : level->objects) {
                           if (ob.type == "enemy" && ob.propStr("enemy") == "thornwarden") s.bossObject = ob.id;
                           if (ob.type == "checkpoint" && ob.propStr("label") == "Sanctuaire") {
                               s.checkpointId = ob.id;
                               s.spawn = ob.rect.bottomCenter();
                           }
                       }
                       s.bossId = "thornwarden";
                       s.levelId = "sylvanox_01";
                       s.powers = {"dash", "shield"};
                       PlayOptions o;
                       o.bossTraining = s;
                       return makeGameScene(g, "sylvanox_01", o);
                   }});
    out.push_back({"défi", [](GameServices& g) -> std::unique_ptr<Scene> {
                       DailyChallenge c;
                       c.id = "daily-2026-12-10";
                       c.period = c.date = "2026-12-10";
                       c.level.source = "campaign";
                       c.level.levelId = "sylvanox_01";
                       c.level.title = "Sylvanox";
                       c.silverMs = 90000;
                       c.goldMs = 60000;
                       PlayOptions o;
                       o.challenge = PlayOptions::Challenge{c, true};
                       return makeGameScene(g, "sylvanox_01", o);
                   }});
    for (const CoopSetup::Mode mode : {CoopSetup::Mode::SamePc, CoopSetup::Mode::Online}) {
        out.push_back({mode == CoopSetup::Mode::SamePc ? "coop (même PC)" : "coop (en ligne)", [mode](GameServices& g) {
                           CoopSetup setup;
                           setup.mode = mode;
                           setup.levelId = "sylvanox_01";
                           setup.localSeat = mode == CoopSetup::Mode::SamePc ? -1 : 0;
                           for (int i = 0; i < 2; ++i) {
                               CoopSeat s;
                               s.name = i == 0 ? "Lyra" : "Kael";
                               s.device = i == 0 ? CoopSeat::Device::Keyboard : CoopSeat::Device::Remote;
                               s.color = coopColor(i);
                               setup.seats.push_back(s);
                           }
                           return makeCoopGame(g, setup, std::make_unique<LocalCoopLink>(2));
                       }});
    }
    out.push_back({"raid", [](GameServices& g) {
                       RaidTestSetup t;
                       t.branch = "bras_droit";
                       t.zone = 1;
                       t.players = 2;
                       t.capture = true;
                       return makeRaidTest(g, t);
                   },
                   60});
    out.push_back({"replay", [](GameServices& g) -> std::unique_ptr<Scene> {
                       auto r = shortReplay(g);
                       if (!r) return nullptr;
                       return makeLocalReplayViewer(g, std::move(*r), "Votre partie");
                   },
                   150});
    return out;
}

}  // namespace

TEST_CASE("FPS display: in every scene of a run, at 1280 x 720 and 1920 x 1080, in French and in English, over no text, its own inside it") {
    // The figures of now (the monitor's frames: 8 ms each, then measured as the game runs).
    perf::FrameHistory& h = perf::monitor().history();
    h.reset();
    for (int i = 1; i <= 200; ++i) h.push(i * 0.008, 8.0f);
    bool ok = true;  // every scene checked, each fault printed
    auto expect = [&](bool cond, const char* where, const char* what) {
        if (!cond) std::printf("  [%s] %s\n", where, what);
        ok = ok && cond;
    };
    for (const Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}})
        for (const Language lang : {Language::French, Language::English}) {
            Rig rig(static_cast<int>(size.x), static_cast<int>(size.y), lang);
            GameServices& g = *rig.g;
            const bool en = lang == Language::English;
            for (const Case& c : cases()) {
                char where[96];
                std::snprintf(where, sizeof where, "%s %.0f %s", c.name, size.x, en ? "en" : "fr");
                std::unique_ptr<Scene> scene = c.make(g);
                expect(scene != nullptr, where, "scène non créée");
                if (!scene) continue;
                const size_t base = rig.app.sceneCount();
                rig.app.pushScene(std::move(scene));
                // Loaded (a replay off the main thread), then played a moment: the figures are measured.
                rig.app.runFrames(c.frames);
                bool shown = false;
                Rect pill;
                std::vector<std::string> pillTexts;
                if (std::getenv("COSMIC_TEST_VERBOSE")) std::printf("  · %s\n", where), std::fflush(stdout);
                // Its level is read off the main thread: up to 30 s of real time.
                const auto t0 = std::chrono::steady_clock::now();
                for (int tries = 0; !shown && std::chrono::steady_clock::now() - t0 < std::chrono::seconds(30); ++tries) {
                    if (tries > 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
                    const uint64_t before = FpsPill::drawCount();
                    ++rig.frameNo;
                    rig.app.runFrames(1);
                    // The monitor ticks only on a declared main thread (the game's): a frame of 8 ms by hand.
                    h.push(h.nowS() + 0.008, 8.0f);
                    shown = FpsPill::drawCount() > before && FpsPill::lastDrawnTexts().size() == 5;  // the figures, « FPS », the time, « 1 % bas »
                    pill = FpsPill::lastDrawnRect();
                    pillTexts = FpsPill::lastDrawnTexts();
                }
                if (!shown) std::printf("  [%s] dessins %llu, textes %zu, case %.0f × %.0f\n", where, static_cast<unsigned long long>(FpsPill::drawCount()), pillTexts.size(), pill.w, pill.h);
                expect(shown, where, "le compteur n'est pas affiché");
                if (!shown) {
                    for (size_t k = rig.app.sceneCount(); k > base; --k) rig.app.popScene();
                    rig.app.runFrames(2);
                    continue;
                }
                // Inside the screen, a margin from its edges.
                expect(pill.x >= 4.0f && pill.y >= 4.0f && pill.right() <= size.x - 4.0f && pill.bottom() <= size.y - 4.0f, where, "hors de l'écran");
                // Its texts: in the language shown.
                bool low = false;
                for (const std::string& t : pillTexts) low = low || (t.rfind("1", 0) == 0 && t.find(en ? "low" : "bas") != std::string::npos);
                expect(low, where, "« 1 % bas » absent ou non traduit");
                // The texts of that frame: the pill's inside it, every other one off it.
                size_t own = 0;
                for (const Rig::Drawn& d : rig.drawn) {
                    if (d.frame != rig.frameNo) continue;
                    const Rect v = visible(d.box, d.clip);
                    if (v.w <= 0.0f || v.h <= 0.0f) continue;
                    const bool mine = inside(d.box, pill) && std::find(pillTexts.begin(), pillTexts.end(), d.text) != pillTexts.end();
                    if (mine) {
                        ++own;
                        continue;
                    }
                    if (overlaps(v, pill)) {
                        std::printf("  [%s] « %s » (%.0f, %.0f, %.0f × %.0f) sous le compteur (%.0f, %.0f, %.0f × %.0f)\n", where, d.text.c_str(), v.x, v.y, v.w,
                                    v.h, pill.x, pill.y, pill.w, pill.h);
                        ok = false;
                    }
                }
                if (own != pillTexts.size()) std::printf("  [%s] %zu textes du compteur sur %zu dedans\n", where, own, pillTexts.size());
                ok = ok && own == pillTexts.size();
                for (size_t k = rig.app.sceneCount(); k > base; --k) rig.app.popScene();
                rig.app.runFrames(2);
            }
            // Off: never drawn.
            g.settings.graphics.showFps = false;
            rig.app.pushScene(makeGameScene(g, "sylvanox_01"));
            rig.app.runFrames(40);
            const uint64_t before = FpsPill::drawCount();
            rig.app.runFrames(5);
            expect(FpsPill::drawCount() == before, "désactivé", "dessiné alors que le réglage est coupé");
            rig.app.popScene();
            rig.app.runFrames(2);
            g.settings.graphics.showFps = true;
        }
    h.reset();
    CHECK(ok);
}
