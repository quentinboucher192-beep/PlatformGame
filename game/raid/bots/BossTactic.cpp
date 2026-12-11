#include "game/raid/bots/BossTactic.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "game/enemies/BossHazards.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/Projectile.h"
#include "game/raid/Gigaboss.h"
#include "game/raid/RaidRun.h"

namespace cosmic::raid::bots {

std::unique_ptr<BossTactic> BossTactic::make(const std::string& routine) {
    if (routine == "skullmaw") return makeSkullmawTactic();
    if (routine == "dreadfang") return makeDreadfangTactic();
    if (routine == "titanus") return makeTitanusTactic();
    if (routine == "voidworm") return makeVoidwormTactic();
    if (routine == "graviton") return makeGravitonTactic();
    if (routine == "heartbreaker") return makeHeartbreakerTactic();
    if (routine == "coeur") return makeHeartTactic();
    if (routine == "jardinier") return makeJardinierTactic();  // raid « L'Horloger »
    if (routine == "forgeron") return makeForgeronTactic();    // raid « L'Horloger »: la Forge en Boucle
    if (routine == "sentinelle") return makeSentinelleTactic();  // raid « L'Horloger »: le Cadran Central
    if (routine == "colosse") return makeColosseTactic();      // raid « L'Horloger »
    if (routine == "bibliothecaire") return makeBibliothecaireTactic();  // raid « L'Horloger »: les Archives Figées
    if (routine == "innomme") return makeInnommeTactic();      // raid « L'Horloger »: l'Innommé
    if (routine == "pelerin") return makePelerinTactic();      // raid « L'Horloger »
    return makePyroclastTactic();
}

std::string BossTactic::wish(Role r) const {
    // The armory (2.75): one power in place of the impulse. The reviver covers its allies down with the
    // decoy; the strikers take the charged shot (the weak points bare); the lure and the runners the triple jump
    // (the high plates, the flank towers).
    switch (r) {
        case Role::Reviver: return "decoy";
        case Role::Striker: return "charge_shot";
        default: return "triple_jump";
    }
}

void BossTactic::readShots(const GameWorld& w, BossView& v) {
    for (const Projectile& pr : w.projectiles()) {
        if (!pr.alive || pr.fromPlayer || pr.reflected) continue;
        if (pr.clip == "shockwave" && std::fabs(pr.vel.y) < 1.0f && pr.gravity == 0.0f) {
            // A shockwave of a slam, running along the floor: jumped as it comes (or the shield).
            Danger d;
            d.kind = Danger::Kind::FloorWave;
            d.floorY = pr.pos.y + 6.0f;
            d.height = pr.radius * 2.0f + 8.0f;
            d.speed = pr.vel.x;
            d.area = {pr.pos.x - pr.radius - 2.0f, d.floorY - d.height, pr.radius * 2.0f + 4.0f, d.height};
            d.shot = true;
            v.dangers.push_back(d);
            continue;
        }
        const float r = pr.radius + 5.0f + pr.explosionRadius * 0.6f;
        // Where it will be over the next half second (its blast around it), one box per sixth — on the arena's time
        // (raid « L'Horloger »: the Jardinier's mad hour speeds its shots up; × 1 everywhere else).
        const float tempo = w.arenaTempo();
        for (int k = 0; k <= 6; ++k) {
            const float real = 0.075f * static_cast<float>(k), t = real * tempo;
            const Vec2 at{pr.pos.x + pr.vel.x * t, pr.pos.y + pr.vel.y * t + 0.5f * pr.gravity * t * t};
            Danger d;
            d.kind = Danger::Kind::Area;
            d.area = {at.x - r, at.y - r, r * 2.0f, r * 2.0f};
            d.in = static_cast<int>(real * static_cast<float>(kSimHz));
            d.last = 11;  // 2.90: until it is in the next box
            d.shot = true;
            d.to = pr.vel;  // a shot: its velocity (the way to leave its path: over it or aside)
            v.dangers.push_back(d);
        }
    }
}

void BossTactic::readBossAttack(const GameWorld& w, const Enemy& b, BossView& v) {
    // 2.90 (the escape): its leap read by its shadow and its time (AttackType::Skyfall below), not under where it rose.
    const bool leapRead = v.plan.escape && b.currentAttack() && b.currentAttack()->type == AttackType::Skyfall;
    if (b.skyborne() && !leapRead) {
        // Out of sight (its leap, its meteor fist): it comes down where its shadow is, under it — never there.
        Danger d;
        d.kind = Danger::Kind::Area;
        d.area = {b.box.x - 40.0f, b.box.y, b.box.w + 80.0f, 2400.0f};
        d.in = kSimHz / 3;
        v.dangers.push_back(d);
    }
    const AttackDef* a = b.currentAttack();
    if (!a || (b.state() != EnemyState::Telegraph && b.state() != EnemyState::Attack)) return;
    const bool striking = b.state() == EnemyState::Attack;
    Danger d;
    d.kind = Danger::Kind::Area;
    d.in = striking ? 0 : kSimHz / 4;
    // 2.90: it hurts until its blow is over (what is left of its wind-up, then of its blow).
    d.last = static_cast<int>(std::ceil((std::max(0.0f, b.stateTimer()) + (striking ? 0.0f : a->active)) * static_cast<float>(kSimHz))) + 6 - d.in;
    d.last = std::max(d.last, kSimHz / 4);
    const Rect box = b.box;
    switch (a->type) {
        case AttackType::Orbit: {
            // Its crown (« Couronne de débris », « Couronne solaire »): fires turning around its centre, their circle
            // widening up to its full radius, then closing — out of that circle, or under the shield as it passes.
            const std::pair<float, float> orb = orbitRadii(*a, box.size(), b.def().scale);
            const float fr = a->projectileRadius > 0.0f ? a->projectileRadius : 8.0f;
            const float r = orb.second + fr + 18.0f;
            const Vec2 c = box.center();
            d.area = {c.x - r, c.y - r, r * 2.0f, r * 2.0f};
            v.dangers.push_back(d);
            break;
        }
        case AttackType::Slam:
        case AttackType::Melee:
        case AttackType::Contact:
        case AttackType::Vortex: {
            // Around it: as far as its reach (a slam's shockwave runs further along the floor: a band).
            // (its orbit of flames: close around it; the shots of a spiral are read as they fly, not as an area)
            const float reach = std::clamp(a->range, 40.0f, 220.0f);
            d.area = box.expanded(reach * 0.6f);
            v.dangers.push_back(d);
            if (a->type == AttackType::Slam) {
                Danger f = d;
                f.area = {box.center().x - reach - box.w * 0.5f, box.bottom() - 40.0f, (reach + box.w * 0.5f) * 2.0f, 44.0f};
                v.dangers.push_back(f);
            }
            break;
        }
        case AttackType::Tracker: {
            // A bump running under the ground toward its target, then a spike where it stops: away from the bump.
            const Vec2 m = b.attackMark();
            d.area = {m.x - 44.0f, m.y - 52.0f, 88.0f, 56.0f};
            d.in = striking ? kSimHz / 6 : kSimHz / 2;
            v.dangers.push_back(d);
            break;
        }
        case AttackType::Cage: {
            // Two walls about to rise on both sides of its target: out from between them before they do.
            const std::vector<Vec2>& p = b.attackPath();
            if (!striking && p.size() >= 2) {
                const float x0 = std::min(p[0].x, p[1].x), x1 = std::max(p[0].x, p[1].x);
                d.area = {x0 - 10.0f, std::min(p[0].y, p[1].y) - 140.0f, x1 - x0 + 20.0f, 144.0f};
                d.in = kSimHz / 3;
                v.dangers.push_back(d);
            }
            break;
        }
        case AttackType::Charge:
        case AttackType::Lunge: {
            // Straight ahead along its floor, as far as its run.
            const float run = std::clamp(a->range * (a->type == AttackType::Charge ? 2.5f : 1.0f), 120.0f, 1400.0f);
            if (v.plan.escape && a->type == AttackType::Charge && a->lungeSpeed > 0.0f) {
                // 2.90 (the escape): its body as it runs, where it will be each twentieth of a second (its speed, up to a fifth
                // faster at its later phases) — not its whole run at once: who is far ahead has the time to get out of its way.
                const float t0 = striking ? 0.0f : std::max(0.0f, b.stateTimer());
                const float left = striking ? std::max(0.0f, b.stateTimer()) : a->active;
                const float lo = a->lungeSpeed, hi = a->lungeSpeed * 1.2f;
                for (float t = 0.0f; t <= left + 0.001f; t += 0.05f) {
                    const float near = std::min(lo * t, run), far = std::min(hi * t, run);
                    const float x0 = b.facing >= 0.0f ? box.x + near : box.x - far;
                    const float x1 = b.facing >= 0.0f ? box.right() + far : box.right() - near;
                    Danger m = d;
                    m.area = {x0 - 4.0f, box.y, x1 - x0 + 8.0f, box.h + 8.0f};
                    m.in = static_cast<int>((t0 + t) * static_cast<float>(kSimHz));
                    m.last = 8;
                    v.dangers.push_back(m);
                }
                break;
            }
            const float x0 = b.facing >= 0.0f ? box.x : box.x - run;
            d.area = {x0, box.y, box.w + run, box.h + 8.0f};
            v.dangers.push_back(d);
            break;
        }
        case AttackType::Ring: {
            // A ring growing from it with one opening (Enemy::ringRadius, ringGapAngle): it reaches each player once.
            Danger r;
            r.kind = Danger::Kind::Ring;
            r.from = b.center();
            r.radius = striking ? b.ringRadius() : std::max(b.box.w, b.box.h) * 0.5f * b.def().scale;
            r.reach = a->radius > 0.0f ? a->radius : 560.0f;
            r.speed = std::max(40.0f, a->projectileSpeed);
            r.gap = b.ringGapAngle();
            r.gapHalf = (a->spread > 0.0f ? a->spread : 50.0f) * 0.5f * 0.0174533f;
            r.in = striking ? 0 : kSimHz / 3;
            r.area = {r.from.x - r.reach, r.from.y - r.reach, r.reach * 2.0f, r.reach * 2.0f};
            v.dangers.push_back(r);
            break;
        }
        case AttackType::Skyfall: {
            // 2.84: its titanic leap — it falls back where its shadow is (it follows its target while it crouches and
            // flies): out of the circle it lands on (its shockwaves are read as they run).
            // 2.87: its landing crushes its whole body widened by its radius on each side (Enemy::landSkyfall), as high
            // as its body (the platforms over its shadow too), not a circle of its radius alone.
            const float r = (a->radius > 0.0f ? a->radius : 26.0f) + 24.0f;
            const Vec2 sh = b.shadow();
            d.area = {sh.x - box.w * 0.5f - r, sh.y - box.h - 6.0f, box.w + r * 2.0f, box.h + 10.0f};
            d.in = kSimHz / 2;
            if (v.plan.escape && striking && !b.skyborne()) break;  // 2.90: landed (its shockwaves are read as they run)
            if (v.plan.escape) {
                // 2.90 (the escape): its leap in time, as a player watches it — crouched (its wind-up), it rises through the
                // platforms over it (1 000 px/s) to over the vault, hangs there (its shadow follows its target, then locks
                // 0,45 s before it falls), falls from there (500 px/s, + 2 800 px/s², at most 1 500 px/s) through every
                // platform over its shadow, and crushes as it lands (one instant: a dash's guard covers it), its body widened.
                const auto fall = [](float dist, float v0) {
                    constexpr float kAcc = 2800.0f, kMax = 1500.0f;
                    if (dist <= 0.0f) return 0.0f;
                    const float tMax = std::max(0.0f, (kMax - v0) / kAcc), dMax = v0 * tMax + 0.5f * kAcc * tMax * tMax;
                    if (dist <= dMax) return (-v0 + std::sqrt(v0 * v0 + 2.0f * kAcc * dist)) / kAcc;
                    return tMax + (dist - dMax) / kMax;
                };
                const std::optional<Rect> ar = w.arenaOf(b);
                const float climb = (ar ? ar->y : sh.y - 1000.0f) - 40.0f;  // the top of its rise (over the vault)
                const float hangTotal = a->duration > 0.0f ? a->duration : 1.1f;
                const float steps = static_cast<float>(kSimHz);
                float wind = 0.0f, rise = 0.0f, hang = hangTotal, from = climb + 20.0f, v0 = 500.0f;
                bool rising = false;
                if (!b.skyborne()) {
                    wind = striking ? 0.0f : std::max(0.0f, b.stateTimer());
                    rise = std::min(1.2f, std::max(0.0f, box.bottom() - climb) / 1000.0f);
                    rising = true;
                } else if (b.outOfSight()) {
                    hang = v.skyLocked >= 0   ? std::max(0.0f, 0.45f - static_cast<float>(v.skyLocked) / steps)
                           : v.skyHang >= 0   ? std::max(0.45f, hangTotal - static_cast<float>(v.skyHang) / steps)
                                              : hangTotal;
                } else if (b.vel.y < 0.0f) {
                    rise = std::min(1.2f, std::max(0.0f, box.bottom() - climb) / 1000.0f);
                    rising = true;
                } else {
                    hang = 0.0f;
                    from = box.bottom();
                    v0 = b.vel.y;
                }
                const float start = wind + rise + hang;  // its fall begins
                const auto bottomAt = [&](float y) { return start + fall(y - from, v0); };  // its feet at height y
                const float land = bottomAt(sh.y);
                d.in = std::max(0, static_cast<int>(land * steps) - 3);
                d.last = 7;
                // Its body falling at its shadow: a band of 64 px is struck from when its feet reach it until its head passes
                // it (or for good, low enough: its body stands there then).
                for (float y = std::max(from, climb); y < sh.y - 1.0f; y += 64.0f) {
                    const float y1 = std::min(y + 64.0f, sh.y);
                    Danger f = d;
                    f.area = {sh.x - box.w * 0.5f - 4.0f, y, box.w + 8.0f, y1 - y};
                    f.in = std::max(0, static_cast<int>(bottomAt(y) * steps) - 3);
                    f.last = static_cast<int>((y1 + box.h >= sh.y ? land + 0.1f : bottomAt(y1 + box.h)) * steps) + 3 - f.in;
                    v.dangers.push_back(f);
                }
                // Rising: through the platforms over it, from where it stands now.
                if (rising)
                    for (float y = box.y - 64.0f; y > climb - 64.0f; y -= 64.0f) {
                        Danger u = d;
                        u.area = {box.center().x - box.w * 0.5f - 4.0f, y, box.w + 8.0f, 64.0f};
                        u.in = std::max(0, static_cast<int>((wind + (box.y - (y + 64.0f)) / 1000.0f) * steps) - 3);
                        u.last = static_cast<int>((64.0f + box.h) / 1000.0f * steps) + 6;
                        v.dangers.push_back(u);
                    }
            } else if (v.skyfallRead) {
                // 2.89 (fight plan): when it lands, as a player sees it: its shadow following its target (a second at least), held
                // still (half a second to a second: GolemAttacks' lock, then its fall), its fall (its speed, the floor under it).
                if (b.outOfSight()) d.in = b.shadowLocked() ? kSimHz / 2 : kSimHz;
                else if (b.skyborne() && b.vel.y > 0.0f) {
                    const float dy = std::max(0.0f, sh.y - b.box.bottom()), v0 = b.vel.y, acc = 2800.0f;
                    d.in = static_cast<int>((-v0 + std::sqrt(v0 * v0 + 2.0f * acc * dy)) / acc * static_cast<float>(kSimHz));
                } else if (b.skyborne()) d.in = 2 * kSimHz;
            }
            v.dangers.push_back(d);
            break;
        }
        case AttackType::Spiral: break;  // its shots, read as they fly
        case AttackType::Rain:
        case AttackType::Eruption:
            // Its impact points marked during its wind-up (a column over each, the shots fall or burst there).
            if (!striking)
                for (const Vec2& t : b.telegraphTargets()) {
                    Danger e;
                    e.kind = Danger::Kind::Area;
                    e.area = {t.x - 26.0f, t.y - 80.0f, 52.0f, 84.0f};
                    e.in = kSimHz / 3;
                    v.dangers.push_back(e);
                }
            break;
        case AttackType::Laser: {
            // A beam from its eye toward the player nearest to it (its target), as long as its reach.
            const Vec2 o = b.attackOrigin();
            int best = -1;
            float bd = 1e30f;
            for (int i = 0; i < w.teamSize(); ++i) {
                if (w.member(i).presence != GameWorld::Presence::Playing || !w.playerAt(i).alive()) continue;
                const float dd = (w.playerAt(i).center() - b.center()).lengthSq();
                if (dd < bd) {
                    bd = dd;
                    best = i;
                }
            }
            if (best < 0) break;
            Vec2 dir = w.playerAt(best).center() - o;
            const float len = dir.length();
            if (len < 1.0f) break;
            dir = dir * (1.0f / len);
            Danger l;
            l.kind = Danger::Kind::Line;
            l.from = o;
            l.to = o + dir * std::max(a->laserLength, len + 60.0f);
            l.width = 26.0f;
            l.in = striking ? 0 : kSimHz / 4;
            if (a->sweepDegrees != 0.0f) {
                // A sweeping beam (Skullmaw's « Regard balayant »): it turns through its whole angle, centred on its
                // target, as long as it is lit — a sector no step aside gets out of. Its shield (2,2 s) raised while it
                // is announced (0,9 s) outlasts its sweep (1,3 s): what a player does.
                l.gap = std::atan2(dir.y, dir.x);
                l.gapHalf = std::fabs(a->sweepDegrees) * 0.5f * 0.0174533f + 0.21f;
                l.reach = a->laserLength + 20.0f;
                if (v.sweepRead) {
                    // 2.87 (fight plan): the beam as it really turns (from where it started, toward its end): the part
                    // still to sweep, how fast — the shield raised as it comes, not at its announce (it fell before its end).
                    const float sweep = a->sweepDegrees * 0.0174533f * b.facing;
                    const float prog = striking && a->active > 0.0f ? std::clamp(1.0f - std::max(0.0f, b.stateTimer()) / a->active, 0.0f, 1.0f) : 0.0f;
                    const float now = b.laserAngle() + sweep * prog, end = b.laserAngle() + sweep;
                    l.angle = now;
                    l.turn = a->active > 0.0f ? sweep / a->active : 0.0f;
                    l.gap = (now + end) * 0.5f;
                    l.gapHalf = std::fabs(end - now) * 0.5f + 0.12f;
                    l.in = striking ? 0 : static_cast<int>(std::max(0.0f, b.stateTimer()) * static_cast<float>(kSimHz));
                    l.to = o + Vec2{std::cos(now), std::sin(now)} * a->laserLength;
                }
            }
            l.area = {std::min(l.from.x, l.to.x) - l.width, std::min(l.from.y, l.to.y) - l.width, std::fabs(l.to.x - l.from.x) + l.width * 2.0f,
                      std::fabs(l.to.y - l.from.y) + l.width * 2.0f};
            v.dangers.push_back(l);
            break;
        }
        default: break;
    }
}

void BossTactic::readAdds(const GameWorld& w, const Enemy& boss, BossView& v, int priority) {
    for (const auto& e : w.enemies()) {
        if (!e->alive() || e->dormant() || e->uid() == boss.uid()) continue;
        bool known = false;
        for (const Target& t : v.targets) known = known || t.uid == e->uid();
        if (known) continue;
        // Its creatures near the fight (not a weak point nor a piece of its mechanism: those are named).
        if ((e->center() - boss.center()).lengthSq() > 1400.0f * 1400.0f) continue;
        if (e->def().contactDamage <= 0 && e->def().attacks.empty()) continue;  // a stuck piece, harmless
        Target t;
        t.uid = e->uid();
        t.want = 1;
        t.priority = priority;
        t.melee = !e->def().isBoss;
        t.label = e->def().name;
        v.targets.push_back(t);
    }
}

void BossTactic::readCommon(const RaidRun& run, BossView& v, bool vents) {
    const GameWorld& w = run.world();
    const Gigaboss& gb = run.gigaboss();
    const Enemy* boss = gb.boss(w);
    v.exposed = gb.stage() == Gigaboss::Stage::Exposed;
    v.bodyTakesDamage = gb.stage() != Gigaboss::Stage::Carapace;
    // Its fists (marks under the players): the column each one falls on, the seat it was aimed at.
    for (const auto& f : gb.fists()) {
        Danger d;
        d.kind = Danger::Kind::Area;
        d.area = gb.fistColumn(f).expanded(4.0f);
        d.in = std::max(0, f.left);
        d.last = f.left + kSimHz / 4 + 2 - d.in;  // 2.90: it strikes for a quarter of a second
        v.dangers.push_back(d);
    }
    // Its vents' jets (announced, then throwing).
    for (int k = 0; k < static_cast<int>(gb.vents().size()); ++k)
        if (gb.jetWarning(k) || gb.jetting(k)) {
            const Rect vr = gb.vents()[static_cast<size_t>(k)].area;
            const float h = gb.rules() ? gb.rules()->jetHeight : 112.0f;
            Danger d;
            d.kind = Danger::Kind::Area;
            d.area = {vr.x - 4.0f, vr.y - h, vr.w + 8.0f, h + vr.h};
            d.in = gb.jetting(k) ? 0 : kSimHz / 2;
            d.last = kSimHz;
            v.dangers.push_back(d);
        }
    // The world's hazards (a boss's blows that last): a flood rising, cracks and rocks marked on the ground,
    // walls, burning clouds, presses about to fall, armed runes, wells pulling.
    const BossHazards& hz = w.hazards();
    for (const auto& fl : hz.floods()) {
        Danger d;
        d.kind = Danger::Kind::Flood;
        const float top = fl.floorY - std::max(fl.level(), fl.age < fl.rise ? fl.height : 0.0f);
        d.area = {fl.left, top, fl.right - fl.left, fl.floorY - top + 8.0f};
        v.dangers.push_back(d);
    }
    for (const auto& c : hz.cracks()) {
        if (c.done()) continue;
        Danger d;
        d.kind = Danger::Kind::Area;
        const float h = std::max(c.height, 40.0f);
        d.area = {c.at.x - c.half - 6.0f, c.at.y - h, c.half * 2.0f + 12.0f, h + 4.0f};
        d.in = std::max(0, static_cast<int>((c.delay - c.age) * static_cast<float>(kSimHz)));
        // 2.90: it bursts for `burst` seconds (a rock: the same, where it lands).
        d.last = std::max(0, static_cast<int>(std::ceil((c.delay + c.burst - c.age) * static_cast<float>(kSimHz)))) - d.in + 3;
        v.dangers.push_back(d);
        // 2.87: a falling rock hurts all the way down from the roof (BossHazards::Crack::rockAt: it speeds up), not only where
        // it lands — the ledges and platforms under it are struck as it passes: its path in bands, each one with the time
        // the stone reaches it.
        if (c.rock && !c.bursting() && c.delay > 0.0f && c.at.y - c.fromY > 80.0f) {
            const float y0 = c.fromY + c.half, y1 = c.at.y - c.half, half = c.half * 0.8f + 8.0f;
            for (float top = c.fromY; top < c.at.y - h; top += 64.0f) {
                const float bottom = std::min(top + 64.0f, c.at.y - h);
                const float kBottom = std::sqrt(std::clamp((bottom + c.half - y0) / std::max(1.0f, y1 - y0), 0.0f, 1.0f));
                if (kBottom * c.delay < c.age) continue;  // already past it
                const float kTop = std::sqrt(std::clamp((top - c.half - y0) / std::max(1.0f, y1 - y0), 0.0f, 1.0f));
                Danger r;
                r.kind = Danger::Kind::Area;
                r.area = {c.at.x - half, top, half * 2.0f, bottom - top + 4.0f};
                r.in = std::max(0, static_cast<int>((kTop * c.delay - c.age) * static_cast<float>(kSimHz)));
                r.last = std::max(0, static_cast<int>(std::ceil((kBottom * c.delay - c.age) * static_cast<float>(kSimHz)))) - r.in + 4;
                v.dangers.push_back(r);
            }
        }
    }
    // 2.90: these last as long as they are there.
    const auto lasting = [&](const Rect& r) {
        Danger d{Danger::Kind::Area, r};
        d.last = 1 << 20;
        v.dangers.push_back(d);
    };
    for (const auto& wl : hz.walls()) lasting(wl.rect.expanded(4.0f));
    for (const auto& cl : hz.clouds()) lasting(cl.current().expanded(4.0f));
    for (const auto& pr : hz.presses())
        if (!pr.safe && !pr.done()) lasting(pr.column().expanded(4.0f));
    for (const auto& r : hz.runes())
        if (r.armed() || r.bursting()) lasting(r.pillar().expanded(4.0f));
    // Its missiles (a reticle that follows a player, locks, then the missile lands): once locked, where it lands.
    for (const auto& m : hz.missiles()) {
        if (!m.locked() || m.done()) continue;
        Danger d;
        d.kind = Danger::Kind::Area;
        d.area = {m.at.x - m.radius - 10.0f, m.at.y - m.radius - 10.0f, m.radius * 2.0f + 20.0f, m.radius * 2.0f + 20.0f};
        d.in = std::max(0, static_cast<int>((m.track + m.flight - m.age) * static_cast<float>(kSimHz)));
        d.last = kSimHz / 3;
        v.dangers.push_back(d);
    }
    // Its jets of steam low along the ground (they hiss, then blast).
    for (const auto& st : hz.steams()) {
        if (st.done() || st.age >= st.warn + st.time) continue;
        Danger d;
        d.kind = Danger::Kind::Area;
        d.area = st.area().expanded(6.0f);
        d.in = st.blasting() ? 0 : std::max(0, static_cast<int>((st.warn - st.age) * static_cast<float>(kSimHz)));
        d.last = static_cast<int>(std::ceil((st.warn + st.time - st.age) * static_cast<float>(kSimHz))) - d.in + 2;
        v.dangers.push_back(d);
    }
    for (const auto& p : hz.pulls()) {
        Danger d;
        d.kind = Danger::Kind::Pull;
        d.from = p.center;
        const float r = std::max(p.core * 2.5f, 60.0f);
        d.area = {p.center.x - r, p.center.y - r, r * 2.0f, r * 2.0f};
        d.width = p.range;
        v.dangers.push_back(d);
    }
    readShots(w, v);
    if (boss && boss->alive()) {
        const size_t first = v.dangers.size();
        readBossAttack(w, *boss, v);
        for (size_t k = first; k < v.dangers.size(); ++k) v.dangers[k].attack = true;
    }
    // Armoured: its vents (the rules' plates), one player on each, held together.
    if (vents && gb.stage() == Gigaboss::Stage::Carapace)
        for (size_t k = 0; k < gb.vents().size(); ++k) {
            const auto& vt = gb.vents()[k];
            // 2.84: closed, it is still held — its player stays on it (it closes again 3 s after it lights): three
            // players each on their own, whatever the order they close in, they are all closed at once within one
            // turn of their cycle (a player who left a closed one to help elsewhere was never back in time).
            Station s;
            s.plate = vt.area;
            s.need = 1;
            s.priority = vt.closed ? 9 : 10;
            s.closed = vt.closed;
            // What it is, as a player names it (its rules' id is not a name).
            const std::string routine = gb.rules() ? gb.rules()->routine : std::string();
            s.label = routine == "dreadfang"      ? "la chaîne"
                      : routine == "voidworm"     ? "le crochet"
                      : routine == "heartbreaker" ? "la côte"
                      : routine == "coeur"        ? "l'artère"
                                                  : "l'évent";
            v.stations.push_back(s);
        }
    // Bare: its weak points first (× 2).
    if (v.exposed)
        for (uint32_t u : gb.weakUids()) {
            const Enemy* e = u ? w.findEnemy(u) : nullptr;
            if (!e || !e->alive()) continue;
            Target t;
            t.uid = u;
            t.want = 2;
            t.priority = 20;
            t.weak = true;
            t.melee = false;
            t.label = e->def().name;
            v.targets.push_back(t);
        }
}

}  // namespace cosmic::raid::bots
