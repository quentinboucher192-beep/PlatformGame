// Raid « L'Horloger » (docs/HORLOGER.md « La Montée, l'Horloger et l'Innommé »): L'INNOMMÉ, the last fight
// (game/raid/InnommeRoutine), read as a player reads the screen:
//
// * the blows of the law it holds, each announced on the ground (brambles, frost, the loop's echoes, the reversed mark, the
//   frozen pages, the erased seconds): left before they strike;
// * the objective of the law: its knots and its hourglasses to break (the hourglasses together), its balance wheel caught
//   between players on both sides, the columns held together, the seals lit in the order shown; in the last seconds, its
//   shadow hands broken and the mechanisms held;
// * its body only when a window is open (out of time otherwise: nothing hurts it).
//
// A tactic never acts: the simulated players answer with their frames.

#include <algorithm>
#include <cmath>

#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/raid/Gigaboss.h"
#include "game/raid/InnommeRoutine.h"
#include "game/raid/RaidRun.h"
#include "game/raid/bots/BossTactic.h"

namespace cosmic::raid::bots {

namespace {

using R = InnommeRoutine;

class InnommeTactic final : public BossTactic {
public:
    const char* name() const override { return "L'Innommé"; }
    std::string wish(Role r) const override {
        // Its blows come from above and along the floor (the triple jump out of them); the strikers the charged shot (its
        // windows are short), the reviver the time slow.
        switch (r) {
            case Role::Reviver: return "time_slow";
            case Role::Striker: return "charge_shot";
            default: return "triple_jump";
        }
    }
    void read(const RaidRun& run, BossView& v) const override {
        v.plan.escape = true;
        readCommon(run, v, false);
        v.plan.reserveShield = true;
        v.plan.fireOnTheRun = true;
        v.plan.lureOnFloor = true;
        const GameWorld& w = run.world();
        const Gigaboss& gb = run.gigaboss();
        const Enemy* b = gb.boss(w);
        const auto* rt = dynamic_cast<const R*>(gb.routine());
        if (!b || !rt) return;
        v.plan.floorY = b->box.bottom();
        v.plan.hideArmoured = !v.bodyTakesDamage;
        // The blows of its law: off their marks before they strike.
        for (const R::Blow& bl : rt->blows()) {
            Danger d;
            d.kind = Danger::Kind::Area;
            d.area = bl.area.expanded(10.0f);
            d.in = bl.struck ? 0 : std::max(0, bl.warn - bl.t);
            d.last = kSimHz / 3;
            if (bl.struck && bl.t > bl.warn + kSimHz / 4) continue;
            v.dangers.push_back(d);
        }
        const int law = rt->law();
        const bool window = v.bodyTakesDamage;
        std::string doing;
        if (!window && law == R::Final) {
            // The last seconds: its hands first, then the mechanisms held (those it eats the most first).
            for (int k = 0; k < static_cast<int>(rt->mechanisms().size()); ++k) {
                const uint32_t hand = rt->handOn(k);
                const Enemy* e = hand ? w.findEnemy(hand) : nullptr;
                if (e && e->alive()) {
                    Target t;
                    t.uid = hand;
                    t.want = 3;
                    t.priority = 50 + (1000 - rt->stability(k)) / 50;
                    t.weak = true;
                    t.melee = false;
                    t.label = "Main d'ombre";
                    t.melee = true;
                    v.targets.push_back(t);
                    continue;
                }
                if (rt->stability(k) >= 1000) continue;
                Station st;
                st.plate = rt->mechanisms()[static_cast<size_t>(k)];
                st.need = 1;
                st.priority = 20 + (1000 - rt->stability(k)) / 50;
                st.always = false;
                st.now = true;
                st.label = "Mécanisme";
                v.stations.push_back(st);
            }
            doing = "La dernière seconde : briser ses mains, tenir les mécanismes";
        } else if (!window && rt->objectiveUp()) {
            // The objective of the law this cycle (l'instabilité: the law of its cycle, read on what is out).
            const std::vector<uint32_t>& adds = rt->adds();
            if (rt->wheel()) {
                const Enemy* wheel = w.findEnemy(rt->wheel());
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
                    doing = "La boucle : le prendre en tenaille, briser son balancier";
                }
            } else if (!adds.empty()) {
                // Knots or hourglasses: the hourglasses together (each held low until all are reached).
                const bool glass = rt->cycleLaw() == R::Glacier;
                int k = 0, alive = 0;
                for (uint32_t u : adds)
                    if (const Enemy* e = u ? w.findEnemy(u) : nullptr; e && e->alive()) ++alive;
                for (uint32_t u : adds) {
                    const Enemy* e = u ? w.findEnemy(u) : nullptr;
                    if (!e || !e->alive()) continue;
                    Target t;
                    t.uid = u;
                    t.want = 3;
                    t.priority = 30 - k++;
                    t.weak = true;
                    t.melee = false;
                    if (glass) {
                        t.sync = 1;
                        t.holdAt = std::clamp(2.5f / std::max(1.0f, e->maxHp()), 0.1f, 0.5f);
                        t.label = "Sablier";
                    } else {
                        t.label = "Nœud de ronces";
                        t.melee = true;
                        t.want = std::max(3, 8 / std::max(1, alive));  // the last knots: the whole group on them
                    }
                    v.targets.push_back(t);
                }
                doing = glass ? "Le ralenti : briser ses sabliers ensemble" : "La croissance : briser ses nœuds";
            } else if (!rt->sequence().empty()) {
                // The seals in the order shown: one player waits on each seal still to light (the whole sequence is shown;
                // only the next one counts), so that each lights as soon as the one before it.
                for (int next = rt->sequenceDone(); next < static_cast<int>(rt->sequence().size()); ++next) {
                    Station st;
                    st.plate = rt->seals()[static_cast<size_t>(rt->sequence()[static_cast<size_t>(next)])];
                    st.need = 1;
                    st.priority = 30 - (next - rt->sequenceDone());
                    st.always = false;
                    st.now = true;
                    st.label = "Sceau " + std::to_string(next + 1);
                    v.stations.push_back(st);
                }
                doing = "Le figé : les sceaux dans l'ordre";
            } else if (rt->columnsNeeded() > 0 && !rt->columns().empty()) {
                for (int k = 0; k < std::min<int>(rt->columnsNeeded(), static_cast<int>(rt->columns().size())); ++k) {
                    Station st;
                    st.plate = rt->columns()[static_cast<size_t>(k)];
                    st.need = 1;
                    st.priority = 30;
                    st.always = false;
                    st.now = true;
                    st.label = "Colonne";
                    v.stations.push_back(st);
                }
                doing = "Le retour arrière : tenir les colonnes ensemble";
            }
        }
        if (window) {
            Target t;
            t.uid = b->uid();
            t.want = 8;
            t.priority = 60;
            t.melee = false;
            t.label = "L'Innommé";
            v.targets.push_back(t);
            doing = "Fenêtre ouverte : frapper l'Innommé";
        }
        v.phase = doing.empty() ? "Esquiver ses coups, attendre l'objectif de sa loi" : doing;
        readAdds(w, *b, v);
    }
};

}  // namespace

std::unique_ptr<BossTactic> makeInnommeTactic() { return std::make_unique<InnommeTactic>(); }

}  // namespace cosmic::raid::bots
