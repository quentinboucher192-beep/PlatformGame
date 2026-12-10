// Raid « L'Horloger » (docs/HORLOGER.md « Le Forgeron-fourneau »): LE FORGERON-FOURNEAU, the keeper of the Forge en Boucle
// (game/raid/ForgeronRoutine), read as a player reads the screen:
//
// * its hammer blows: the slam of its definition (its wind-up read by readCommon) and its shock waves along the floor (the
//   enemies' shots: jumped as they come);
// * « Échos de la boucle »: each ghost hammer's spot, announced, left before it strikes (its waves, in the mad loop, are shots);
// * « Rembobinage »: once its balance wheel is out on its back, the group catches it between them — a place on each side
//   of its body (the players it needs a side) — and every striker on the wheel (× 2 for the parts of its body, a weak
//   point here): it only breaks while both sides are held.
//
// A tactic never acts: the simulated players answer with their frames.

#include <algorithm>
#include <cmath>

#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/raid/ForgeronRoutine.h"
#include "game/raid/Gigaboss.h"
#include "game/raid/RaidRun.h"
#include "game/raid/bots/BossTactic.h"

namespace cosmic::raid::bots {

namespace {

class ForgeronTactic final : public BossTactic {
public:
    const char* name() const override { return "Le Forgeron-fourneau"; }
    std::string wish(Role r) const override {
        // Its shock waves run along the floor (the triple jump over them); the strikers the charged shot (its balance wheel
        // hangs high on its back), the reviver the time slow (its blows and their echoes).
        switch (r) {
            case Role::Reviver: return "time_slow";
            case Role::Striker: return "charge_shot";
            default: return "triple_jump";
        }
    }
    void read(const RaidRun& run, BossView& v) const override {
        v.plan.escape = true;     // its blows left by the navigation alone, with their time
        // Its body hurts nobody (its hammer, its waves and its echoes do): the navigation goes through it, to its back (the pinch).
        v.plan.bodyInNav = false;
        v.plan.bodyHarmless = true;
        readCommon(run, v);
        v.plan.reserveShield = true;
        v.plan.fireOnTheRun = true;
        v.plan.lureOnFloor = true;
        const GameWorld& w = run.world();
        const Gigaboss& gb = run.gigaboss();
        const Enemy* b = gb.boss(w);
        const auto* rt = dynamic_cast<const ForgeronRoutine*>(gb.routine());
        if (!b || !rt) return;
        v.plan.floorY = b->box.bottom();
        // The echoes of the loop before: off their spot before the ghost hammer strikes.
        for (const ForgeronRoutine::Echo& e : rt->echoes()) {
            if (e.struck) continue;
            Danger d;
            d.kind = Danger::Kind::Area;
            d.area = rt->echoArea(e).expanded(12.0f);
            d.in = std::max(0, rt->echoWarn() - e.t);
            d.last = kSimHz / 4;
            v.dangers.push_back(d);
        }
        // Its balance wheel out: caught between players on both sides, everyone else on the wheel.
        const Enemy* wheel = rt->balancier() ? w.findEnemy(rt->balancier()) : nullptr;
        if (wheel && wheel->alive()) {
            const float cx = b->box.center().x, fy = b->box.bottom(), half = b->box.w * 0.5f;
            const float reach = std::max(80.0f, std::min(rt->pinchReach() - half - 40.0f, 200.0f));
            if (rt->sidesNeeded() > 0)
                for (int side = 0; side < 2; ++side) {
                    Station st;
                    st.plate = side == 0 ? Rect{cx - half - 40.0f - reach, fy - 64.0f, reach, 64.0f} : Rect{cx + half + 40.0f, fy - 64.0f, reach, 64.0f};
                    st.need = rt->sidesNeeded();
                    st.priority = 30;
                    st.always = false;
                    st.now = true;
                    st.label = side == 0 ? "Tenaille ouest" : "Tenaille est";
                    v.stations.push_back(st);
                }
            Target t;
            t.uid = wheel->uid();
            t.want = 8;
            t.priority = 40;
            t.weak = true;
            t.melee = false;
            t.label = "Balancier";
            v.targets.push_back(t);
            v.phase = "Balancier sorti : le prendre en tenaille et le briser avant le rembobinage";
        } else {
            v.phase = rt->echoesOn() ? "Frapper le Forgeron, sauter ses ondes, quitter les échos" : "Frapper le Forgeron, sauter ses ondes de choc";
        }
        if (v.bodyTakesDamage) {
            Target t;
            t.uid = b->uid();
            t.want = 8;
            t.priority = 5;
            t.melee = false;
            t.label = "Le Forgeron-fourneau";
            v.targets.push_back(t);
        }
        readAdds(w, *b, v);
    }
};

}  // namespace

std::unique_ptr<BossTactic> makeForgeronTactic() { return std::make_unique<ForgeronTactic>(); }

}  // namespace cosmic::raid::bots
