// Raid « L'Horloger » (docs/HORLOGER.md « Le Jardinier »): LE JARDINIER, the keeper of the Serre d'Avant
// (game/raid/JardinierRoutine), read as a player reads the screen:
//
// * « Coup de cisailles »: its wedge, from its hinge as far as its reach, read as a sector (Danger::Line with its
//   opening, the line of a sweeping beam): out of it before its blades close (above, below or beyond it);
// * « Semis »: the mark of each seed (everyone off it before it bursts); a player seized at a vine's foot: its knot
//   (no contact damage) is the group's first target, a rescue;
// * « Les ronces »: their wall from each wall and what they will cover in the next seconds, as long as they are there; a soul
//   fallen in them waits for them to wither back (no reviver sent into the thorns);
// * « Les remontoirs » (its bark): its four winding keys held together (the rules' vents, read by readCommon), the high
//   ones by the storeys; jammed, it slumps: its balance wheel and springs bare (× 2) — struck from beside it;
// * « L'heure folle »: its blows come sooner (their steps read at the greenhouse's tempo, the shots' paths too).
//
// A tactic never acts: the simulated players answer with their frames.

#include <algorithm>
#include <cmath>

#include "engine/core/Json.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/raid/Gigaboss.h"
#include "game/raid/JardinierRoutine.h"
#include "game/raid/RaidRun.h"
#include "game/raid/bots/BossTactic.h"

namespace cosmic::raid::bots {

namespace {

class JardinierTactic final : public BossTactic {
public:
    const char* name() const override { return "Le Jardinier"; }
    std::string wish(Role r) const override {
        // The time slow power slows its mad hour (its blows, its shots, its vines): the reviver takes it; the strikers the
        // charged shot (its weak points bare), the lure and the runners the triple jump (the high winding keys).
        switch (r) {
            case Role::Reviver: return "time_slow";
            case Role::Striker: return "charge_shot";
            default: return "triple_jump";
        }
    }
    void read(const RaidRun& run, BossView& v) const override {
        v.plan.escape = true;     // its blows left by the navigation alone, with their time (as against Titanus and Dreadfang)
        v.plan.bodyInNav = true;  // its body among what the navigation keeps out of
        readCommon(run, v);
        v.plan.reserveShield = true;  // kept for its shears (its wedge, 2 hearts) when a step aside cannot do
        v.plan.focusWeak = true;      // bare: all on one weak point at a time
        v.plan.fireOnTheRun = true;
        v.plan.lureOnFloor = true;
        v.plan.freeOnClosed = true;   // a key jammed: its player dodges around it, back when it turns again
        const GameWorld& w = run.world();
        const Gigaboss& gb = run.gigaboss();
        const Enemy* b = gb.boss(w);
        const auto* rt = dynamic_cast<const JardinierRoutine*>(gb.routine());
        if (!b || !rt) return;
        // Its wedges: a sector from its hinge (its two blades close on its middle), out of it before they close.
        for (const JardinierRoutine::Cut& k : rt->cuts()) {
            if (k.t < 0) continue;
            Danger d;
            d.kind = Danger::Kind::Line;
            d.from = k.pivot;
            d.gap = k.aim;
            d.gapHalf = k.half + 0.06f;
            d.reach = rt->reach() + 24.0f;
            d.to = k.pivot + Vec2{std::cos(k.aim), std::sin(k.aim)} * rt->reach();
            d.width = 24.0f;
            d.in = rt->cutIn(k);
            d.last = static_cast<int>(std::ceil(0.4f * static_cast<float>(kSimHz) / std::max(1.0f, rt->tempo())));
            d.shieldFirst = true;
            d.area = {std::min(d.from.x, d.to.x) - 40.0f, std::min(d.from.y, d.to.y) - 40.0f, std::fabs(d.to.x - d.from.x) + 80.0f,
                      std::fabs(d.to.y - d.from.y) + 80.0f};
            v.dangers.push_back(d);
        }
        // Its seeds (off them before they burst), the players its vines hold (their knots to break).
        for (const JardinierRoutine::Vine& s : rt->vines()) {
            if (s.gone) continue;
            if (!s.grown) {
                Danger d;
                d.kind = Danger::Kind::Area;
                d.area = {s.at.x - rt->seedReach() - 12.0f, s.at.y - 46.0f, rt->seedReach() * 2.0f + 24.0f, 50.0f};
                d.in = rt->growIn(s);
                d.last = kSimHz / 3;
                v.dangers.push_back(d);
                // Its stalk, as it bursts up.
                Danger st;
                st.kind = Danger::Kind::Area;
                st.area = {s.at.x - rt->vineWidth() * 0.35f, s.at.y - rt->vineHeight(), rt->vineWidth() * 0.7f, rt->vineHeight()};
                st.in = d.in;
                st.last = kSimHz / 4;
                v.dangers.push_back(st);
                continue;
            }
            if (s.held < 0) continue;
            v.held.push_back(s.held);
            if (const Enemy* knot = s.knot ? w.findEnemy(s.knot) : nullptr; knot && knot->alive()) {
                Target t;
                t.uid = s.knot;
                t.want = 3;
                t.priority = 30;
                t.melee = true;
                t.label = "Nœud de liane";
                v.targets.push_back(t);
            }
        }
        // Its brambles: their wall and where they will be in two seconds, as long as they are there.
        for (int side = 0; side < 2; ++side) {
            const Rect r = rt->brambleRect(side);
            if (r.w < 2.0f) continue;
            Danger d;
            d.kind = Danger::Kind::Area;
            const float ahead = 48.0f * std::max(1.0f, rt->tempo());
            d.area = side == 0 ? Rect{r.x - 8.0f, r.y - 8.0f, r.w + ahead + 8.0f, r.h + 16.0f} : Rect{r.x - ahead, r.y - 8.0f, r.w + ahead + 8.0f, r.h + 16.0f};
            d.last = 1 << 20;
            v.dangers.push_back(d);
            v.noRevive.push_back(r);  // a soul in the brambles waits for them to wither back (its reviver would fall there too)
        }
        if (gb.stage() == Gigaboss::Stage::Carapace)
            v.phase = "Écorce : tenir ses " + std::to_string(gb.vents().size()) + " remontoirs ensemble";
        else if (v.exposed)
            v.phase = "Ressort bloqué : son balancier et ses ressorts (× 2)";
        else
            v.phase = "Frapper le Jardinier, quitter le coin de ses cisailles";
        if (v.bodyTakesDamage) {
            Target t;
            t.uid = b->uid();
            t.want = 8;
            t.priority = v.exposed ? 8 : 5;
            t.melee = false;
            t.label = "Le Jardinier";
            v.targets.push_back(t);
        }
        readAdds(w, *b, v);
    }
};

}  // namespace

std::unique_ptr<BossTactic> makeJardinierTactic() { return std::make_unique<JardinierTactic>(); }

}  // namespace cosmic::raid::bots
