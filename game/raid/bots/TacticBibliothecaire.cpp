// Raid « L'Horloger » (docs/HORLOGER.md « Les Archives Figées et leur gardien, le Bibliothécaire »): LE BIBLIOTHÉCAIRE, the
// keeper of the Archives Figées (game/raid/BibliothecaireRoutine), read as a player reads the screen:
//
// * his own blows (his definition's attacks: readCommon) and his page-blades flying to their places (enemies' shots);
// * while time runs: on his arms (every part of him but his head is struck as it comes: his strike box);
// * while time is frozen: his head first (its light: a weak point × 3), from his pages hanging as steps; once his stamp is
//   broken, the columns beside him lift the players there (a place to stand on);
// * the rule of each thaw: the ink where the players stood as time froze, his stamp's seals, the shards hanging over them —
//   each left before the thaw; his shards of star (his creatures).
//
// A tactic never acts: the simulated players answer with their frames.

#include <algorithm>
#include <cmath>

#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/raid/BibliothecaireRoutine.h"
#include "game/raid/Gigaboss.h"
#include "game/raid/RaidRun.h"
#include "game/raid/bots/BossTactic.h"

namespace cosmic::raid::bots {

namespace {

class BibliothecaireTactic final : public BossTactic {
public:
    const char* name() const override { return "Le Bibliothécaire"; }
    std::string wish(Role r) const override {
        // His pages hang high (the triple jump up them); the strikers the charged shot (his head, high over the floor), the
        // reviver the decoy (his blows reach the nearest).
        switch (r) {
            case Role::Reviver: return "decoy";
            case Role::Striker: return "charge_shot";
            default: return "triple_jump";
        }
    }
    void read(const RaidRun& run, BossView& v) const override {
        v.plan.escape = true;  // his blows left by the navigation alone, with their time
        v.plan.bodyInNav = false;
        v.plan.bodyHarmless = true;  // no contact damage: his body is never a danger
        readCommon(run, v);
        v.plan.reserveShield = true;
        v.plan.fireOnTheRun = true;
        const GameWorld& w = run.world();
        const Gigaboss& gb = run.gigaboss();
        const Enemy* b = gb.boss(w);
        const auto* rt = dynamic_cast<const BibliothecaireRoutine*>(gb.routine());
        if (!b || !rt) return;
        v.plan.floorY = b->box.bottom();
        const int thaw = rt->thawIn();
        // The rule of the thaw: off the ink, the seals and the places under the shards before time runs again.
        auto area = [&](const Rect& r, int in) {
            Danger d;
            d.kind = Danger::Kind::Area;
            d.area = r.expanded(10.0f);
            d.in = in;
            d.last = kSimHz / 3;
            d.unblockable = true;
            v.dangers.push_back(d);
        };
        if (rt->frozen()) {
            if (rt->nextRule() == BibliothecaireRoutine::Rule::Memoire && !rt->broken(BibliothecaireRoutine::Rule::Memoire))
                for (const Rect& r : rt->inks()) area(r, thaw);
            for (const Rect& r : rt->stamps()) area(r, thaw);
            for (const Vec2& s : rt->shards()) area({s.x - 36.0f, s.y, 72.0f, 200.0f}, thaw);
            // His stamp broken: the columns lift the players toward his head.
            for (const Rect& col : rt->lifts()) {
                Station st;
                st.plate = {col.x, b->box.bottom() - 48.0f, col.w, 48.0f};
                st.need = 2;
                st.priority = 25;
                st.always = false;
                st.now = true;
                st.label = "Colonne";
                v.stations.push_back(st);
            }
        }
        if (rt->frozen()) {
            Target t;
            t.uid = b->uid();
            t.want = 8;
            t.priority = 30;
            t.weak = true;
            t.melee = false;
            t.label = "Sa tête (temps figé)";
            v.targets.push_back(t);
            v.phase = "Temps figé : monter sur ses pages-lames, frapper sa tête";
        } else {
            Target t;
            t.uid = b->uid();
            t.want = 8;
            t.priority = 5;
            t.melee = false;
            t.label = "Ses bras";
            v.targets.push_back(t);
            v.phase = rt->freezeIn() <= rt->leadSteps() ? "Le temps va se figer : laisser passer ses pages-lames" : "Le temps court : briser ses bras";
        }
        readAdds(w, *b, v);
    }
};

}  // namespace

std::unique_ptr<BossTactic> makeBibliothecaireTactic() { return std::make_unique<BibliothecaireTactic>(); }

}  // namespace cosmic::raid::bots
