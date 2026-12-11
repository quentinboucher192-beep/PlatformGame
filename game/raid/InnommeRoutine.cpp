#include "game/raid/InnommeRoutine.h"

#include <algorithm>
#include <cmath>

#include "engine/core/Json.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/player/Player.h"
#include "game/raid/Contributions.h"
#include "game/raid/Gigaboss.h"

namespace cosmic::raid {

namespace {
std::string secs(int steps) { return std::to_string(std::max(0, (steps + kSimHz - 1) / kSimHz)) + " s"; }
const Color kNight{184, 200, 255, 255};
const Color kGold{255, 210, 122, 255};
const Color kGreen{124, 240, 168, 255};
const Color kRed{255, 120, 100, 255};
const Color kWorld[6] = {{127, 224, 138, 255}, {159, 246, 255, 255}, {255, 180, 106, 255}, {200, 156, 255, 255}, {216, 220, 230, 255}, {255, 233, 168, 255}};
const char* kJardinierFx = "animations/jardinier_fx.json";
const char* kColosseFx = "animations/colosse_givre_fx.json";
const char* kForgeFx = "animations/forgeron_fourneau_combat.json";
const char* kPelerinFx = "animations/pelerin_fx.json";
const char* kArchivesFx = "animations/bibliothecaire_fx.json";

Rect rectOf(const Json& j) {
    if (!j.is_array() || j.size() != 4) return {};
    return {j[0].get<float>(), j[1].get<float>(), j[2].get<float>(), j[3].get<float>()};
}
std::vector<Rect> rectsOf(const Json& j) {
    std::vector<Rect> out;
    if (j.is_array())
        for (const auto& r : j)
            if (const Rect x = rectOf(r); x.w > 0.0f) out.push_back(x);
    return out;
}
std::vector<Vec2> pointsOf(const Json& j) {
    std::vector<Vec2> out;
    if (j.is_array())
        for (const auto& p : j)
            if (p.is_array() && p.size() == 2) out.push_back({p[0].get<float>(), p[1].get<float>()});
    return out;
}
}  // namespace

const char* InnommeRoutine::lawName(int law) {
    switch (law) {
        case Serre: return "la croissance";
        case Glacier: return "le ralenti";
        case Forge: return "la boucle";
        case Ruines: return "le retour arrière";
        case Archives: return "le figé";
        case Cadran: return "l'instabilité";
        default: return "la dernière seconde";
    }
}

const char* InnommeRoutine::worldName(int law) {
    switch (law) {
        case Serre: return "la Serre d'Avant";
        case Glacier: return "le Glacier de Demain";
        case Forge: return "la Forge en Boucle";
        case Ruines: return "les Ruines d'Aethra";
        case Archives: return "les Archives Figées";
        case Cadran: return "le Cadran Central";
        default: return "l'Échappement";
    }
}

void InnommeRoutine::begin(GameWorld& w, const GigabossRules& r) {
    (void)w;
    *this = InnommeRoutine{};
    rules_ = &r;
    const Json& g = r.extra;
    reportEvery_ = std::clamp(jget<float>(g, "reportEvery", reportEvery_), 5.0f, 60.0f);
    left_ = jget<float>(g, "left", left_);
    right_ = std::max(left_ + 200.0f, jget<float>(g, "right", right_));
    floor_ = jget<float>(g, "floor", floor_);
    top_ = std::min(floor_ - 200.0f, 6.0f * 16.0f);
    if (const Json h = g.value("horloger", Json()); h.is_array() && h.size() == 2) horloger_ = {h[0].get<float>(), h[1].get<float>()};
    const Json law = g.value("law", Json::object());
    cycleS_ = steps(std::clamp(jget<float>(law, "cycle", 30.0f), 10.0f, 120.0f));
    firstS_ = steps(std::clamp(jget<float>(law, "first", 6.0f), 0.0f, 30.0f));
    announceS_ = steps(std::clamp(jget<float>(law, "announce", 4.0f), 1.0f, 10.0f));
    punishDamage_ = std::clamp(jget<float>(law, "punish", 2.0f), 0.0f, 4.0f);
    auto hazard = [&](int k, const Json& j) {
        Hazard& h = hz_[static_cast<size_t>(k)];
        h.every = steps(std::clamp(jget<float>(j, "every", 4.0f), 1.0f, 30.0f));
        h.warn = steps(std::clamp(jget<float>(j, "warn", 1.4f), 0.4f, 6.0f));
        h.width = std::clamp(jget<float>(j, "width", h.width), 24.0f, 800.0f);
        h.height = std::clamp(jget<float>(j, "height", h.height), 24.0f, 1000.0f);
        h.damage = std::clamp(jget<float>(j, "damage", 1.0f), 0.0f, 4.0f);
        h.grow = std::clamp(jget<float>(j, "grow", 0.0f), 0.0f, 200.0f);
        h.slow = std::clamp(jget<float>(j, "slow", 0.5f), 0.2f, 1.0f);
        h.back = std::clamp(jget<float>(j, "back", 8.0f), 1.0f, 15.0f);
        h.count = std::clamp(jget<int>(j, "count", 1), 1, 8);
        h.name = jstr(j, "name", "L'Innommé");
        if (k == Glacier) h.width = h.height = std::clamp(jget<float>(j, "radius", 110.0f), 40.0f, 400.0f) * 2.0f;
        if (k == Archives) h.warn = steps(std::clamp(jget<float>(j, "frozen", 2.0f), 0.5f, 6.0f));
    };
    const Json se = g.value("serre", Json::object()), gl = g.value("glacier", Json::object()), fo = g.value("forge", Json::object()),
               ru = g.value("ruines", Json::object()), ar = g.value("archives", Json::object()), fi = g.value("final", Json::object());
    hazard(Serre, se.value("bramble", Json::object()));
    hazard(Glacier, gl.value("frost", Json::object()));
    hazard(Forge, fo.value("echo", Json::object()));
    hazard(Ruines, ru.value("column", Json::object()));
    hazard(Archives, ar.value("pages", Json::object()));
    hazard(Final, fi.value("erase", Json::object()));
    hz_[Cadran] = hz_[Serre];
    knots_ = std::clamp(jget<int>(se, "knots", knots_), 1, 6);
    knotEnemy_ = jstr(se, "enemy", knotEnemy_);
    hourglasses_ = std::clamp(jget<int>(gl, "hourglasses", hourglasses_), 1, 6);
    glassEnemy_ = jstr(gl, "enemy", glassEnemy_);
    syncS_ = steps(std::clamp(jget<float>(gl, "sync", 2.5f), 0.5f, 10.0f));
    wheelEnemy_ = jstr(fo, "enemy", wheelEnemy_);
    if (const Json s = fo.value("spot", Json()); s.is_array() && s.size() == 2) spot_ = {s[0].get<float>(), s[1].get<float>()};
    pinch_ = std::clamp(jget<float>(fo, "pinch", pinch_), 120.0f, 1200.0f);
    pinchH_ = std::clamp(jget<float>(fo, "height", pinchH_), 60.0f, 900.0f);
    holdS_ = steps(std::clamp(jget<float>(ru, "hold", 2.0f), 0.5f, 10.0f));
    seqLength_ = std::clamp(jget<int>(ar, "length", seqLength_), 1, 6);
    drain_ = std::clamp(jget<float>(fi, "drain", drain_), 1.0f, 100.0f);
    repair_ = std::clamp(jget<float>(fi, "repair", repair_), 1.0f, 100.0f);
    hands_n_ = std::clamp(jget<int>(fi, "hands", hands_n_), 1, 4);
    handEveryS_ = steps(std::clamp(jget<float>(fi, "every", 9.0f), 2.0f, 60.0f));
    handEnemy_ = jstr(fi, "enemy", handEnemy_);
    const Json plates = g.value("plates", Json::object()), spots = g.value("spots", Json::object());
    columns_ = rectsOf(plates.value("colonnes", Json()));
    seals_ = rectsOf(plates.value("sceaux", Json()));
    mechs_ = rectsOf(plates.value("mecanismes", Json()));
    if (mechs_.size() > 4) mechs_.resize(4);
    knotSpots_ = pointsOf(spots.value("noeuds", Json()));
    glassSpots_ = pointsOf(spots.value("sabliers", Json()));
    handSpots_ = pointsOf(spots.value("mains", Json()));
}

int InnommeRoutine::phaseLaw(int phase) const {
    if (phase >= 7 || phase < 1) return Final;
    return phase - 1 < static_cast<int>(order_.size()) ? order_[static_cast<size_t>(phase - 1)] : phase - 1;
}

Vec2 InnommeRoutine::wheelSpot(const Enemy& b) const { return {b.box.center().x + spot_.x * b.facing, b.box.bottom() + spot_.y}; }

std::vector<Vec2> InnommeRoutine::nearest(GameWorld& w, const Enemy& b, const std::vector<Vec2>& spots, int k) const {
    float sum = 0.0f;
    int n = 0;
    for (int i : playing(w)) {
        sum += w.playerAt(i).feet().x;
        ++n;
    }
    const float cx = n > 0 ? sum / static_cast<float>(n) : (left_ + right_) * 0.5f;
    std::vector<size_t> idx(spots.size());
    for (size_t i = 0; i < idx.size(); ++i) idx[i] = i;
    // Never under its body: the spots it covers (and the reach of its brush around it) come last.
    const float bx = b.box.center().x, reach = b.box.w * 0.5f + 200.0f;
    const auto under = [&](size_t i) { return std::fabs(spots[i].x - bx) < reach; };
    std::stable_sort(idx.begin(), idx.end(), [&](size_t p, size_t q) {
        if (under(p) != under(q)) return !under(p);
        return std::fabs(spots[p].x - cx) < std::fabs(spots[q].x - cx);
    });
    idx.resize(std::min<size_t>(idx.size(), static_cast<size_t>(std::max(0, k))));
    std::sort(idx.begin(), idx.end(), [&](size_t a, size_t b) { return spots[a].x < spots[b].x; });
    std::vector<Vec2> out;
    for (size_t i : idx) out.push_back(spots[i]);
    return out;
}

int InnommeRoutine::heldBy(GameWorld& w, const Rect& r) const {
    int bits = 0;
    for (int i : playing(w))
        if (r.intersects(w.playerAt(i).box)) bits |= 1 << i;
    return bits;
}

float InnommeRoutine::columnHold(int k) const {
    if (k < 0 || k >= static_cast<int>(colHold_.size())) return 0.0f;
    return std::clamp(static_cast<float>(colHold_[static_cast<size_t>(k)]) / static_cast<float>(std::max(1, holdS_)), 0.0f, 1.0f);
}

// ------------------------------------------------------------------------ the fight
void InnommeRoutine::step(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) {
    if (order_.empty()) {
        // The order of its phases: the worlds as they were repaired, then those missing in the order of the hours.
        for (int k : g.worldOrder())
            if (k >= 0 && k < 6 && std::find(order_.begin(), order_.end(), k) == order_.end()) order_.push_back(k);
        for (int k = 0; k < 6; ++k)
            if (std::find(order_.begin(), order_.end(), k) == order_.end()) order_.push_back(k);
    }
    applyShared(w, g, b);
    if (!b.alive()) return;
    const int ph = phase(g);
    if (ph != phase_) {
        phase_ = ph;
        if (exposed(g)) setExposedSeconds(g, 0.0f);  // a new law ends the window at once
        enterLaw(w, c, g, b, phaseLaw(ph));
    }
    if (b.lastStand()) {
        // Its last breath: nothing new, its windows closed for good (its fall comes with its last blows).
        clearObjective(w, c);
        stepBlows(w, b);
        return;
    }
    if (exposed(g)) {
        stepBlows(w, b);
        if (exposedStep(g, w, c, b)) return;
        windowOpen_ = false;
        startCycle(w, c, g, b);
        return;
    }
    setArmour(g, true);  // out of time: nothing hurts it out of its windows
    ++cycle_;
    // A trail of where the players stand (la boucle brings it back).
    if (ticks(g) % static_cast<uint32_t>(kSimHz) == 0) {
        std::array<Vec2, 8> now{};
        for (int i = 0; i < std::min(w.teamSize(), 8); ++i) now[static_cast<size_t>(i)] = w.playerAt(i).feet();
        trail_.push_back(now);
        if (trail_.size() > 16) trail_.erase(trail_.begin());
    }
    stepHazard(w, g, b, false);
    stepBlows(w, b);
    if (!objUp_ && cycle_ >= firstS_ && law_ != Final) spawnObjective(w, c, g, b);
    bool done = false;
    if (law_ == Final) {
        stepFinal(w, c, g, b);
        if (cycle_ >= cycleS_) {
            if (!erased_) done = true;
            else {
                startCycle(w, c, g, b);
                return;
            }
        }
    } else if (objUp_) {
        done = stepObjective(w, c, g, b);
    }
    if (done) {
        ++windows_;
        windowOpen_ = true;
        clearObjective(w, c);
        b.freeze(1.5f);
        expose(g, w, c, b,
               law_ == Final ? std::string("GROUPE · L'Horloger retient la montre : l'Innommé est pris dans le temps, frappez-le !")
                             : "GROUPE · " + std::string(lawName(cycleLaw_)) + " retournée contre lui : l'Innommé est pris dans le temps, frappez-le !");
        return;
    }
    if (law_ != Final && !warned_ && cycle_ >= cycleS_ - announceS_) {
        warned_ = true;
        alert(g, "DANGER · Dans " + secs(cycleS_ - cycle_) + ", le temps se venge sur ceux qui n'ont pas rempli l'objectif !", Danger);
    }
    if (law_ != Final && cycle_ >= cycleS_) {
        punish(w, g, b);
        startCycle(w, c, g, b);
    }
}

void InnommeRoutine::enterLaw(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int law) {
    law_ = law;
    clearObjective(w, c);
    blows_.clear();
    hazardCount_ = 0;
    cadranIdx_ = 0;
    if (law == Final) {
        stab_ = {1000, 1000, 1000, 1000};
        hands_ = {};
        handClock_ = steps(3.0f);
        alert(g, "GIGABOSS · La dernière seconde : l'Innommé efface les secondes ! L'Horloger retient la montre de ses quatre bras : protégez les mécanismes.",
              Danger);
    } else {
        alert(g, std::string("GIGABOSS · L'Innommé prend la loi de ") + worldName(law) + " : " + lawName(law) + " !", Danger);
    }
    w.flash({184, 200, 255, 255}, 0.3f);
    w.playSound("sounds/story_gong.wav", b.box.center(), 1.0f, 0.6f);
    startCycle(w, c, g, b);
}

void InnommeRoutine::startCycle(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) {
    (void)b;
    clearObjective(w, c);
    cycle_ = 0;
    warned_ = false;
    erased_ = false;
    ++cycles_;
    if (law_ == Cadran) {
        // L'instabilité: the law changes at each cycle, among the five others (in the order of its phases).
        std::vector<int> others;
        for (int k : order_)
            if (k != Cadran) others.push_back(k);
        cycleLaw_ = others[static_cast<size_t>(cadranIdx_ % static_cast<int>(others.size()))];
        ++cadranIdx_;
        alert(g, std::string("DANGER · L'instabilité : l'aiguille saute, la loi change — ") + lawName(cycleLaw_) + " (" + worldName(cycleLaw_) + ") !", Danger);
    } else {
        cycleLaw_ = law_;
    }
    hazardClock_ = steps(2.0f);
}

void InnommeRoutine::clearObjective(GameWorld& w, Contributions& c) {
    for (uint32_t u : adds_)
        if (Enemy* e = u ? w.findEnemy(u) : nullptr; e && e->alive()) e->despawn();
    adds_.clear();
    for (uint32_t& u : hands_) {
        if (Enemy* e = u ? w.findEnemy(u) : nullptr; e && e->alive()) e->despawn();
        u = 0;
    }
    c.setWatched({});
    objUp_ = false;
    syncLeft_ = glassBroken_ = 0;
    objSpots_.clear();
    colHold_ = {};
    colTogether_ = 0;
    seq_.clear();
    seqDone_ = seqHold_ = 0;
    pinched_ = false;
    need_ = west_ = east_ = 0;
}

uint32_t InnommeRoutine::spawnAdd(GameWorld& w, Gigaboss& g, Enemy& b, const std::string& id, Vec2 at) {
    Enemy* e = w.spawnEnemy(id, at, at.x > b.box.center().x);
    if (!e) return 0;
    e->summonedBy = b.uid();
    e->countsForStats = false;
    e->scaleHealth((1.0f + rules_->weakHpPerPlayer * static_cast<float>(std::max(0, scaledFor(g) - 1))) * g.healthScale());
    w.particles().emit("portal_burst", e->box.center(), 0.8f);
    return e->uid();
}

void InnommeRoutine::spawnObjective(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) {
    objUp_ = true;
    const int n = std::max(1, static_cast<int>(playing(w).size()));
    switch (cycleLaw_) {
        case Serre: {
            // Where the group stands (spread over its side of the arena, never all behind its body).
            objSpots_ = nearest(w, b, knotSpots_, knots_);
            for (const Vec2& at : objSpots_)
                if (uint32_t u = spawnAdd(w, g, b, knotEnemy_, at - Vec2{0.0f, 40.0f})) adds_.push_back(u);
            alert(g, "GROUPE · La croissance : brisez ses " + std::to_string(adds_.size()) + " nœuds de ronces pour ouvrir une fenêtre !", Group);
            break;
        }
        case Glacier: {
            objSpots_ = nearest(w, b, glassSpots_, hourglasses_);
            for (const Vec2& at : objSpots_)
                if (uint32_t u = spawnAdd(w, g, b, glassEnemy_, at)) adds_.push_back(u);
            alert(g, "GROUPE · Le ralenti : brisez ses " + std::to_string(adds_.size()) + " sabliers ensemble (moins de " + secs(syncS_) +
                         " entre le premier et le dernier) !",
                  Group);
            break;
        }
        case Forge: {
            if (uint32_t u = spawnAdd(w, g, b, wheelEnemy_, wheelSpot(b))) adds_.push_back(u);
            wheelFacing_ = b.facing;
            alert(g, "GROUPE · La boucle : son balancier sort dans son dos ; prenez-le en tenaille et brisez-le !", Group);
            break;
        }
        case Ruines: {
            colNeed_ = std::min<int>(static_cast<int>(columns_.size()), n);
            alert(g, "GROUPE · Le retour arrière : tenez " + std::to_string(colNeed_) + " colonnes ensemble pour les relever !", Group);
            break;
        }
        case Archives: {
            // A sequence of seals, chosen by the steps of the fight (never random): shown 1, 2, 3 — lit in that order.
            std::vector<int> pool;
            for (int k = 0; k < static_cast<int>(seals_.size()); ++k) pool.push_back(k);
            const int len = std::min<int>(seqLength_, static_cast<int>(pool.size()));
            for (int k = 0; k < len; ++k) {
                const int pick = static_cast<int>(noise(static_cast<uint32_t>(cycles_ * 31 + k * 7 + phase_)) * static_cast<float>(pool.size())) %
                                 static_cast<int>(pool.size());
                seq_.push_back(pool[static_cast<size_t>(pick)]);
                pool.erase(pool.begin() + pick);
            }
            alert(g, "GROUPE · Le figé : allumez ses " + std::to_string(seq_.size()) + " sceaux dans l'ordre montré (1, 2, 3) !", Group);
            break;
        }
        default: break;
    }
    std::vector<uint32_t> watched = adds_;
    c.setWatched(watched);
}

bool InnommeRoutine::stepObjective(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) {
    const int n = static_cast<int>(playing(w).size());
    switch (cycleLaw_) {
        case Serre: {
            int left = 0;
            for (uint32_t& u : adds_) {
                if (!u) continue;
                const Enemy* e = w.findEnemy(u);
                if (e && e->alive()) {
                    ++left;
                    continue;
                }
                const int by = c.brokeWeak(u);
                if (by >= 0) c.weakPoint(by);
                u = 0;
                w.playSound("sounds/thorn_wall.wav", b.box.center(), 0.6f, 1.2f);
            }
            return !adds_.empty() && left == 0;
        }
        case Glacier: {
            int broken = 0;
            for (uint32_t u : adds_) {
                const Enemy* e = u ? w.findEnemy(u) : nullptr;
                broken += !e || !e->alive() ? 1 : 0;
            }
            if (broken > 0 && glassBroken_ == 0) syncLeft_ = static_cast<int>(static_cast<float>(syncS_) * slack(n));
            glassBroken_ = broken;
            if (broken == static_cast<int>(adds_.size()) && !adds_.empty()) return true;
            if (broken > 0 && --syncLeft_ <= 0) {
                // Too late: the broken hourglasses turn over, whole again.
                alert(g, "GIGABOSS · Trop lent : ses sabliers se retournent, entiers. Brisez-les ensemble !", Danger);
                for (size_t k = 0; k < adds_.size(); ++k) {
                    const Enemy* e = adds_[k] ? w.findEnemy(adds_[k]) : nullptr;
                    if (e && e->alive()) continue;
                    adds_[k] = objSpots_.empty() ? 0u : spawnAdd(w, g, b, glassEnemy_, objSpots_[k % objSpots_.size()]);
                }
                c.setWatched(adds_);
                glassBroken_ = syncLeft_ = 0;
            }
            return false;
        }
        case Forge: {
            pinch(w, b);
            Enemy* e = adds_.empty() || !adds_.front() ? nullptr : w.findEnemy(adds_.front());
            if (e && e->alive()) {
                b.facing = wheelFacing_;  // it does not turn round while its wheel is out
                e->box = Rect::fromBottomCenter(wheelSpot(b), e->box.size());
                e->prevBox = e->box;
                e->vel = {0.0f, 0.0f};
                e->setRaidGuard(!pinched_, 1.0f);
                return false;
            }
            if (!adds_.empty() && adds_.front()) {
                const int by = c.brokeWeak(adds_.front());
                if (by >= 0) c.weakPoint(by);
                adds_.front() = 0;
                w.playSound("sounds/shell_shatter.wav", wheelSpot(b), 1.0f, 0.8f);
                return true;
            }
            return false;
        }
        case Ruines: {
            int held = 0;
            for (size_t k = 0; k < columns_.size() && k < colHold_.size(); ++k) {
                const bool on = heldBy(w, columns_[k]) != 0;
                colHold_[k] = on ? std::min(holdS_, colHold_[k] + 1) : std::max(0, colHold_[k] - 2);
                held += colHold_[k] >= holdS_ ? 1 : 0;
            }
            colNeed_ = std::max(1, std::min<int>(static_cast<int>(columns_.size()), n));
            if (held >= colNeed_) {
                for (size_t k = 0; k < columns_.size(); ++k)
                    if (int bits = heldBy(w, columns_[k]))
                        for (int i = 0; i < 8; ++i)
                            if (bits & (1 << i)) c.vent(i);
                return true;
            }
            return false;
        }
        case Archives: {
            if (seqDone_ >= static_cast<int>(seq_.size())) return !seq_.empty();
            const Rect& r = seals_[static_cast<size_t>(seq_[static_cast<size_t>(seqDone_)])];
            const int bits = heldBy(w, r);
            seqHold_ = bits ? seqHold_ + 1 : 0;
            if (seqHold_ >= steps(0.5f)) {
                for (int i = 0; i < 8; ++i)
                    if (bits & (1 << i)) c.vent(i);
                ++seqDone_;
                seqHold_ = 0;
                w.particles().emit("impulse_ring", {r.center().x, r.y}, 1.0f);
                w.playSound("sounds/story_tock.wav", r.center(), 0.8f, 1.0f + 0.1f * static_cast<float>(seqDone_));
                if (seqDone_ < static_cast<int>(seq_.size()))
                    alert(g, "GROUPE · Sceau " + std::to_string(seqDone_) + " / " + std::to_string(seq_.size()) + " allumé : le suivant !", Group);
            }
            return seqDone_ >= static_cast<int>(seq_.size());
        }
        default: return false;
    }
}

void InnommeRoutine::pinch(GameWorld& w, const Enemy& b) {
    const std::vector<int> play = playing(w);
    const int n = static_cast<int>(play.size());
    need_ = n <= 1 ? 0 : 1;
    west_ = east_ = 0;
    const float cx = b.box.center().x;
    for (int i : play) {
        const Vec2 f = w.playerAt(i).feet();
        if (std::fabs(f.x - cx) > pinch_ || f.y < b.box.bottom() - pinchH_ || f.y > b.box.bottom() + 40.0f) continue;
        if (f.x < cx - 8.0f) ++west_;
        else if (f.x > cx + 8.0f) ++east_;
    }
    pinched_ = west_ >= need_ && east_ >= need_;
}

// ------------------------------------------------------------------------ its laws' dangers
void InnommeRoutine::stepHazard(GameWorld& w, Gigaboss& g, Enemy& b, bool quiet) {
    (void)b;
    if (quiet || --hazardClock_ > 0) return;
    const int law = law_ == Final ? Final : cycleLaw_;
    if (law < 0) return;
    const Hazard& h = hz_[static_cast<size_t>(law)];
    hazardClock_ = std::max(steps(1.0f), static_cast<int>(static_cast<float>(h.every) / std::max(1.0f, b.pressure())));
    const std::vector<int> play = playing(w);
    if (play.empty()) return;
    const int count = law == Archives ? std::min<int>(h.count, static_cast<int>(play.size())) : 1;
    for (int k = 0; k < count; ++k) {
        // The players in turn (never random): who it aims at, at each blow.
        const int seat = play[static_cast<size_t>((hazardCount_ + k) % static_cast<int>(play.size()))];
        const Player& p = w.playerAt(seat);
        Vec2 at = p.feet();
        Blow bl;
        bl.law = law;
        bl.warn = h.warn;
        switch (law) {
            case Serre: {
                const float wd = h.width + h.grow * static_cast<float>(std::min(hazardCount_, 8));  // la croissance: wider at each blow
                bl.area = {at.x - wd * 0.5f, at.y - h.height, wd, h.height};
                break;
            }
            case Glacier: {
                bl.area = {at.x - h.width * 0.5f, at.y - h.height * 0.5f, h.width, h.height * 0.5f + 8.0f};
                // Le ralenti: whoever is in it as it forms is slowed until it strikes.
                for (int i : play)
                    if (bl.area.intersects(w.playerAt(i).box)) w.playerAt(i).applySlow(h.slow, static_cast<float>(h.warn) / static_cast<float>(kSimHz));
                break;
            }
            case Forge: {
                // La boucle: the blow falls where the player stood `back` s before.
                const int back = static_cast<int>(std::lround(h.back));
                if (static_cast<int>(trail_.size()) > back) at = trail_[trail_.size() - 1 - static_cast<size_t>(back)][static_cast<size_t>(seat)];
                bl.area = {at.x - h.width * 0.5f, at.y - h.height, h.width, h.height};
                break;
            }
            case Ruines: bl.area = {at.x - h.width * 0.5f, at.y - h.height, h.width, h.height}; break;
            case Archives: {
                bl.pageY = std::max(top_ + 40.0f, at.y - 300.0f);
                bl.area = {at.x - h.width * 0.5f, bl.pageY, h.width, at.y - bl.pageY + 8.0f};
                break;
            }
            default: bl.area = {at.x - h.width * 0.5f, top_, h.width, floor_ - top_ + 8.0f}; break;  // a second erased
        }
        bl.area.x = std::clamp(bl.area.x, left_ - bl.area.w * 0.5f, right_ - bl.area.w * 0.5f);
        blows_.push_back(bl);
    }
    if (hazardCount_ == 0 || hazardCount_ % 4 == 0) {
        static const char* kWarn[7] = {"DANGER · Les ronces de la croissance poussent sous vos pieds : quittez leurs marques !",
                                       "DANGER · Le givre du ralenti se forme : sortez-en avant qu'il vous fige !",
                                       "DANGER · La boucle : ses coups tombent là où vous étiez il y a quelques secondes !",
                                       "DANGER · Le retour arrière : la marque vient avant le coup, une colonne va jaillir !",
                                       "DANGER · Le figé : des pages suspendues au-dessus de vous tomberont quand la seconde reprendra !",
                                       "DANGER · L'instabilité !",
                                       "DANGER · Une seconde va être effacée : quittez la bande marquée !"};
        alert(g, kWarn[std::clamp(law, 0, 6)], Danger);
    }
    hazardCount_ += count;
}

void InnommeRoutine::stepBlows(GameWorld& w, Enemy& b) {
    for (Blow& bl : blows_) {
        ++bl.t;
        if (bl.struck || bl.t < bl.warn) continue;
        bl.struck = true;
        const Hazard& h = hz_[static_cast<size_t>(std::clamp(bl.law, 0, 6))];
        strike(w, b, bl.area, h.damage, bl.law == Final ? 320.0f : 240.0f, h.name);
        const Vec2 at{bl.area.center().x, bl.area.bottom()};
        w.particles().emit(bl.law == Final ? "boss_phase" : bl.law == Glacier ? "frost_burst" : "slam_dust", at, 1.0f);
        w.playSound(bl.law == Final ? "sounds/shell_shatter.wav" : "sounds/golem_slam.wav", at, 0.6f, bl.law == Final ? 0.6f : 1.3f);
        w.shakeAt(at, bl.law == Final ? 0.5f : 0.25f, &b);
    }
    std::erase_if(blows_, [](const Blow& bl) { return bl.t >= bl.warn + steps(0.35f); });
}

// ------------------------------------------------------------------------ la dernière seconde
void InnommeRoutine::stepFinal(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) {
    const int nm = static_cast<int>(mechs_.size());
    if (nm == 0) return;
    // Its shadow hands come out on the mechanisms in turn.
    if (--handClock_ <= 0) {
        handClock_ = handEveryS_;
        int put = 0;
        for (int k = 0; k < nm && put < hands_n_; ++k) {
            const int m = (handTurn_ + k) % nm;
            const Enemy* e = hands_[static_cast<size_t>(m)] ? w.findEnemy(hands_[static_cast<size_t>(m)]) : nullptr;
            if (e && e->alive()) continue;
            const Vec2 at = m < static_cast<int>(handSpots_.size()) ? handSpots_[static_cast<size_t>(m)] : Vec2{mechs_[static_cast<size_t>(m)].center().x, mechs_[static_cast<size_t>(m)].bottom()};
            hands_[static_cast<size_t>(m)] = spawnAdd(w, g, b, handEnemy_, at);
            ++put;
        }
        handTurn_ = (handTurn_ + hands_n_) % nm;
        if (put > 0) alert(g, "DANGER · Ses mains d'ombre sortent sur " + std::to_string(put) + " mécanisme(s) : brisez-les avant qu'elles les effacent !", Danger);
        std::vector<uint32_t> watched;
        for (uint32_t u : hands_)
            if (u) watched.push_back(u);
        c.setWatched(watched);
    }
    const float per = 1000.0f / static_cast<float>(kSimHz) / 100.0f;  // per mille a step, for 1 % a second
    for (int m = 0; m < nm; ++m) {
        uint32_t& hu = hands_[static_cast<size_t>(m)];
        const Enemy* e = hu ? w.findEnemy(hu) : nullptr;
        if (hu && (!e || !e->alive())) {
            const int by = c.brokeWeak(hu);
            if (by >= 0) c.weakPoint(by);
            hu = 0;
            e = nullptr;
        }
        int& s = stab_[static_cast<size_t>(m)];
        if (e) s -= static_cast<int>(std::lround(drain_ * per));
        else if (heldBy(w, mechs_[static_cast<size_t>(m)])) s = std::min(1000, s + static_cast<int>(std::lround(repair_ * per)));
        if (s <= 0) {
            // A mechanism erased: a second of the watch is lost for everyone.
            erased_ = true;
            s = 500;
            if (Enemy* x = hu ? w.findEnemy(hu) : nullptr; x && x->alive()) x->despawn();
            hu = 0;
            strike(w, b, arena().expanded(200.0f), punishDamage_, 200.0f, "Seconde effacée");
            w.flash({255, 255, 255, 255}, 0.35f);
            w.playSound("sounds/story_gong.wav", mechs_[static_cast<size_t>(m)].center(), 1.0f, 0.5f);
            alert(g, "GIGABOSS · Un mécanisme est effacé : une seconde de la montre disparaît pour tout le monde !", Danger);
        }
    }
}

void InnommeRoutine::punish(GameWorld& w, Gigaboss& g, Enemy& b) {
    ++punished_;
    strike(w, b, arena().expanded(200.0f), punishDamage_, 200.0f, "Le temps se venge");
    w.flash({184, 200, 255, 255}, 0.3f);
    w.playSound("sounds/story_gong.wav", b.box.center(), 1.0f, 0.5f);
    alert(g, "GIGABOSS · Le temps se venge : l'objectif de la loi n'a pas été rempli à temps. Il recommence !", Danger);
}

// ------------------------------------------------------------------------ its shared health
void InnommeRoutine::applyShared(GameWorld& w, Gigaboss& g, Enemy& b) {
    const int others = std::clamp<int>(shared(g).others, 0, kUnits);
    if (others > applied_) {
        const int add = others - applied_;
        applied_ = others;
        if (b.alive() && b.maxHp() > 0.0f) {
            float amount = static_cast<float>(add) / static_cast<float>(kUnits) * b.maxHp();
            if (others + own_ >= kUnits) amount = std::max(amount, b.hp());
            b.wound(w, amount);
            if (add >= 100)
                alert(g, "MONDE · Les autres groupes repoussent l'Innommé de " + std::to_string((add + 50) / 100) + " % !", Branch);
        }
    }
    if (b.maxHp() > 0.0f) {
        const int taken = static_cast<int>(std::lround((1.0f - std::clamp(b.hp() / b.maxHp(), 0.0f, 1.0f)) * static_cast<float>(kUnits)));
        own_ = std::max(own_, std::clamp(taken - applied_, 0, kUnits));
    }
}

void InnommeRoutine::fell(GameWorld& w, Gigaboss& g) {
    (void)g;
    own_ = std::clamp(kUnits - applied_, own_, kUnits);  // pushed back: the rest of its health, this instance's
    for (uint32_t u : adds_)
        if (Enemy* e = u ? w.findEnemy(u) : nullptr; e && e->alive()) e->despawn();
    for (uint32_t u : hands_)
        if (Enemy* e = u ? w.findEnemy(u) : nullptr; e && e->alive()) e->despawn();
    adds_.clear();
    hands_ = {};
    blows_.clear();
    objUp_ = false;
}

uint64_t InnommeRoutine::hash() const {
    uint64_t h = 0x696e6e6fULL;
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(phase_)) << 48) ^ (static_cast<uint64_t>(static_cast<uint32_t>(law_ + 1)) << 40) ^
                   (static_cast<uint64_t>(static_cast<uint32_t>(cycleLaw_ + 1)) << 32) ^ static_cast<uint32_t>(cycle_));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(hazardClock_)) << 32) ^ static_cast<uint32_t>(hazardCount_));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(cycles_)) << 32) ^ (static_cast<uint64_t>(static_cast<uint32_t>(cadranIdx_)) << 16) ^
                   (objUp_ ? 1u : 0u) ^ (warned_ ? 2u : 0u) ^ (windowOpen_ ? 4u : 0u) ^ (erased_ ? 8u : 0u) ^ (pinched_ ? 16u : 0u));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(windows_)) << 32) ^ static_cast<uint32_t>(punished_));
    for (int k : order_) h = mix(h, static_cast<uint64_t>(k) + 0x40u);
    for (uint32_t u : adds_) h = mix(h, u);
    for (const Vec2& p : objSpots_) h = mix(h, static_cast<uint64_t>(std::lround(p.x * 4.0f)) ^ (static_cast<uint64_t>(std::lround(p.y * 4.0f)) << 24));
    for (const Blow& bl : blows_)
        h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(bl.t)) << 40) ^ (static_cast<uint64_t>(static_cast<uint32_t>(bl.law)) << 32) ^
                       static_cast<uint64_t>(std::lround(bl.area.x * 4.0f)) ^ (static_cast<uint64_t>(std::lround(bl.area.y * 4.0f)) << 20) ^
                       (bl.struck ? 1u : 0u));
    for (const auto& t : trail_)
        for (const Vec2& p : t) h = mix(h, static_cast<uint64_t>(std::lround(p.x * 4.0f)) ^ (static_cast<uint64_t>(std::lround(p.y * 4.0f)) << 24));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(need_)) << 16) ^ (static_cast<uint64_t>(static_cast<uint32_t>(west_)) << 8) ^
                   static_cast<uint32_t>(east_) ^ (wheelFacing_ < 0.0f ? 0x80000000u : 0u));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(syncLeft_)) << 32) ^ static_cast<uint32_t>(glassBroken_));
    for (int v : colHold_) h = mix(h, static_cast<uint32_t>(v));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(colNeed_)) << 32) ^ static_cast<uint32_t>(colTogether_));
    for (int v : seq_) h = mix(h, static_cast<uint32_t>(v) + 0x100u);
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(seqDone_)) << 32) ^ static_cast<uint32_t>(seqHold_));
    for (int v : stab_) h = mix(h, static_cast<uint32_t>(v));
    for (uint32_t u : hands_) h = mix(h, u);
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(handClock_)) << 32) ^ static_cast<uint32_t>(handTurn_));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(applied_)) << 32) | static_cast<uint32_t>(own_));
    return h;
}

// ------------------------------------------------------------------------ display
void InnommeRoutine::marks(const GameWorld& w, const Gigaboss& g, std::vector<BossMark>& out) const {
    // Textures only (its sheet, tools/assetgen/characters/boss_o_innomme.py « innomme_fx », and the sheets of the six guardians
    // whose laws it takes): never a flat shape.
    const Enemy* b = g.boss(w);
    const bool fighting = b && b->alive() && g.engaged();
    // The Horloger: in his workshop (his back to the players, then turned toward them as they come; his window over him once
    // they passed him), over the arena holding the watch in the last seconds.
    if (horloger_.x > 0.0f) {
        float nearest = 1e9f;
        bool past = false;
        for (int i = 0; i < std::min(w.teamSize(), 8); ++i) {
            if (w.coop() && w.member(i).presence != GameWorld::Presence::Playing) continue;
            const Vec2 f = w.playerAt(i).feet();
            nearest = std::min(nearest, std::fabs(f.x - horloger_.x));
            past = past || f.x > horloger_.x + 160.0f;
        }
        const bool holding = fighting && law_ == Final;
        if (!holding) {
            BossMark h;
            h.kind = BossMark::Kind::Clip;
            const bool turned = nearest < 520.0f || g.engaged();
            h.sheet = turned ? "animations/stories/horloger_vieil_homme_profil.json" : "animations/stories/horloger_vieil_homme.json";
            h.clip = turned ? (past ? "tendu" : "tend") : "immobile";
            h.area = turned ? Rect{horloger_.x - 75.0f, horloger_.y - 200.0f, 150.0f, 200.0f} : Rect{horloger_.x - 78.0f, horloger_.y - 184.0f, 156.0f, 184.0f};
            h.flip = true;  // he faces the way the players come from
            h.strong = true;
            out.push_back(h);
            if (past || g.engaged()) {
                BossMark win;
                win.kind = BossMark::Kind::Clip;
                win.area = {horloger_.x - 96.0f, horloger_.y - 420.0f, 192.0f, 128.0f};
                win.clip = "fenetre";
                win.progress = 1.0f;
                win.color = kNight;
                out.push_back(win);
            }
        } else {
            // His four brass arms holding the watch over the arena (the film's drawing: from behind).
            BossMark h;
            h.kind = BossMark::Kind::Clip;
            h.sheet = "animations/stories/horloger_manipule.json";
            h.clip = "travaille";
            const float cx = (left_ + right_) * 0.5f;
            h.area = {cx - 210.0f, top_ + 10.0f, 420.0f, 315.0f};
            h.strong = true;
            h.label = "L'Horloger retient la montre";
            h.color = kGold;
            out.push_back(h);
        }
    }
    if (!fighting) return;
    // The law it holds: its dial over it (the world's sign).
    const int shownLaw = law_ == Final ? -1 : cycleLaw_;
    if (shownLaw >= 0 && !b->lastStand()) {
        BossMark d;
        d.kind = BossMark::Kind::Clip;
        d.area = {b->box.center().x - 48.0f, b->box.y - 96.0f, 96.0f, 64.0f};
        d.clip = "lois";
        d.progress = static_cast<float>(shownLaw) / 5.0f;
        d.color = kWorld[shownLaw];
        d.label = std::string(lawName(shownLaw));
        out.push_back(d);
        if (!exposed(g) && punishIn() <= announceS_) {
            BossMark c;
            c.kind = BossMark::Kind::Dial;
            c.area = {b->box.center().x - 40.0f, b->box.y - 180.0f, 80.0f, 80.0f};
            c.width = 4.0f;
            c.progress = 1.0f;
            c.color = kRed;
            c.label = "Le temps se venge : " + secs(punishIn());
            out.push_back(c);
        }
    }
    // Its laws' blows, announced then striking, in the textures of the guardian whose law it is.
    for (const Blow& bl : blows_) {
        const float k = std::clamp(static_cast<float>(bl.t) / static_cast<float>(std::max(1, bl.warn)), 0.0f, 1.0f);
        BossMark m;
        m.kind = BossMark::Kind::Clip;
        m.progress = k;
        m.color = bl.law >= 0 && bl.law < 6 ? kWorld[bl.law] : kNight;
        const Rect foot{bl.area.x, bl.area.bottom() - 48.0f, bl.area.w, 48.0f};
        switch (bl.law) {
            case Serre:
                m.area = foot;
                m.clip = "marque";
                out.push_back(m);
                if (bl.struck || k > 0.7f) {
                    BossMark v = m;
                    v.sheet = kJardinierFx;
                    v.clip = "bramble";
                    v.area = bl.area;
                    v.width = 48.0f;
                    v.strong = bl.struck;
                    out.push_back(v);
                }
                break;
            case Glacier:
                m.sheet = kColosseFx;
                m.clip = bl.struck ? "flocon_impact" : "ralenti";
                m.area = bl.area;
                m.strong = !bl.struck;
                out.push_back(m);
                break;
            case Forge:
                m.sheet = kForgeFx;
                m.clip = "marque";
                m.area = foot;
                out.push_back(m);
                m.clip = "echo";
                m.area = {bl.area.center().x - 72.0f, bl.area.bottom() - 96.0f, 144.0f, 96.0f};
                out.push_back(m);
                break;
            case Ruines:
                m.sheet = kPelerinFx;
                m.clip = bl.struck ? "colonne" : "marque_envers";
                m.area = bl.struck ? bl.area : Rect{bl.area.center().x - 48.0f, bl.area.bottom() - 72.0f, 96.0f, 72.0f};
                m.progress = bl.struck ? 1.0f : k;
                out.push_back(m);
                break;
            case Archives: {
                m.area = foot;
                m.clip = "marque";
                out.push_back(m);
                BossMark p;
                p.kind = BossMark::Kind::Clip;
                p.sheet = kArchivesFx;
                p.clip = bl.struck ? "page" : "page_figee";
                const float y = bl.struck ? bl.area.bottom() - 64.0f : bl.pageY;
                p.area = {bl.area.center().x - 32.0f, y, 64.0f, 64.0f};
                p.strong = true;
                out.push_back(p);
                break;
            }
            default:
                m.clip = "effacement";
                m.area = bl.area;
                m.width = 96.0f;
                m.progress = bl.struck ? 1.0f : k * 0.6f;
                out.push_back(m);
                break;
        }
    }
    // The objective of the law.
    if (cycleLaw_ == Ruines && objUp_ && !exposed(g))
        for (size_t k = 0; k < columns_.size(); ++k) {
            BossMark m;
            m.kind = BossMark::Kind::Clip;
            m.sheet = kPelerinFx;
            m.clip = "colonne";
            const Rect& r = columns_[k];
            m.area = {r.center().x - 32.0f, r.bottom() - 96.0f, 64.0f, 96.0f};
            m.progress = columnHold(static_cast<int>(k));
            m.color = columnHold(static_cast<int>(k)) >= 1.0f ? kGreen : kGold;
            m.label = "Colonne";
            out.push_back(m);
        }
    if (cycleLaw_ == Archives && objUp_ && !exposed(g))
        for (size_t k = 0; k < seq_.size(); ++k) {
            BossMark m;
            m.kind = BossMark::Kind::Clip;
            m.sheet = kArchivesFx;
            m.clip = "sceau";
            const Rect& r = seals_[static_cast<size_t>(seq_[k])];
            m.area = {r.center().x - 32.0f, r.bottom() - 64.0f, 64.0f, 64.0f};
            m.strong = static_cast<int>(k) < seqDone_;
            m.progress = static_cast<int>(k) == seqDone_ ? 0.5f : 0.0f;
            m.color = static_cast<int>(k) < seqDone_ ? kGreen : static_cast<int>(k) == seqDone_ ? kGold : kNight;
            m.label = std::to_string(k + 1);
            out.push_back(m);
        }
    if (cycleLaw_ == Forge && wheel() && need_ > 0 && !exposed(g)) {
        const float cx = b->box.center().x, fy = b->box.bottom(), half = b->box.w * 0.5f;
        for (int side = 0; side < 2; ++side) {
            const int here = side == 0 ? west_ : east_;
            BossMark z;
            z.kind = BossMark::Kind::Clip;
            z.sheet = kForgeFx;
            z.area = side == 0 ? Rect{cx - pinch_, fy - 64.0f, pinch_ - half, 64.0f} : Rect{cx + half, fy - 64.0f, pinch_ - half, 64.0f};
            z.clip = here >= need_ ? "tenaille_tenue" : "tenaille";
            z.strong = true;
            z.color = here >= need_ ? kGreen : kGold;
            out.push_back(z);
        }
    }
    if (law_ == Final)
        for (size_t k = 0; k < mechs_.size(); ++k) {
            BossMark m;
            m.kind = BossMark::Kind::Clip;
            const Rect& r = mechs_[k];
            m.area = {r.center().x - 48.0f, r.bottom() - 64.0f, 96.0f, 64.0f};
            m.clip = hands_[k] ? "mecanisme_efface" : "mecanisme";
            m.strong = true;
            m.color = stab_[k] > 500 ? kGreen : stab_[k] > 250 ? kGold : kRed;
            m.label = "Mécanisme " + std::to_string((stab_[k] + 5) / 10) + " %";
            out.push_back(m);
        }
}

void InnommeRoutine::lines(const GameWorld& w, const Gigaboss& g, std::vector<BossLine>& out) const {
    (void)w;
    const int ph = std::max(1, g.phase());
    const std::string head = "Repousser l'Innommé · phase " + std::to_string(ph) + " / 7";
    if (law_ == Final) {
        out.push_back({"→", head + " : la dernière seconde.", kNight});
        int worst = 1000;
        for (int s : stab_) worst = std::min(worst, s);
        out.push_back({std::to_string((worst + 5) / 10) + " %",
                       "Brisez ses mains d'ombre et tenez-vous sur les mécanismes : un cycle sans mécanisme effacé ouvre sa fenêtre.",
                       worst > 500 ? kGreen : kGold});
        out.push_back({"✕", "Quittez les bandes marquées : il efface les secondes.", kRed});
        return;
    }
    if (law_ < 0) return;
    out.push_back({"→", head + " : " + lawName(law_) + " (" + worldName(law_) + ").", kWorld[law_]});
    if (exposed(g)) {
        out.push_back({"!", "Fenêtre ouverte : frappez-le maintenant !", kGreen});
        return;
    }
    std::string obj;
    switch (cycleLaw_) {
        case Serre: obj = "Brisez ses nœuds de ronces (" + std::to_string(std::count_if(adds_.begin(), adds_.end(), [](uint32_t u) { return u != 0; })) + " restants)."; break;
        case Glacier: obj = syncLeft_ > 0 ? "Brisez les autres sabliers : " + secs(syncLeft_) + " !" : "Brisez ses sabliers ensemble (moins de " + secs(syncS_) + " d'écart)."; break;
        case Forge:
            obj = need_ > 0 ? "Prenez-le en tenaille (" + std::to_string(west_) + " / 1 à l'ouest, " + std::to_string(east_) + " / 1 à l'est) et brisez son balancier."
                            : "Brisez son balancier.";
            break;
        case Ruines: obj = "Tenez " + std::to_string(colNeed_) + " colonnes ensemble pour les relever."; break;
        case Archives: obj = "Allumez les sceaux dans l'ordre : " + std::to_string(seqDone_) + " / " + std::to_string(seq_.size()) + "."; break;
        default: break;
    }
    if (!objUp_) obj = "L'objectif de la loi arrive : " + secs(firstS_ - cycle_) + ".";
    out.push_back({secs(punishIn()), obj, kGold});
    if (law_ == Cadran) out.push_back({"↺", std::string("L'instabilité : la loi change à chaque cycle (maintenant : ") + lawName(cycleLaw_) + ").", kWorld[Cadran]});
}

void InnommeRoutine::threats(const Gigaboss& g, std::vector<Vec2>& out) const {
    (void)g;
    for (const Blow& bl : blows_)
        if (!bl.struck) out.push_back({bl.area.center().x, bl.area.bottom()});
}

void InnommeRoutine::targets(std::vector<uint32_t>& out) const {
    for (uint32_t u : adds_)
        if (u) out.push_back(u);
    for (uint32_t u : hands_)
        if (u) out.push_back(u);
}

std::unique_ptr<GigabossRoutine> makeInnommeRoutine() { return std::make_unique<InnommeRoutine>(); }

}  // namespace cosmic::raid
