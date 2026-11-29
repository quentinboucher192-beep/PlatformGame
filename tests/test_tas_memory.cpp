// 2.104 (docs/TAS.md « Configurations mémorisées », « Une configuration améliorée »): the memory of
// the TAS as the game reads it (the place, the run and the frames where a configuration was learned,
// the runs that use it, its improvements), the runs « améliorable », the advice of a configuration
// (« On peut aller plus vite ici », « Oublier… », an improvement applied), and ADMINISTRATION › TAS ›
// IA › « Configurations mémorisées » fitted at 1280 x 720 and 1920 x 1080, in French and in English,
// with the real replay of a run played in it.

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "game/GameServices.h"
#include "game/ghost/GhostStore.h"
#include "game/tas/TasAdvice.h"
#include "game/tas/TasFile.h"
#include "game/tas/TasMemoryFile.h"
#include "game/tas/TasProgress.h"
#include "game/tas/TasTraining.h"
#include "tests/TestFramework.h"
#include "tools/tas/Advice.h"
#include "tools/tas/Memory.h"
#include "tools/tas/Output.h"
#include "ui/screens/AdminTas.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

bool overlaps(const Rect& a, const Rect& b) {
    const float m = 0.5f;
    return a.x + m < b.right() && b.x + m < a.right() && a.y + m < b.bottom() && b.y + m < a.bottom();
}

/// A run of `n` frames: right held, a jump held `hold` frames at `at`.
std::vector<InputFrame> runOf(int n, int at, int hold) {
    std::vector<InputFrame> out(static_cast<size_t>(n));
    uint32_t prev = 0;
    for (int f = 0; f < n; ++f) {
        InputFrame& x = out[static_cast<size_t>(f)];
        x.held = 1u << static_cast<int>(Action::MoveRight);
        if (f >= at && f < at + hold) x.held |= 1u << static_cast<int>(Action::Jump);
        x.pressed = x.held & ~prev;
        x.released = prev & ~x.held;
        prev = x.held;
    }
    return out;
}

}  // namespace

TEST_CASE("tas memory: the game reads the tool's memory (place, run, frames, usages), an improvement makes its runs améliorable") {
    const fs::path dir = Paths::userDir() / "tas_memory_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const fs::path file = dir / "memory.json";
    const std::vector<InputFrame> run = runOf(4000, 2023, 13);

    tas::TrajectoryMemory mem(file);
    tas::Configuration c;
    c.key = 0x1d5373da1fe8b00aull, c.dir = 1, c.speed = 425, c.grounded = true, c.airJumps = 1, c.energy = 125, c.gap = 240, c.rise = 32, c.riseAt = 144;
    tas::Maneuver m;
    m.pressAt = 23, m.hold = 13;
    tas::TrajectoryMemory::Learned learned;
    learned.category = RunCategory::AnyPercent;
    learned.runHash = tasInputsHash(run, run.size());
    learned.frame = 2000, learned.joinAt = 2420;
    learned.frames.assign(run.begin() + 2000, run.begin() + 2041);
    const Vec2 place{3829.0f, 640.0f};
    mem.remember(c, m, 379, "sylvanox_01", &place, 24.1f, "", &learned);
    TasMemoryUsage u;
    u.level = "sylvanox_01", u.category = RunCategory::AnyPercent, u.frame = 2000, u.end = 2041, u.hash = tasInputsHash(run, 2041), u.lead = 379;
    mem.usedIn(c.key, u);
    mem.usedIn(c.key, u);  // the same place of the same run: once

    auto read = [&] {
        const auto text = FileUtil::readText(file);
        return text ? tasMemoryParse(*text) : std::vector<TasMemoryRecord>{};
    };
    auto recs = read();
    CHECK(recs.size() == 1);
    if (recs.size() == 1) {
        const TasMemoryRecord& e = recs[0];
        CHECK(e.number == 1 && e.key == c.key && e.level == "sylvanox_01" && e.leadFrames == 379 && e.speed == 425 && e.gap == 240 && e.rise == 32);
        CHECK(e.placed && std::abs(e.x - 3829.0f) < 0.5f && std::abs(e.clock - 24.1f) < 0.01f);
        CHECK(e.hasReplay() && e.runHash == learned.runHash && e.frame == 2000 && e.joinAt == 2420 && e.frames.size() == 41);
        bool same = e.frames.size() == learned.frames.size();
        for (size_t i = 0; same && i < e.frames.size(); ++i) same = e.frames[i].held == learned.frames[i].held;
        CHECK(same);
        CHECK(e.maneuver.pressAt == 23 && e.maneuver.hold == 13 && tasConfigName(e.maneuver) == "Saut");
        CHECK(tasConfigSituation(e) == "au sol · élan 425 px/s · trou de 240 px · marche de 32 px à 144 px · 1 saut en l'air");
        CHECK(e.usages.size() == 1 && e.improvable().empty() && e.learnedAt > 0);
    }
    // Improved (a larger lead): its maneuver replaced, the run that used the older one « améliorable ».
    tas::Maneuver better = m;
    better.pressAt = 20;
    mem.remember(c, better, 400, "sylvanox_01", &place, 24.1f, "", &learned);
    recs = read();
    CHECK(recs.size() == 1 && recs[0].leadFrames == 400 && recs[0].improvedFrom == 379 && recs[0].maneuver.pressAt == 20 && recs[0].improvable().size() == 1);
    const auto imp = tasadmin::improvableIn(recs, "sylvanox_01", RunCategory::AnyPercent, {run});
    CHECK(imp.size() == 1 && imp[0].number == 1 && imp[0].frame == 2000 && imp[0].gainMs == 21 * 1000 / 120);
    CHECK(tasadmin::improvableIn(recs, "sylvanox_01", RunCategory::AnyPercent, {runOf(4000, 2024, 13)}).empty());  // another run: not this one
    CHECK(tasadmin::improvableIn(recs, "sylvanox_01", RunCategory::NoDamage, {run}).empty());
    CHECK(tasadmin::improvableText(imp) ==
          "La configuration n°1 a été améliorée (+0,175 s) : cette course peut aller plus vite. Relancez l'entraînement pour la mettre à jour.");
    // The next training applied it (or found it gives nothing there): the alarm off.
    mem.resolve(c.key, "sylvanox_01", RunCategory::AnyPercent, 2000, "nothing");
    recs = read();
    CHECK(recs.size() == 1 && recs[0].improvable().empty() && recs[0].usages.size() == 1 && recs[0].usages[0].resolved == "nothing");
    // « Oublier… »
    CHECK(mem.forget(c.key) && !mem.forget(c.key));
    CHECK(read().empty());

    // An entry written before 2.104 still loads: no place, no replay, no usage.
    const std::string old = R"({"format":"cosmic.tas.memory","version":1,"entries":[{"key":"00000000000000ff","dir":1,"speed":150,"grounded":false,"airJumps":0,)"
                            R"("energy":0,"powers":"","rise":0,"riseAt":0,"gap":112,"maneuver":{"dir":1,"pressAt":0,"hold":30000},"leadFrames":20,"uses":3,"gainMs":40,"level":"sylvanox_01"}]})";
    const auto olds = tasMemoryParse(old);
    CHECK(olds.size() == 1 && !olds[0].hasReplay() && !olds[0].placed && olds[0].usages.empty() && olds[0].uses == 3 && olds[0].maneuver.hold == 0);
    CHECK(tasConfigSituation(olds[0]) == "en l'air · élan 150 px/s · trou de 112 px · plus de saut en l'air");

    // The frames, the splice of a maneuver into a run (its presses recomputed at the seams).
    const std::vector<InputFrame> fr = runOf(30, 5, 10);
    CHECK(tasFramesFrom(tasFramesText(fr)) == fr);
    CHECK(tasFramesFrom("zz").empty());
    const std::vector<InputFrame> base = runOf(20, 100, 1), jump = runOf(4, 0, 4);
    const auto sp = tasSpliceFrames(base, 5, jump, 12);
    CHECK(sp.size() == 5 + 4 + 8);
    CHECK((sp[5].pressed & (1u << static_cast<int>(Action::Jump))) != 0 && (sp[9].released & (1u << static_cast<int>(Action::Jump))) != 0);

    // The comments of this computer.
    TasMemoryComments cm = {{c.key, {{"le 2e appui pourrait partir plus tôt", "2026-11-28T15:45:00Z"}}}};
    CHECK(tasMemoryCommentsParse(tasMemoryCommentsJson(cm).dump()) == cm);
    fs::remove_all(dir, ec);
}

TEST_CASE("tas memory: the advice of a configuration (search it again, forget it, apply its improvement)") {
    // « On peut aller plus vite ici »: a configuration's key, sent and read back; « apply » is the tool's own.
    TasAdvice a;
    a.id = 3, a.kind = TasAdvice::Kind::Config, a.config = 0x7f4abe4b979f88dcull, a.text = "le 2e appui plus tôt";
    const auto back = TasAdvice::fromJson(a.toJson());
    CHECK(back && back->kind == TasAdvice::Kind::Config && back->config == a.config && back->id == 3);
    Json j = a.toJson();
    j["kind"] = "apply";
    CHECK(!TasAdvice::fromJson(j));
    j["kind"] = "config";
    j.erase("config");
    CHECK(!TasAdvice::fromJson(j));  // a configuration's advice without its key: refused
    const auto chips = tasAdviceChips(a, {}, "", {});
    CHECK(chips.size() == 3 && chips[0].label == "Re-chercher cette configuration plus largement" && chips[2].kind == TasAdviceChip::Kind::Budget);

    // Searched more widely: holds ±50 %, presses earlier and later, a slide before, the powers.
    tas::Maneuver m;
    m.pressAt = 23, m.hold = 14, m.gap = 32, m.hold2 = 4;
    const auto vs = tas::configVariations(m, 1, {{static_cast<int8_t>(Action::Dash), "dash"}}, 40);
    CHECK(vs.size() > 50);
    bool shorter = false, longer = false, earlier = false, later = false, slide = false, power = false;
    for (const tas::Maneuver& v : vs) {
        shorter = shorter || (v.hold > 0 && v.hold <= 8 && v.pressAt == 23);
        longer = longer || (v.hold >= 20 && v.hold < tas::Maneuver::kHeld);
        earlier = earlier || (v.pressAt >= 0 && v.pressAt < 23);
        later = later || v.pressAt > 23;
        slide = slide || v.slideAt >= 0;
        power = power || v.key >= 0;
    }
    CHECK(shorter && longer && earlier && later && slide && power);

    // The board: « Oublier… » reaches the memory at once; an improvement applied first, said when done.
    tas::AdviceBoard board;
    uint64_t forgotten = 0;
    std::vector<std::pair<TasAdvice::Kind, std::string>> done;
    std::vector<std::string> thoughts;
    board.forget = [&](uint64_t k) { forgotten = k; };
    board.onDone = [&](const TasAdvice& x, const TasAdviceState& st) { done.push_back({x.kind, st.why}); };
    board.think = [&](const tas::Thought& t) { thoughts.push_back(t.code); };
    TasAdvice f;
    f.id = 1, f.kind = TasAdvice::Kind::Forget, f.config = 0xabcull;
    board.add(f);
    CHECK(forgotten == 0xabcull && !board.wantsCore());
    board.add(a);
    const int id = board.addApply(0x55ull, 2000, 17, 175);
    CHECK(board.wantsCore() && board.current() && board.current()->kind == TasAdvice::Kind::Apply && board.current()->startFrame == 2000);
    CHECK(std::find(thoughts.begin(), thoughts.end(), "improve_apply") != thoughts.end());
    board.finish(id);
    CHECK(done.size() == 1 && done[0].first == TasAdvice::Kind::Apply);
    CHECK(board.current() && board.current()->kind == TasAdvice::Kind::Config);  // then the administrator's
    const TasThought said{0, "decide", "improve_apply", {17, 0.175, 2000}, {}};
    CHECK(tasThoughtText(said).find("n°17") != std::string::npos);
}

namespace {

struct MemRig {
    Application app;
    std::unique_ptr<GameServices> g;
    MemRig() {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = 1280;
        cfg.height = 720;
        cfg.vsync = false;
        app.init(cfg);
        app.headlessDt = 1.0f / 30.0f;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        app.onSceneRender = [this](bool covered) { g->ui.sceneInput = !covered; };
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->progression.asterionFilmSeen = true;
        app.pushScene(makeMainMenu(*g));
        app.runFrames(3);
    }
    ~MemRig() {
        app.shutdown();
        app.onSceneRender = nullptr;
    }
};

}  // namespace

TEST_CASE("tas memory: ADMINISTRATION > TAS > IA > Configurations mémorisées fits at 1280 x 720 and 1920 x 1080, in French and in English, its replay played") {
    // The shipped run as the run a configuration was learned on: kept where the tool keeps them.
    const fs::path shipped = Paths::fromUtf8("tests/data/tas_old/sylvanox_01/ANY_PERCENT.cprz");  // (the 1:23.900 run these numbers are of)
    std::string why;
    auto rep = GhostStore::loadReplay(shipped, &why);
    if (!rep || !rep->exact()) return;
    const std::vector<InputFrame>& best = rep->inputs;
    const uint64_t runHash = tasInputsHash(best, best.size());
    const fs::path memFile = TasTraining::memoryFile();
    std::error_code ec;
    fs::create_directories(tasMemoryRunFile(memFile, runHash).parent_path(), ec);
    fs::copy_file(shipped, tasMemoryRunFile(memFile, runHash), fs::copy_options::overwrite_existing, ec);
    CHECK(!ec);

    std::vector<TasMemoryRecord> mem;
    auto entry = [&](uint64_t key, int lead, int uses, int64_t gain, const char* level) {
        TasMemoryRecord e;
        e.number = static_cast<int>(mem.size()) + 1;
        e.key = key, e.leadFrames = lead, e.uses = uses, e.gainMs = gain, e.level = level;
        e.speed = 150, e.grounded = false, e.gap = 240, e.rise = 144, e.riseAt = 0, e.airJumps = 0, e.energy = 125;
        e.maneuver.slideAt = 23, e.maneuver.pressAt = 34, e.maneuver.hold = 2, e.maneuver.gap = 32, e.maneuver.hold2 = 4;
        e.placed = true, e.x = 4699, e.y = 700, e.clock = 28.0f;
        e.learnedAt = 1795000000 + key;
        return e;
    };
    for (int i = 0; i < 12; ++i) mem.push_back(entry(0x1000 + static_cast<uint64_t>(i), 40 + i * 31, i % 4, i * 25, i < 9 ? "sylvanox_01" : "glacior_02"));
    // The one shown: learned on the shipped run at 7.5 s (its own frames played there), with a usage improved since.
    TasMemoryRecord& shown = mem[5];
    shown.maneuver = TasManeuver{};
    shown.maneuver.pressAt = 23, shown.maneuver.hold = 13;
    shown.category = RunCategory::AnyPercent, shown.runHash = runHash, shown.frame = 900, shown.joinAt = 960;
    shown.frames.assign(best.begin() + 900, best.begin() + 960);
    shown.improvedFrom = 300;
    shown.path = {{4699, 700}, {4716, 676}, {4738, 662}, {4760, 664}, {4781, 680}, {4800, 700}};  // (its way, as the tool records it)
    TasMemoryUsage u;
    u.level = "sylvanox_01", u.frame = 900, u.end = 960, u.hash = tasInputsHash(best, 960), u.lead = 300;
    shown.usages.push_back(u);
    const uint64_t shownKey = shown.key;
    const uint64_t oldKey = mem[2].key;  // learned before 2.104: no replay
    // A comment of this computer on it.
    {
        TasMemoryComments cm = {{shownKey, {{"le 2e appui pourrait partir plus tôt, la glissade sert-elle vraiment ?", "2026-11-28T15:45:00Z"}}}};
        FileUtil::writeTextAtomic(Paths::userDir() / "tas" / "memory_comments.json", tasMemoryCommentsJson(cm).dump(1));
    }
    // A training under way said to search another one more widely (« plus vite ? »).
    TasProgress p;
    p.levelId = "sylvanox_01";
    p.director = true;
    p.threads = 3;
    p.advice = {{1, "testing", "config", 900, 1620, 2, 0, 0, 0, "", "", 60000}};
    TasAdvice a;
    a.id = 1, a.kind = TasAdvice::Kind::Config, a.config = mem[7].key;

    MemRig r;
    GameServices& g = *r.g;
    AdminTas page(g, [](const std::string&, bool) {}, [](const ApiResult&) { return false; });
    tasadmin::Local l;
    l.levelId = "sylvanox_01";
    l.levelName = "Les Ruines Suspendues";
    l.category = RunCategory::AnyPercent;
    l.hash = rep->levelHash;  // the version of the level the replay was recorded on (the one installed)
    l.shippedMs = 83900;
    page.setLocal({l});
    page.setPreviewMemory(mem);
    page.setPreviewProgress(p);
    page.setPreviewAdvice({a});
    page.setImprovable(TasPair{"sylvanox_01", RunCategory::AnyPercent}.key(), {{shownKey, shown.number, 900, 175}});
    page.select("sylvanox_01", RunCategory::AnyPercent);
    for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}})
        for (Language lang : {Language::French, Language::English})
            for (int pass = 0; pass < 4; ++pass) {
                // 0: the configuration with its replay; 1: one learned before its run was kept (its map); 2: « Pensées et
                // essayeurs »; 3 (2.106): the configuration on the real map (its way on it).
                r.app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                r.app.renderer().refreshOutputSize();
                i18n::setLanguage(lang);
                UIContext& ui = g.ui;
                r.app.runFrames(1);
                r.app.renderer().refreshOutputSize();
                const float W = std::min(ui.screenW() - ui.s(96), ui.s(1760)), x0 = (ui.screenW() - W) * 0.5f;
                const float bodyY = ui.s(36) + ui.s(52) + ui.s(22) + ui.s(52) + ui.s(16);
                const Rect body{x0, bodyY, W, ui.screenH() - bodyY - ui.s(64)};
                const Rect inner{body.x + ui.s(22), body.y + ui.s(18), body.w - ui.s(44), body.h - ui.s(36)};
                ui.begin(r.app, 1.0f / 60.0f);
                page.draw(inner);
                ui.end();
                CHECK(page.lastLayout().mindTab >= 2);
                page.setCurveTab(page.lastLayout().mindTab);
                page.setMindSub(pass == 2 ? 0 : 1);
                page.selectMemory(pass == 1 ? oldKey : shownKey);
                page.setMemMode(pass == 0 ? 1 : 0);
                // The replay read on its thread, the level loaded, the clip's start reached (simulated a little each frame).
                int startFrame = -1;
                for (int f = 0; f < 900; ++f) {
                    r.app.runFrames(1);
                    ui.begin(r.app, 1.0f / 60.0f);
                    page.draw(inner);
                    page.drawTooltip();
                    ui.end();
                    if (pass == 3 && f >= 3 && page.lastLayout().configMapShown) break;
                    if (pass != 0 && pass != 3 && f >= 3) break;
                    if (pass == 0 && page.clipReady()) {
                        if (startFrame < 0) startFrame = page.clipFrame();
                        else if (page.clipFrame() != startFrame && f >= 3) break;
                    }
                    SDL_Delay(2);
                }
                if (pass == 0) CHECK(page.clipReady() && page.clipFrame() != startFrame);  // played
                r.app.runFrames(1);
                ui.begin(r.app, 1.0f / 60.0f);
                if (lang == Language::English) i18n::startAudit();
                page.draw(inner);
                page.drawTooltip();
                ui.end();
                const AdminTasLayout& L = page.lastLayout();
                const char* where = lang == Language::French ? "fr" : "en";
                if (lang == Language::English) {
                    for (const auto& fnd : i18n::auditFindings()) {
                        std::printf("  [en %.0f passe %d] %s : « %s » (%s)\n", size.x, pass, fnd.reason.c_str(), fnd.text.c_str(), fnd.part.c_str());
                        CHECK(false);
                    }
                    i18n::stopAudit();
                }
                CHECK(L.fullPage && L.rowsDrawn == 1 && L.mindSubTabs.size() == 2u && L.mindSub == (pass == 2 ? 0 : 1));
                CHECK(L.improvableMarks >= (pass == 2 ? 2 : 3));  // the pair's row, the header (and the configuration's row)
                for (const Rect& t : L.mindSubTabs) CHECK(L.detail.containsRect(t));
                if (pass != 2) {
                    CHECK(L.detail.containsRect(L.memList) && L.detail.containsRect(L.memDetail) && L.memList.right() <= L.memDetail.x);
                    CHECK(L.memDetail.containsRect(L.clip) && L.memDetail.containsRect(L.inputs) && L.clip.bottom() <= L.clipControls.y && L.clipControls.bottom() <= L.inputs.y);
                    CHECK(L.memDetail.containsRect(L.memModes) && L.memModes.bottom() <= L.clip.y);
                    CHECK(L.memoryRows >= 5 && L.thumbs + L.configMaps >= 5 && L.inputRows == 4 && L.facts.h > ui.s(100));
                    CHECK(L.clipShown == (pass == 0));
                    if (pass == 3) CHECK(L.configMapShown);  // the real level around its place, its way on it
                    if (pass == 0) CHECK(L.commentsDrawn == 1);
                }
                // Every text inside the page, fitted to its box, none over another nor under a button.
                for (size_t i = 0; i < L.texts.size(); ++i) {
                    const auto& tx = L.texts[i];
                    CHECK(tx.r.x >= inner.x - 0.5f && tx.r.right() <= inner.right() + 0.5f && tx.r.y >= inner.y - 0.5f && tx.r.bottom() <= inner.bottom() + 0.5f);
                    i18n::Verbatim v(tx.verbatim);
                    const float w = ui.text().measure(tx.text, tx.face, ui.s(tx.size)).x;
                    if (w > tx.r.w + 0.5f) std::printf("  [%s %.0f passe %d] « %s » : %.1f > %.1f\n", where, size.x, pass, tx.text.c_str(), w, tx.r.w);
                    CHECK(w <= tx.r.w + 0.5f);
                    if (ui.s(tx.size) > tx.r.h + 0.5f) std::printf("  [%s %.0f passe %d] « %s » trop haut : %.1f > %.1f\n", where, size.x, pass, tx.text.c_str(), ui.s(tx.size), tx.r.h);
                    CHECK(ui.s(tx.size) <= tx.r.h + 0.5f);
                    for (size_t j = i + 1; j < L.texts.size(); ++j)
                        if (overlaps(tx.r, L.texts[j].r)) {
                            std::printf("  [%s %.0f passe %d] « %s » sur « %s »\n", where, size.x, pass, tx.text.c_str(), L.texts[j].text.c_str());
                            CHECK(false);
                        }
                    for (const Rect& b : L.buttons)
                        if (overlaps(tx.r, b)) {
                            std::printf("  [%s %.0f passe %d] « %s » sous un bouton\n", where, size.x, pass, tx.text.c_str());
                            CHECK(false);
                        }
                }
                for (size_t i = 0; i < L.buttons.size(); ++i) {
                    const Rect& b = L.buttons[i];
                    CHECK(b.x >= inner.x - 0.5f && b.right() <= inner.right() + 0.5f && b.bottom() <= inner.bottom() + 0.5f);
                    for (size_t j = i + 1; j < L.buttons.size(); ++j)
                        if (overlaps(b, L.buttons[j])) {
                            std::printf("  [%s %.0f passe %d] boutons %zu et %zu l'un sur l'autre\n", where, size.x, pass, i, j);
                            CHECK(false);
                        }
                }
                if (const char* shots = std::getenv("COSMIC_TAS_MAP_SHOTS"); shots)
                    if (SDL_Surface* s = SDL_RenderReadPixels(r.app.renderer().sdl(), nullptr)) {
                        IMG_SavePNG(s, (std::string(shots) + "/mem_" + where + "_" + std::to_string(static_cast<int>(size.x)) + "_" + std::to_string(pass) + ".png").c_str());
                        SDL_DestroySurface(s);
                    }
            }
    i18n::setLanguage(Language::French);
    page.select("sylvanox_01", RunCategory::AnyPercent);
    fs::remove_all(tasMemoryRunFile(memFile, runHash).parent_path(), ec);
    fs::remove(Paths::userDir() / "tas" / "memory_comments.json", ec);
}
