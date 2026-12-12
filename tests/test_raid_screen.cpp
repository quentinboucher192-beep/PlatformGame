// 2.142.2 (display only, docs/COOP.md « Ce qui concerne votre écran »): in a team (a raid, a co-op), what happens in the
// world is told on a screen only when it concerns it — a boss's phase, an ambush, a fight starting: where it is seen —; the
// red flash of a blow only on the screen of the player hurt, never for an aura's touch (DamageInfo::lasting); the raid's
// panels « Objectifs » and « Ce qu'il reste à faire » list only what is left to do, this zone's first. Nothing of it is read by
// the simulation (the digests do not change).

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/Damage.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/LevelFingerprint.h"
#include "tests/TestFramework.h"
#include "ui/online/RaidHud.h"

using namespace cosmic;

namespace {

struct World {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    int n = 1;

    /// `players` 1: alone (no team); 2: a team.
    explicit World(int players) : n(players) {
        content.reload();
        res.init(nullptr, &audio);
        WorldServices s{res, audio, content, nullptr, 0.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Play);
        if (players > 1) w->setTeamSize(players);
        w->setKeysPerSlot(true);
        LevelData l = LevelData::makeEmpty("test_screen", "Test", "sylvanox");
        l.intro.steps.clear();
        w->load(l);
        w->seedGameplay(levelSeed("test_screen"));
    }
    void idle(int ticks) {
        std::vector<InputFrame> f(static_cast<size_t>(n));
        for (int i = 0; i < ticks; ++i) {
            if (n > 1) stepTeam(*w, f.data(), n, kSimDt);
            else stepWorld(*w, f[0], kSimDt);
            w->update(kSimDt);
        }
    }
    /// A blow (or an aura's touch) to player `i`.
    void hurt(int i, bool lasting) {
        DamageInfo d;
        d.amount = 1.0f;
        d.type = DamageType::Contact;
        d.source = w->playerAt(i).center() + Vec2{-20.0f, 0.0f};
        d.lasting = lasting;
        // Past the start's (and the last blow's) invulnerability, the flash of before gone.
        for (int k = 0; k < 2000 && (w->playerAt(i).motion().invuln > 0.0f || w->flashColor().a > 0); ++k) idle(1);
        GameWorld::PlayerScope s(*w, i);
        w->playerAt(i).health = w->playerAt(i).maxHealth();
        const bool hurtNow = w->damagePlayer(d);
        if (!hurtNow) std::printf("  joueur %d : coup refusé (invulnérable %.2f s)\n", i, w->playerAt(i).motion().invuln);
        CHECK(hurtNow);
    }
};

WorldMessage title(const std::string& text) {
    WorldMessage m;
    m.style = WorldMessage::Style::Boss;
    m.text = text;
    m.duration = 3.0f;
    return m;
}

}  // namespace

TEST_CASE("raid HUD (2.142.2): only what is left to do, this zone's lines first; nothing left: one line") {
    const Color c{255, 176, 74, 255};
    const std::vector<raidhud::Line> here{{raidhud::kDoneMark, "Générateur ouest", c}, {"→", "Générateur est", c}, {"1 / 2", "Plaque", c}};
    const std::vector<raidhud::Line> after{{"i", "Où est le groupe", c}, {raidhud::kDoneMark, "Zone 2 terminée", c}, {"→", "Zone 3 : relique", c}};
    const std::vector<raidhud::Line> out = raidhud::unfinished(here, after, "Tout est fait");
    CHECK(out.size() == 4u);
    for (const raidhud::Line& l : out) CHECK(l.mark != raidhud::kDoneMark);  // never an « OK »
    if (out.size() == 4u) {
        CHECK(out[0].text == "Générateur est");  // the zone's first, in their order
        CHECK(out[1].text == "Plaque");
        CHECK(out[2].text == "Où est le groupe");
        CHECK(out[3].text == "Zone 3 : relique");
    }
    // Everything done: a single line says so (the « … et N lignes de plus » never counts a finished one).
    const std::vector<raidhud::Line> none = raidhud::unfinished({{raidhud::kDoneMark, "A", c}}, {{raidhud::kDoneMark, "B", c}}, "Tout est fait");
    CHECK(none.size() == 1u);
    if (!none.empty()) CHECK(none[0].text == "Tout est fait");
}

TEST_CASE("screen notices (2.142.2): in a team, a boss's message is shown where it is seen; alone, everywhere") {
    World t(2);
    t.idle(30);
    t.w->viewers = 1ull;  // this computer plays seat 0
    const Rect view = t.w->camera().lastVisibleArea();  // the last view drawn (1920 × 1080 before any)
    const Rect near = Rect::fromCenter(view.center(), {64.0f, 64.0f});
    const Rect far{view.right() + 2000.0f, view.y, 64.0f, 64.0f};
    const Rect edge{view.right() + GameWorld::kSeenMargin * 0.5f, view.y, 8.0f, 8.0f};  // just past it: the margin keeps it
    CHECK(t.w->seenHere(near));
    CHECK(t.w->seenHere(edge));
    CHECK(!t.w->seenHere(far));
    // A boss changing phase out of view: its title is not shown here (kept in the world's list, never on this screen).
    t.w->messageAt(title("Phase 2 (loin)"), far);
    const WorldMessage* m = nullptr;
    for (const WorldMessage& x : t.w->messages())
        if (x.text == "Phase 2 (loin)") m = &x;
    CHECK(m != nullptr);
    if (m) CHECK(!t.w->shownHere(*m));
    // In view: shown; and one out of view never takes its place.
    t.w->messageAt(title("Phase 2 (ici)"), near);
    t.w->messageAt(title("Phase 3 (loin)"), far);
    bool hereShown = false;
    for (const WorldMessage& x : t.w->messages())
        if (x.text == "Phase 2 (ici)") hereShown = t.w->shownHere(x);
    CHECK(hereShown);
    // Alone: everything is shown, as before.
    World a(1);
    a.idle(30);
    CHECK(a.w->seenHere(far));
    a.w->messageAt(title("Phase 2 (seul)"), far);
    bool shown = false;
    for (const WorldMessage& x : a.w->messages())
        if (x.text == "Phase 2 (seul)") shown = a.w->shownHere(x);
    CHECK(shown);
}

TEST_CASE("screen flash (2.142.2): an aura's touch never turns the screen red; a blow does, on its player's screen only") {
    World a(1);
    a.idle(60);
    a.hurt(0, true);
    CHECK(a.w->flashColor().a == 0);  // an aura: no red screen
    a.idle(120);
    a.hurt(0, false);
    CHECK(a.w->flashColor().a > 0);  // a blow: as before
    World t(2);
    t.idle(60);
    t.w->viewers = 1ull;  // this computer plays seat 0
    t.hurt(1, false);
    CHECK(t.w->flashColor().a == 0);  // the other player's blow: their screen, not this one
    t.idle(120);
    t.hurt(0, true);
    CHECK(t.w->flashColor().a == 0);  // this player in an aura
    t.idle(120);
    t.hurt(0, false);
    CHECK(t.w->flashColor().a > 0);
}
