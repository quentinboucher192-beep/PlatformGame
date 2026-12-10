// Raid « L'Horloger » (docs/HORLOGER.md « Le Colosse de givre »): LE COLOSSE DE GIVRE, the keeper of the Glacier de Demain
// (game/raid/ColosseRoutine), read as a player reads the screen:
//
// * « Éclats suspendus »: each shard's line, from where it hangs toward where its player stood (Danger::Line, its time: when
//   they all fly), out of it before they fly;
// * « Souffle de givre »: its mark at the end of its breath (its player out of it, or behind a wall); a player frozen in
//   ice: its block (no contact damage) is the group's first target, a rescue;
// * « Flocons géants »: the mark where each lands (everyone off it before it crushes);
// * « Le sablier retourné »: its ring of slowed time while it lifts its hourglass (out of it before it turns);
// * « Les balanciers gelés » (its frost armour): its four pendulums started together (the rules' vents, read by readCommon),
//   the high ones by the storeys; kneeling, its hourglass bare (× 2) — struck from beside it.
//
// A tactic never acts: the simulated players answer with their frames.

#include <algorithm>
#include <cmath>

#include "engine/core/Json.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/raid/ColosseRoutine.h"
#include "game/raid/Gigaboss.h"
#include "game/raid/RaidRun.h"
#include "game/raid/bots/BossTactic.h"

namespace cosmic::raid::bots {

namespace {

class ColosseTactic final : public BossTactic {
public:
    const char* name() const override { return "Le Colosse de givre"; }
    std::string wish(Role r) const override {
        // The reviver covers its allies down with the decoy; the strikers the charged shot (its hourglass bare), the lure
        // and the runners the triple jump (the high pendulums, out of a ring of slowed time).
        switch (r) {
            case Role::Reviver: return "decoy";
            case Role::Striker: return "charge_shot";
            default: return "triple_jump";
        }
    }
    void read(const RaidRun& run, BossView& v) const override {
        v.plan.escape = true;     // its blows left by the navigation alone, with their time
        v.plan.bodyInNav = true;  // its body among what the navigation keeps out of
        readCommon(run, v);
        v.plan.focusWeak = true;  // kneeling: all on its hourglass
        v.plan.fireOnTheRun = true;
        v.plan.lureOnFloor = true;
        v.plan.freeOnClosed = true;  // a pendulum started: its player dodges around it, back when it freezes again
        const GameWorld& w = run.world();
        const Gigaboss& gb = run.gigaboss();
        const Enemy* b = gb.boss(w);
        const auto* rt = dynamic_cast<const ColosseRoutine*>(gb.routine());
        if (!b || !rt) return;
        // Its shards: their lines, until they fly; then where each one goes in the next half second.
        const bool flying = rt->shardsFlying();
        for (const ColosseRoutine::Shard& s : rt->shards()) {
            Danger d;
            d.kind = Danger::Kind::Line;
            d.from = s.at;
            const float ahead = flying ? rt->shardSpeed() * 0.5f : 2000.0f;
            d.to = s.at + s.dir * ahead;
            d.width = rt->shardSize() + 28.0f;
            d.in = flying ? 0 : rt->shardsIn();
            d.last = kSimHz / 2;
            d.area = {std::min(d.from.x, d.to.x) - 40.0f, std::min(d.from.y, d.to.y) - 40.0f, std::fabs(d.to.x - d.from.x) + 80.0f,
                      std::fabs(d.to.y - d.from.y) + 80.0f};
            v.dangers.push_back(d);
        }
        // Its breath: the mark at its end (its player runs out of it while it follows, the others keep off it).
        for (const ColosseRoutine::Breath& br : rt->breaths()) {
            Danger d;
            d.kind = Danger::Kind::Area;
            const float r = rt->breathRadius() + 24.0f;
            d.area = {br.at.x - r, br.at.y - r, 2.0f * r, 2.0f * r};
            d.in = rt->breathIn(br);
            d.last = kSimHz / 4;
            d.unblockable = true;
            v.dangers.push_back(d);
        }
        // The players frozen: their ice to break.
        for (const ColosseRoutine::Frozen& f : rt->frozen()) {
            v.held.push_back(f.seat);
            if (const Enemy* ice = f.ice ? w.findEnemy(f.ice) : nullptr; ice && ice->alive()) {
                Target t;
                t.uid = f.ice;
                t.want = 3;
                t.priority = 30;
                t.melee = true;
                t.label = "Glace du Colosse";
                v.targets.push_back(t);
            }
        }
        // Its giant snowflakes: off their marks before they crush them.
        for (const ColosseRoutine::Flake& f : rt->flakes()) {
            if (rt->flakeIn(f) <= 0 && f.t > 0) continue;
            Danger d;
            d.kind = Danger::Kind::Area;
            d.area = {f.at.x - rt->flakeRadius() - 16.0f, f.at.y - 120.0f, rt->flakeRadius() * 2.0f + 32.0f, 124.0f};
            d.in = rt->flakeIn(f);
            d.last = kSimHz / 4;
            v.dangers.push_back(d);
        }
        // Its ring of slowed time, while it lifts its hourglass.
        if (rt->hourglassIn() >= 0) {
            Danger d;
            d.kind = Danger::Kind::Area;
            const float r = rt->ringRadius();
            d.area = {rt->ringAt().x - r, rt->ringAt().y - r * 0.62f, 2.0f * r, 1.24f * r};
            d.in = rt->hourglassIn();
            d.last = kSimHz / 6;
            d.unblockable = true;
            v.dangers.push_back(d);
        }
        if (gb.stage() == Gigaboss::Stage::Carapace)
            v.phase = "Carapace : relancer ses " + std::to_string(gb.vents().size()) + " balanciers ensemble";
        else if (v.exposed)
            v.phase = "À genoux : son sablier (× 2)";
        else
            v.phase = "Frapper le Colosse, quitter la ligne de ses éclats";
        if (v.bodyTakesDamage) {
            Target t;
            t.uid = b->uid();
            t.want = 8;
            t.priority = v.exposed ? 8 : 5;
            t.melee = false;
            t.label = "Le Colosse de givre";
            v.targets.push_back(t);
        }
        readAdds(w, *b, v);
    }
};

}  // namespace

std::unique_ptr<BossTactic> makeColosseTactic() { return std::make_unique<ColosseTactic>(); }

}  // namespace cosmic::raid::bots
