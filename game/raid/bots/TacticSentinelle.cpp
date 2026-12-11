// Raid « L'Horloger » (docs/HORLOGER.md « Le Cadran Central et sa gardienne, la Sentinelle »): LA SENTINELLE, the keeper of
// the Cadran Central (game/raid/SentinelleRoutine), read as a player reads the screen:
//
// * her sweeps (the giant hands, forward and backward: the lasers of her definition, read as they turn) and the thrust of
//   her lance (readCommon);
// * the hour announced by its numeral: its places (the brambles under each player, the frost on the pack, the memory where
//   they stood, the same hour again) left before it strikes;
// * noon: every cell of the dial but the safe ones a blow no shield stops; a place on each safe cell (on its floor), as
//   many players a cell as the group has; once she is put back on time, everyone on her.
//
// A tactic never acts: the simulated players answer with their frames.

#include <algorithm>
#include <cmath>

#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/raid/Gigaboss.h"
#include "game/raid/RaidRun.h"
#include "game/raid/SentinelleRoutine.h"
#include "game/raid/bots/BossTactic.h"

namespace cosmic::raid::bots {

namespace {

class SentinelleTactic final : public BossTactic {
public:
    const char* name() const override { return "La Sentinelle"; }
    std::string wish(Role r) const override {
        // Her sweeps reach far (the triple jump over the walkways, the dash out), the strikers the charged shot (her face is
        // her weak part, high), the reviver the time slow (her hours and her hands).
        switch (r) {
            case Role::Reviver: return "time_slow";
            case Role::Striker: return "charge_shot";
            default: return "triple_jump";
        }
    }
    void read(const RaidRun& run, BossView& v) const override {
        v.plan.escape = true;     // her blows left by the navigation alone, with their time
        v.plan.bodyInNav = false;  // her body hurts nobody (her lance, her hands and her hours do)
        v.plan.bodyHarmless = true;
        v.sweepRead = true;        // her giant hands read as they really turn
        readCommon(run, v);
        v.plan.reserveShield = true;
        v.plan.fireOnTheRun = true;
        const GameWorld& w = run.world();
        const Gigaboss& gb = run.gigaboss();
        const Enemy* b = gb.boss(w);
        const auto* rt = dynamic_cast<const SentinelleRoutine*>(gb.routine());
        if (!b || !rt) return;
        v.plan.floorY = b->box.bottom();
        // The places of the hour announced: off them before it strikes.
        for (const SentinelleRoutine::Mark& m : rt->marked()) {
            Danger d;
            d.kind = Danger::Kind::Area;
            d.area = m.area.expanded(16.0f);
            d.in = rt->strikeIn();
            d.last = kSimHz / 4;
            v.dangers.push_back(d);
        }
        if (rt->noonOn()) {
            // Noon: every cell but the safe ones struck whatever its height; a place on the floor of each safe cell.
            const auto& safe = rt->safeCells();
            int players = 0;
            for (int i = 0; i < w.teamSize(); ++i)
                players += w.member(i).presence == GameWorld::Presence::Playing && w.playerAt(i).alive() ? 1 : 0;
            // Every player a place (as many a cell as the group has, rounded up): only a safe cell is spared.
            const int cells = std::max(1, static_cast<int>(safe.size()));
            const int per = std::max(1, (players + cells - 1) / cells);
            for (int c = 0; c < rt->cellCount(); ++c) {
                const bool isSafe = std::find(safe.begin(), safe.end(), c) != safe.end();
                if (isSafe) {
                    const Rect f = rt->cellFloor(c);
                    Station st;
                    st.plate = {f.x + 48.0f, f.bottom() - 64.0f, f.w - 96.0f, 64.0f};
                    st.need = per;
                    st.priority = 60;
                    st.always = false;
                    st.now = true;
                    st.label = "Case sûre";
                    v.stations.push_back(st);
                    continue;
                }
                Danger d;
                d.kind = Danger::Kind::Area;
                d.area = rt->cellRect(c).expanded(8.0f);
                d.in = rt->strikeIn();
                d.last = kSimHz / 4;
                d.unblockable = true;
                v.dangers.push_back(d);
            }
            v.phase = "Midi : tenir les cases sûres du cadran (" + std::to_string(rt->cellsHeld()) + " / " + std::to_string(rt->cellsNeeded()) + ")";
        } else if (v.exposed || gb.exposedLeft() > 0.0f) {
            v.phase = "Remise à l'heure : tous sur la Sentinelle";
        } else {
            v.phase = rt->nextHour() ? std::string("L'heure ") + SentinelleRoutine::numeral(rt->nextHour()) + " : quitter ses marques"
                                     : "Frapper la Sentinelle, passer derrière ses aiguilles";
        }
        if (v.bodyTakesDamage) {
            Target t;
            t.uid = b->uid();
            t.want = 8;
            t.priority = gb.exposedLeft() > 0.0f ? 40 : 5;
            t.melee = false;
            t.label = "La Sentinelle";
            v.targets.push_back(t);
        }
        readAdds(w, *b, v);
    }
};

}  // namespace

std::unique_ptr<BossTactic> makeSentinelleTactic() { return std::make_unique<SentinelleTactic>(); }

}  // namespace cosmic::raid::bots
