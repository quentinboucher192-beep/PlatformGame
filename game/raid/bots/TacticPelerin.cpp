// Raid « L'Horloger » (docs/HORLOGER.md « Les Ruines d'Aethra et leur gardien, le Pèlerin »): LE PÈLERIN, the keeper of the
// Ruines d'Aethra (game/raid/PelerinRoutine), read as a player reads the screen:
//
// * « Aiguilles du retour »: each hand's dotted line while it is announced, while it flies out, while it hangs (its way
//   back) and as it comes back (Danger::Line, its time: when it leaves its place); out of them before they fly;
// * « Le renvoi »: the hanging hands are the group's first targets (struck down, they are sent back to him: enough of one
//   volley and he is « désaccordé », × 2) — those in reach first;
// * « Colonnes du retour »: off the mark before the column rises;
// * « L'annulation »: nothing to dodge (it never hurts): the players read their pin, and keep out of the lines anyway;
// * « Pierres en orbite »: each stone's place in the next half second (Danger::Area);
// * its blows of its definition (its staff, its blow played backward, its slide): their wind-up, read by readCommon.
//
// A tactic never acts: the simulated players answer with their frames.

#include <algorithm>
#include <cmath>

#include "engine/core/Json.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/raid/Gigaboss.h"
#include "game/raid/PelerinRoutine.h"
#include "game/raid/RaidRun.h"
#include "game/raid/bots/BossTactic.h"

namespace cosmic::raid::bots {

namespace {

class PelerinTactic final : public BossTactic {
public:
    const char* name() const override { return "Le Pèlerin"; }
    std::string wish(Role r) const override {
        // The reviver covers its allies down with the decoy; the others the triple jump (the hanging hands, the columns).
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
        v.plan.fireOnTheRun = true;
        v.plan.lureOnFloor = true;
        const GameWorld& w = run.world();
        const Gigaboss& gb = run.gigaboss();
        const Enemy* b = gb.boss(w);
        const auto* rt = dynamic_cast<const PelerinRoutine*>(gb.routine());
        if (!b || !rt) return;
        using Leg = PelerinRoutine::Leg;
        const float speed = std::max(1.0f, rt->needleSpeed());
        const auto line = [&](Vec2 a, Vec2 c, int in) {
            Danger d;
            d.kind = Danger::Kind::Line;
            d.from = a;
            d.to = c;
            d.width = rt->needleSize() + 28.0f;
            d.in = in;
            d.last = static_cast<int>(std::ceil((c - a).length() / speed * static_cast<float>(kSimHz))) + kSimHz / 6;
            d.area = {std::min(a.x, c.x) - 40.0f, std::min(a.y, c.y) - 40.0f, std::fabs(c.x - a.x) + 80.0f, std::fabs(c.y - a.y) + 80.0f};
            v.dangers.push_back(d);
        };
        for (const PelerinRoutine::Needle& n : rt->needles()) {
            switch (n.leg) {
                case Leg::Warn:
                    if (!n.inward) line(n.from, n.to, rt->needleIn(n));
                    break;
                case Leg::Out: line(n.at, n.to, 0); break;
                case Leg::Hang: line(n.to, n.from, rt->needleIn(n)); break;
                case Leg::Back: line(n.at, n.from, 0); break;
                default: break;
            }
            // A hanging hand: struck down, it is sent back to him.
            if (n.leg == Leg::Hang && n.enemy) {
                if (const Enemy* e = w.findEnemy(n.enemy); e && e->alive()) {
                    Target t;
                    t.uid = n.enemy;
                    t.want = 1;  // one each: as many hands as players struck before they come back
                    // Those in reach of the floor and the storeys first (the highest ones last).
                    const float high = std::clamp((b->box.bottom() - n.to.y) / 120.0f, 0.0f, 6.0f);
                    t.priority = 24 - static_cast<int>(high);
                    t.melee = false;
                    t.label = "Aiguille du Pèlerin";
                    v.targets.push_back(t);
                }
            }
        }
        // Its columns: off the mark before one rises.
        for (const PelerinRoutine::Column& c : rt->columns()) {
            if (c.risen || c.fallen) continue;
            Danger d;
            d.kind = Danger::Kind::Area;
            const float hw = rt->columnWidth() * 0.5f + 14.0f;
            d.area = {c.at.x - hw, c.at.y - rt->columnHeight(), 2.0f * hw, rt->columnHeight() + 4.0f};
            d.in = rt->columnIn(c);
            d.last = kSimHz / 4;
            v.dangers.push_back(d);
        }
        // Its stones in orbit: where each is in the next half second.
        const float r = rt->stoneSize() * 0.5f + 26.0f;
        for (const Vec2& s : rt->stones(*b)) {
            Danger d;
            d.kind = Danger::Kind::Area;
            d.area = {s.x - r, s.y - r, 2.0f * r, 2.0f * r};
            d.in = 0;
            d.last = kSimHz / 4;
            v.dangers.push_back(d);
        }
        if (v.exposed || gb.stage() == Gigaboss::Stage::Exposed)
            v.phase = "Désaccordé : frapper le Pèlerin (× 2)";
        else if (rt->need() > 0 && rt->sentBack() < rt->need())
            v.phase = "Renvoyer ses aiguilles : " + std::to_string(rt->sentBack()) + " / " + std::to_string(rt->need());
        else if (rt->annulIn() >= 0)
            v.phase = "L'annulation arrive : rester à sa marque";
        else
            v.phase = "Frapper le Pèlerin, quitter la ligne de ses aiguilles";
        if (v.bodyTakesDamage) {
            Target t;
            t.uid = b->uid();
            t.want = 8;
            t.priority = gb.stage() == Gigaboss::Stage::Exposed ? 30 : 5;
            t.melee = false;
            t.label = "Le Pèlerin";
            v.targets.push_back(t);
        }
        readAdds(w, *b, v);
    }
};

}  // namespace

std::unique_ptr<BossTactic> makePelerinTactic() { return std::make_unique<PelerinTactic>(); }

}  // namespace cosmic::raid::bots
