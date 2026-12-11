// Raid 2 « L'HORLOGER » (docs/HORLOGER.md §23 « Le Dôme, un mécanisme vivant »): the Dôme is drawn with textures and
// animations, never with plain shapes; every sheet, clip and picture it draws exists (the sheets are their generator's
// output); what it draws is the Dôme's state (the six guardians fallen only when they fell); its labels, its list and its
// card never overlap and stay inside their stage or their panel, in French and in English; its particles stay bounded.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "engine/animation/Animation.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "game/GameServices.h"
#include "game/raid/Horloger.h"
#include "tests/TestFramework.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/DomeArt.h"
#include "ui/screens/HorlogerDome.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;
using namespace cosmic::raid;

#ifdef _WIN32
#define COSMIC_DOME_NULL "NUL"
#else
#define COSMIC_DOME_NULL "/dev/null"
#endif

namespace {

std::string readSource(const std::string& rel) {
    std::ifstream in(Paths::installDir() / rel, std::ios::binary);
    if (!in) return {};
    std::ostringstream os;
    os << in.rdbuf();
    return os.str();
}

/// The text without its comments, its string literals emptied: only the code calls.
std::string codeOnly(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '/' && i + 1 < s.size() && s[i + 1] == '/') {
            while (i < s.size() && s[i] != '\n') ++i;
            out += '\n';
        } else if (s[i] == '/' && i + 1 < s.size() && s[i + 1] == '*') {
            i += 2;
            while (i + 1 < s.size() && !(s[i] == '*' && s[i + 1] == '/')) ++i;
            ++i;
        } else if (s[i] == '"') {
            out += '"';
            for (++i; i < s.size() && s[i] != '"'; ++i)
                if (s[i] == '\\') ++i;
            out += '"';
        } else {
            out += s[i];
        }
    }
    return out;
}

struct Rig {
    Application app;
    std::unique_ptr<GameServices> g;
    Rig() {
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
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->progression.asterionFilmSeen = true;
        app.pushScene(makeMainMenu(*g));
        app.runFrames(2);
    }
    ~Rig() { app.shutdown(); }
};

bool inside(const Rect& a, const Rect& b) { return a.x >= b.x - 0.5f && a.y >= b.y - 0.5f && a.right() <= b.right() + 0.5f && a.bottom() <= b.bottom() + 0.5f; }
bool overlaps(const Rect& a, const Rect& b) { return a.w > 0.0f && b.w > 0.0f && a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f; }

void resetLocal() {
    localMasks().clear();
    localRepairs().clear();
    localSixFallen() = false;
}

/// The Dôme's states the tests draw: fresh (sealed), on its way (repairs, a guardian awake, two fallen), the six fallen
/// (the route open, l'Innommé waiting), l'Innommé pushed back; and one world closed.
std::vector<DomeState> states(const Horloger& h) {
    std::vector<DomeState> out;
    DomeState d = localDome(h, {});
    d.local = true;
    out.push_back(d);
    DomeState mid = d;
    const int repairs[] = {100, 100, 100, 65, 30, 0};
    const BossState bosses[] = {BossState::Fallen, BossState::Fallen, BossState::Awake, BossState::Asleep, BossState::Asleep, BossState::Asleep};
    for (size_t k = 0; k < mid.worlds.size() && k < 6; ++k) {
        mid.worlds[k].repair = repairs[k];
        mid.worlds[k].boss = bosses[k];
        mid.worlds[k].bossHealth = bosses[k] == BossState::Awake ? 5300 : bosses[k] == BossState::Fallen ? 0 : 10000;
    }
    mid.fallen = 2;
    out.push_back(mid);
    DomeState six = d;
    for (DomeWorld& w : six.worlds) {
        w.repair = 100;
        w.boss = BossState::Fallen;
        w.bossHealth = 0;
    }
    six.fallen = static_cast<int>(six.worlds.size());
    six.finalOpen = true;
    six.innomme = InnommeState::Open;
    out.push_back(six);
    DomeState pushed = six;
    pushed.innomme = InnommeState::Pushed;
    pushed.innommeHealth = 0;
    out.push_back(pushed);
    DomeState closed = mid;
    if (closed.worlds.size() > 4) {
        closed.worlds[4].open = false;
        closed.worlds[4].reason = "prochaine version";
    }
    out.push_back(closed);
    return out;
}

}  // namespace

TEST_CASE("horloger Dôme art: no raw shape left where the Dôme is drawn (textures and soft lights only)") {
    const std::vector<std::string> shapes = {"fillRect(",          "drawRect(",       "drawLine(",       "drawRing(",        "drawArc(",
                                             "fillTriangle(",      "fillCircle(",     "drawCircle(",     "fillRoundedRect(", "drawRoundedRect(",
                                             "fillConvexPolygon(", "fillGradientV(",  "fillGradientH(",  "fillWorldRect(",   "drawWorldRect(",
                                             "drawWorldLine(",     "drawWorldCircle(", "fillWorldCircle(", "drawGeometry(",   "fillRoundedRectGradient("};
    for (const char* file : {"ui/screens/HorlogerDome.cpp", "ui/screens/DomeArt.cpp"}) {
        const std::string code = codeOnly(readSource(file));
        CHECK(!code.empty());
        for (const std::string& s : shapes) {
            if (code.find(s) != std::string::npos) std::printf("  %s : %s\n", file, s.c_str());
            CHECK(code.find(s) == std::string::npos);
        }
        // Not the menus' background either: the Dôme is its own night.
        CHECK(code.find("MenuBackground") == std::string::npos);
    }
}

TEST_CASE("horloger Dôme art: every sheet, clip and picture it draws exists, the sheets are their generator's output") {
    for (const auto& [sheet, clips] : domeart::clipsUsed()) {
        const std::optional<Json> j = FileUtil::loadJson(Paths::assetsDir() / "animations" / (sheet + ".json"));
        CHECK(j.has_value());
        if (!j) continue;
        const auto set = AnimationSet::fromJson(*j, "animations/" + sheet + ".json");
        CHECK(set != nullptr);
        CHECK(std::filesystem::exists(Paths::assetsDir() / set->texturePath));
        for (const std::string& c : clips) {
            if (!set->clip(c)) std::printf("  %s : clip « %s » absent\n", sheet.c_str(), c.c_str());
            CHECK(set->clip(c) != nullptr);
        }
    }
    for (const std::string& t : domeart::texturesUsed()) CHECK(std::filesystem::exists(Paths::assetsDir() / t));
    // Each world: its picture behind its glass, its guardian's own sheet (its idle clip, as its arena plays it).
    const Horloger* h = Horloger::builtin();
    CHECK(h != nullptr);
    if (!h) return;
    CHECK(h->worlds.size() == 6);
    std::set<std::string> kinds;
    for (const HorlogerWorld& w : h->worlds) {
        CHECK(std::filesystem::exists(Paths::assetsDir() / "stories" / "horloger" / ("monde_" + w.dir + ".png")));
        const std::optional<Json> j = FileUtil::loadJson(Paths::assetsDir() / "animations" / (w.bossEnemy + ".json"));
        CHECK(j.has_value());
        if (j) CHECK(AnimationSet::fromJson(*j, w.bossEnemy)->clip("idle") != nullptr);
        kinds.insert(domeart::particleOf(w.dir));
    }
    // Six laws of time, six kinds of particles (none of them the default).
    CHECK(kinds.size() == 6);
    CHECK(kinds.count("mote") == 0);
    // The gauge's and the rim's steps.
    const auto jauge = AnimationSet::fromJson(*FileUtil::loadJson(Paths::assetsDir() / "animations" / "horloger_dome_jauge.json"), "jauge");
    CHECK(jauge->clip("jauge")->frameCount() == 40);
    const auto jante = AnimationSet::fromJson(*FileUtil::loadJson(Paths::assetsDir() / "animations" / "horloger_dome_jante.json"), "jante");
    CHECK(jante->clip("jauge")->frameCount() == 24);
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_DOME_NULL " 2>&1") != 0) {
        std::printf("  (python3 + numpy + Pillow absents : vérification du générateur du Dôme sautée)\n");
        return;
    }
    CHECK(std::system("python3 tools/assetgen/characters/horloger_dome.py --check > " COSMIC_DOME_NULL " 2>&1") == 0);
}

TEST_CASE("horloger Dôme art: what it draws is the Dôme's state, the six guardians fallen only when they fell") {
    const Horloger* h = Horloger::builtin();
    CHECK(h != nullptr);
    if (!h) return;
    resetLocal();
    const std::vector<DomeState> s = states(*h);
    // Fresh: sealed, no step lit, every world open and asleep, its law still mad.
    {
        const domeart::CoreLook c = domeart::coreLookOf(s[0]);
        CHECK(!c.open);
        CHECK(c.fallen == 0 && c.lit == 0);
        CHECK(c.innomme == InnommeState::Sealed);
        for (const DomeWorld& w : s[0].worlds) {
            const domeart::WorldLook l = domeart::lookOf(w);
            CHECK(l.open && l.lawMad && l.repair == 0.0f && l.boss == BossState::Asleep);
            CHECK(domeart::worldSub(w) == "réparé à 0 %");
        }
        CHECK(domeart::coreSub(s[0]) == "scellée · 0 / 6 gardiens tombés");
        CHECK(horlogerdome::itemStatus(s[0], horlogerdome::coreIndex(s[0])) == "scellée · 0 / 6");
    }
    // On its way: two steps of fourteen per guardian fallen (rounded), each world's own words.
    {
        const domeart::CoreLook c = domeart::coreLookOf(s[1]);
        CHECK(!c.open);
        CHECK(c.lit == 5);  // 2 / 6 of 14
        CHECK(domeart::worldSub(s[1].worlds[0]) == "réparé · gardien tombé");
        CHECK(domeart::worldSub(s[1].worlds[2]) == "gardien éveillé · 53 %");
        CHECK(domeart::worldSub(s[1].worlds[3]) == "réparé à 65 %");
        CHECK(!domeart::lookOf(s[1].worlds[0]).lawMad);  // repaired: its law calmed
        CHECK(domeart::lookOf(s[1].worlds[3]).lawMad);
        CHECK(horlogerdome::itemStatus(s[1], 0) == "gardien tombé");
        CHECK(horlogerdome::itemStatus(s[1], 2) == "gardien éveillé");
        CHECK(horlogerdome::itemStatus(s[1], 4) == "réparé à 30 %");
        CHECK(domeart::coreSub(s[1]) == "scellée · 2 / 6 gardiens tombés");
    }
    // The six fell: the route open (every step lit), l'Innommé waiting; then pushed back.
    {
        const domeart::CoreLook c = domeart::coreLookOf(s[2]);
        CHECK(c.open && c.lit == domeart::kSteps && c.innomme == InnommeState::Open);
        CHECK(domeart::coreSub(s[2]) == "ouverte · l'Innommé attend");
        CHECK(horlogerdome::itemStatus(s[2], horlogerdome::coreIndex(s[2])) == "ouverte");
        CHECK(domeart::coreSub(s[3]) == "ouverte · l'Innommé repoussé");
        CHECK(horlogerdome::itemStatus(s[3], horlogerdome::coreIndex(s[3])) == "repoussé");
    }
    // Five fallen are not six: the route stays sealed (the server's count, never a guess).
    {
        DomeState five = s[2];
        five.worlds[5].boss = BossState::Asleep;
        five.fallen = 5;
        five.finalOpen = false;
        five.innomme = InnommeState::Sealed;
        const domeart::CoreLook c = domeart::coreLookOf(five);
        CHECK(!c.open && c.lit == 12);
        CHECK(domeart::coreSub(five) == "scellée · 5 / 6 gardiens tombés");
    }
    // A closed world: closed on its label and in the list.
    CHECK(domeart::worldSub(s[4].worlds[4]) == "fermé · prochaine étape");
    CHECK(horlogerdome::itemStatus(s[4], 4) == "fermé");
    CHECK(!domeart::lookOf(s[4].worlds[4]).open);
    // The local test: the administrators' six fallen open it for real in the test (its own state).
    markSixFallen(*h);
    CHECK(domeart::coreLookOf(localDome(*h, localMasks())).open);
    resetLocal();
    CHECK(!domeart::coreLookOf(localDome(*h, localMasks())).open);
    // The portals on the dial, each at its hour, inside the dial; their labels outside the portals' rings of the others.
    for (int hour : {2, 4, 6, 8, 10, 12}) {
        const Vec2 p = domeart::portalAt(hour);
        const float dx = p.x - domeart::kCentreX, dy = p.y - domeart::kCentreY;
        CHECK(std::abs(std::sqrt(dx * dx + dy * dy) - domeart::kPortalOrbit) < 0.5f);
        CHECK(std::sqrt(dx * dx + dy * dy) + domeart::kPortalRing < domeart::kDialR);
    }
}

TEST_CASE("horloger Dôme art: its labels, its list and its card never overlap, inside the stage and the panel, at 1280 x 720 and 1920 x 1080, in French and in English") {
    Rig rig;
    GameServices& g = *rig.g;
    const Horloger* h = Horloger::builtin();
    CHECK(h != nullptr);
    if (!h) return;
    resetLocal();
    const std::vector<DomeState> all = states(*h);
    for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}})
        for (Language lang : {Language::French, Language::English}) {
            rig.app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
            rig.app.renderer().refreshOutputSize();
            i18n::setLanguage(lang);
            rig.app.runFrames(1);
            UIContext& ui = g.ui;
            ui.begin(rig.app, 1.0f / 60.0f);
            const float W = ui.screenW(), H = ui.screenH();
            const Rect screen{0, 0, W, H};
            for (const DomeState& d : all)
                for (int sel = 0; sel <= horlogerdome::coreIndex(d); ++sel) {
                    const horlogerdome::Layout l = horlogerdome::layout(ui, d, sel, W, H);
                    const float k = l.unit;
                    // The stage: inside the screen, beside the panel, under the title and its note, over the keys.
                    CHECK(inside(l.stage, screen));
                    CHECK(!overlaps(l.stage, l.panel) && !overlaps(l.stage, l.title) && !overlaps(l.stage, l.note) && !overlaps(l.stage, l.keys));
                    // 2.142: « Contributions » at the title's right, over nothing.
                    CHECK(l.contrib.w > 0.0f && inside(l.contrib, screen));
                    CHECK(!overlaps(l.contrib, l.title) && !overlaps(l.contrib, l.note) && !overlaps(l.contrib, l.stage) && !overlaps(l.contrib, l.panel));
                    CHECK(std::abs(l.stage.w / l.stage.h - domeart::kStageW / domeart::kStageH) < 0.01f);
                    // Its labels: inside it, never one over another, the centre's inside the centre.
                    std::vector<Rect> plates = l.labels;
                    plates.push_back(l.coreLabel);
                    CHECK(l.coreLabel.w > 0.0f);
                    CHECK(inside(l.coreLabel, l.core));
                    for (size_t i = 0; i < plates.size(); ++i) {
                        CHECK(inside(plates[i], l.stage));
                        for (size_t j = i + 1; j < plates.size(); ++j) CHECK(!overlaps(plates[i], plates[j]));
                    }
                    // Each label holds its two lines (the room fit() keeps them whole in, at three quarters of their size at least).
                    for (size_t i = 0; i < l.labels.size(); ++i) {
                        const DomeWorld& w = d.worlds[i];
                        const float room = l.labels[i].w - 29.0f * k;
                        const float t = raidui::textW(ui, w.world->name, l.plateTitle * 0.75f, FontFace::Bold);
                        const float s = raidui::textW(ui, domeart::worldSub(w), l.plateSub * 0.75f);
                        if (t > room + 0.5f || s > room + 0.5f)
                            std::printf("  [%s %.0f] étiquette %zu : %.0f / %.0f / %.0f\n", lang == Language::French ? "fr" : "en", size.x, i, t, s, room);
                        CHECK(t <= room + 0.5f);
                        CHECK(s <= room + 0.5f);
                    }
                    // The list: seven lines one under the other, inside the panel, over the card.
                    CHECK(l.items.size() == d.worlds.size() + 1);
                    for (size_t i = 0; i < l.items.size(); ++i) {
                        CHECK(inside(l.items[i], l.panel));
                        CHECK(!overlaps(l.items[i], l.detail));
                        if (i > 0) CHECK(l.items[i].y >= l.items[i - 1].bottom() - 0.5f);
                    }
                    // The card: inside the panel, its lines and its buttons inside it.
                    CHECK(inside(l.detail, l.panel));
                    CHECK(l.detail.h > ui.s(120));
                    CHECK(inside(l.enter, l.detail) && inside(l.back, l.detail));
                    for (const Rect& r : l.rows) {
                        CHECK(inside(r, l.detail));
                        CHECK(!overlaps(r, l.enter) && !overlaps(r, l.back) && !overlaps(r, l.admin));
                    }
                    if (l.admin.w > 0.0f) CHECK(inside(l.admin, l.detail));
                }
            ui.end();
        }
    i18n::setLanguage(Language::French);
}

TEST_CASE("horloger Dôme art: its particles stay bounded, none from a closed world; the Dôme draws every state") {
    const Horloger* h = Horloger::builtin();
    CHECK(h != nullptr);
    if (!h) return;
    resetLocal();
    const std::vector<DomeState> all = states(*h);
    domeart::DomeStage stage;
    for (int i = 0; i < 60 * 30; ++i) stage.update(1.0f / 60.0f, all[1]);
    CHECK(stage.particles() > 0);
    CHECK(stage.particles() <= 14 * static_cast<int>(all[1].worlds.size()));
    DomeState shut = all[1];
    for (DomeWorld& w : shut.worlds) w.open = false;
    stage.update(1.0f / 60.0f, shut);
    CHECK(stage.particles() == 0);
    for (int i = 0; i < 120; ++i) stage.update(1.0f / 60.0f, shut);
    CHECK(stage.particles() == 0);

    // The scene itself, on each state of the local test: it draws (sealed, the six fallen, l'Innommé pushed back).
    Rig rig;
    GameServices& g = *rig.g;
    HorlogerDomeSetup setup;
    setup.test.players = 8;
    rig.app.pushScene(makeHorlogerDome(g, setup));
    rig.app.runFrames(20);
    markSixFallen(*h);
    rig.app.runFrames(20);
    CHECK(rig.app.topScene() != nullptr);
    resetLocal();
}
