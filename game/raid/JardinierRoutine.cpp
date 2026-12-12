#include "game/raid/JardinierRoutine.h"

#include <algorithm>
#include <cmath>

#include "engine/core/Json.h"
#include "engine/physics/Collision.h"
#include "game/enemies/BossAttackSheet.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/raid/Contributions.h"
#include "game/raid/Gigaboss.h"

namespace cosmic::raid {

namespace {
std::vector<float> floatsOf(const Json& j, std::vector<float> fallback) {
    std::vector<float> out;
    if (j.is_array())
        for (const auto& v : j)
            if (v.is_number()) out.push_back(v.get<float>());
    return out.empty() ? fallback : out;
}
float at(const std::vector<float>& v, int phase, float fallback) {
    return v.empty() ? fallback : v[static_cast<size_t>(std::clamp(phase - 1, 0, static_cast<int>(v.size()) - 1))];
}
Vec2 vecOf(const Json& j, Vec2 fallback) { return j.is_array() && j.size() == 2 ? Vec2{j[0].get<float>(), j[1].get<float>()} : fallback; }
float wrap(float a) {
    while (a > 3.14159265f) a -= 6.2831853f;
    while (a < -3.14159265f) a += 6.2831853f;
    return a;
}
std::string secs(int steps) { return std::to_string(std::max(0, (steps + kSimHz - 1) / kSimHz)) + " s"; }
/// « 1,25 » (the French way: the display writes it the English way when it translates).
std::string num(float v) { return sheetNumber(v, 2); }
constexpr int kBrambleUnit = 1024;  // the brambles' reach in 1/1024 px (whole numbers in its digest)
constexpr int kMaxVines = 24;
const Color kGreen{124, 240, 168, 255};
const Color kLeaf{143, 232, 160, 255};
const Color kGold{255, 210, 122, 255};
const Color kOrange{255, 176, 74, 255};
const Color kRed{255, 120, 100, 255};
const Color kBark{192, 128, 80, 255};
const Color kTime{143, 255, 240, 255};
}  // namespace

int JardinierRoutine::milli(float seconds) const { return std::max(1, steps(seconds)) * kMilli; }

void JardinierRoutine::begin(GameWorld& w, const GigabossRules& r) {
    *this = JardinierRoutine{};
    rules_ = &r;
    const Json& g = r.extra;
    const Json sh = g.value("shears", Json::object());
    reportEvery_ = std::clamp(jget<float>(g, "reportEvery", reportEvery_), 5.0f, 60.0f);
    cutPeriods_ = floatsOf(sh.value("periods", Json()), {9.0f, 8.0f, 7.0f});
    for (float& p : cutPeriods_) p = std::clamp(p, 3.0f, 60.0f);
    cutOpen_ = floatsOf(sh.value("open", Json()), {0.32f, 0.38f, 0.42f});
    for (float& o : cutOpen_) o = std::clamp(o, 0.05f, 1.2f);
    warn_ = std::clamp(jget<float>(sh, "warn", warn_), 0.5f, 4.0f);
    snap_ = std::clamp(jget<float>(sh, "snap", snap_), 0.1f, 1.5f);
    reach_ = std::clamp(jget<float>(sh, "reach", reach_), 200.0f, 4000.0f);
    cutDamage_ = std::clamp(jget<float>(sh, "damage", cutDamage_), 0.0f, 4.0f);
    cutDouble_ = std::clamp(jget<int>(sh, "double", cutDouble_), 1, 9);
    pivot_ = vecOf(sh.value("pivot", Json()), pivot_);
    cutName_ = jstr(sh, "name", cutName_);
    const Json se = g.value("seeds", Json::object());
    seedPeriods_ = floatsOf(se.value("periods", Json()), {12.0f, 10.5f, 9.0f});
    for (float& p : seedPeriods_) p = std::clamp(p, 3.0f, 60.0f);
    grow_ = std::clamp(jget<float>(se, "grow", grow_), 0.5f, 6.0f);
    seedReach_ = std::clamp(jget<float>(se, "reach", seedReach_), 8.0f, 96.0f);
    vineH_ = std::clamp(jget<float>(se, "height", vineH_), 32.0f, 200.0f);
    vineW_ = std::clamp(jget<float>(se, "width", vineW_), 16.0f, 128.0f);
    life_ = std::clamp(jget<float>(se, "life", life_), 1.0f, 30.0f);
    hold_ = std::clamp(jget<float>(se, "hold", hold_), 1.0f, 20.0f);
    every_ = std::clamp(jget<float>(se, "every", every_), 0.5f, 10.0f);
    seedDamage_ = std::clamp(jget<float>(se, "damage", seedDamage_), 0.0f, 4.0f);
    seedFirst_ = std::clamp(jget<float>(se, "first", seedFirst_), 1.0f, 30.0f);
    knotEnemy_ = jstr(se, "enemy", knotEnemy_);
    vineName_ = jstr(se, "name", vineName_);
    const Json br = g.value("brambles", Json::object());
    brambleFrom_ = std::clamp(jget<int>(br, "from", brambleFrom_), 1, 9);
    brambleSpeed_ = floatsOf(br.value("speed", Json()), {0.0f, 12.0f, 15.0f});
    for (float& s : brambleSpeed_) s = std::clamp(s, 0.0f, 200.0f);
    brambleMax_ = std::clamp(jget<float>(br, "max", brambleMax_), 0.0f, 2000.0f);
    brambleH_ = std::clamp(jget<float>(br, "height", brambleH_), 16.0f, 900.0f);
    retreat_ = std::clamp(jget<float>(br, "retreat", retreat_), 10.0f, 2000.0f);
    brambleDamage_ = std::clamp(jget<float>(br, "damage", brambleDamage_), 0.0f, 4.0f);
    left_ = jget<float>(br, "left", r.vents.empty() ? 0.0f : r.vents.front().x - 800.0f);
    right_ = jget<float>(br, "right", left_ + 3200.0f);
    floor_ = jget<float>(br, "floor", 0.0f);
    brambleName_ = jstr(br, "name", brambleName_);
    const Json te = g.value("tempo", Json::object());
    tempoFrom_ = std::clamp(jget<int>(te, "from", tempoFrom_), 1, 9);
    base_ = std::clamp(jget<float>(te, "base", base_), 1.0f, 3.0f);
    surge_ = std::clamp(jget<float>(te, "surge", surge_), base_, 3.0f);
    tempoPeriod_ = std::clamp(jget<float>(te, "period", tempoPeriod_), 6.0f, 120.0f);
    tempoWarnS_ = std::clamp(jget<float>(te, "warn", tempoWarnS_), 0.5f, 10.0f);
    tempoTime_ = std::clamp(jget<float>(te, "time", tempoTime_), 1.0f, 60.0f);
    tempoFirst_ = std::clamp(jget<float>(te, "first", tempoFirst_), 0.0f, 60.0f);
    warnM_ = milli(warn_);
    snapM_ = milli(snap_);
    cutClock_ = milli(5.0f);  // its first cut a few seconds in
    seedClock_ = milli(seedFirst_);
    w.setArenaTempo(1.0f);
}

bool JardinierRoutine::seized(int seat) const {
    return seat >= 0 && std::any_of(vines_.begin(), vines_.end(), [&](const Vine& v) { return !v.gone && v.held == seat; });
}

bool JardinierRoutine::spared(int seat) const { return seized(seat); }

Rect JardinierRoutine::stalk(const Vine& v) const { return {v.at.x - vineW_ * 0.25f, v.at.y - vineH_ + 8.0f, vineW_ * 0.5f, vineH_ - 8.0f}; }

Rect JardinierRoutine::brambleRect(int side) const {
    const float reach = bramble(side);
    if (reach < 1.0f) return {};
    return side == 0 ? Rect{left_, floor_ - brambleH_, reach, brambleH_} : Rect{right_ - reach, floor_ - brambleH_, reach, brambleH_};
}

float JardinierRoutine::cutProgress(const Cut& k) const {
    if (k.t < 0) return 0.0f;
    if (k.t < warnM_) return static_cast<float>(k.t) / static_cast<float>(std::max(1, warnM_));
    return std::clamp(static_cast<float>(k.t - warnM_) / static_cast<float>(std::max(1, snapM_)), 0.0f, 1.0f);
}

float JardinierRoutine::bladeOffset(const Cut& k) const { return snapping(k) || k.t >= warnM_ ? k.half * (1.0f - cutProgress(k)) : k.half; }

int JardinierRoutine::cutIn(const Cut& k) const {
    if (k.t >= warnM_) return 0;
    return (warnM_ - k.t + tempoMilli_ - 1) / std::max(1, tempoMilli_);
}

int JardinierRoutine::growIn(const Vine& v) const {
    if (v.grown) return 0;
    return (milli(grow_) - v.t + tempoMilli_ - 1) / std::max(1, tempoMilli_);
}

void JardinierRoutine::watch(Contributions& c) const {
    // Its knots: whoever breaks one frees a player (a rescue).
    std::vector<uint32_t> knots;
    for (const Vine& v : vines_)
        if (!v.gone && v.knot) knots.push_back(v.knot);
    c.setWatched(knots);
}

// ------------------------------------------------------------------------ the fight
void JardinierRoutine::step(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) {
    const GigabossRules& r = *rules_;
    ticks_ = ticks(g);
    const int ph = phase(g);
    phase_ = ph;
    const bool bare = exposed(g);
    applyShared(w, g, b);
    stepTempo(w, g, b, ph, bare);
    stepCuts(w, c, g, b, ph);
    stepVines(w, c, g, b, ph);
    stepBrambles(w, g, b, ph, bare);
    updateOwn(b);
    if (!b.alive()) return;
    const bool guard = !b.lastStand() && ph >= r.carapaceFrom && ph < r.carapaceUntil && !r.vents.empty();
    if (bare) {
        // Its spring jammed: slumped on the floor, its balance wheel and springs bare.
        b.box = Rect::fromBottomCenter(slumpAt_, b.box.size());
        b.prevBox = b.box;
        b.vel = {0.0f, 0.0f};
        if (exposedStep(g, w, c, b)) return;
        slumped_ = false;
        resetPlates(g);
        if (guard) {
            setArmour(g, true);
            alert(g, "GIGABOSS · Le Jardinier se remonte : son écorce se referme, bloquez de nouveau ses remontoirs !", Danger);
        } else {
            setFight(g);
        }
        return;
    }
    if (!guard) {
        if (armoured(g)) alert(g, "GIGABOSS · Son écorce tombe pour de bon : ses cisailles se déchaînent !", Branch);
        setFight(g);
        return;
    }
    if (!armoured(g)) {
        setArmour(g, true);
        resetPlates(g);
        if (!guardSaid_)
            alert(g, "GIGABOSS · Écorce de ronces : tenez ses " + std::to_string(r.vents.size()) + " remontoirs ensemble (" + num(r.hold) +
                         " s sur chacun) pour bloquer son ressort !",
                  Danger);
        guardSaid_ = true;
    }
    if (holdPlates(g, w, c, b, {"GROUPE · Remontoir bloqué", "GIGABOSS · Un remontoir repart : bloquez-le de nouveau !"})) {
        // Its four keys held together: its spring jams, it slumps on the floor.
        const float half = b.box.w * 0.5f;
        slumpAt_ = {std::clamp(b.box.center().x, left_ + half, right_ - half), floor_ > 0.0f ? floor_ : b.box.bottom()};
        b.box = Rect::fromBottomCenter(slumpAt_, b.box.size());
        b.prevBox = b.box;
        slumped_ = true;
        w.particles().emit("slam_dust", {slumpAt_.x, slumpAt_.y - 4.0f}, 2.5f);
        w.playSound("sounds/story_gong.wav", b.box.center(), 1.0f, 0.8f);
        expose(g, w, c, b,
               "GIGABOSS · Les remontoirs tiennent : son ressort se bloque, le Jardinier s'effondre ! Brisez son balancier et ses ressorts (" +
                   std::to_string(static_cast<int>(std::lround(r.exposed))) + " s) !");
    }
}

// ------------------------------------------------------------------------ « L'heure folle »
void JardinierRoutine::stepTempo(GameWorld& w, Gigaboss& g, Enemy& b, int phase, bool bare) {
    const bool on = phase >= tempoFrom_;
    const bool wasSurging = surging_, wasWarning = tempoWarn_;
    surging_ = tempoWarn_ = false;
    float k = 1.0f;
    if (on && !bare) {
        if (!tempoSaid_) {
            tempoSaid_ = true;
            tempoClock_ = 0;
            alert(g, "GIGABOSS · L'heure folle : le temps de la serre s'accélère (×" + num(base_) +
                         ") ; vous gardez le vôtre, et le Ralenti le freine !",
                  Danger);
        }
        k = base_;
        if (!b.lastStand()) {
            const int first = steps(tempoFirst_), warnS = std::max(1, steps(tempoWarnS_)), timeS = std::max(1, steps(tempoTime_));
            const int period = std::max(warnS + timeS + kSimHz, steps(tempoPeriod_));
            if (tempoClock_ >= first) {
                const int pos = (tempoClock_ - first) % period;
                tempoWarn_ = pos < warnS;
                surging_ = pos >= warnS && pos < warnS + timeS;
            }
            ++tempoClock_;
        }
        if (surging_) k = surge_;
    }
    if (tempoWarn_ && !wasWarning)
        alert(g, "DANGER · Le tic-tac s'emballe : le temps de la serre va filer à ×" + num(surge_) + " !", Danger);
    if (surging_ && !wasSurging) {
        alert(g, "GIGABOSS · Le temps de la serre file à ×" + num(surge_) + " : ses coups, ses tirs, ses lianes et ses ronces vont plus vite !", Danger);
        w.playSound("sounds/story_gong.wav", b.box.center(), 0.9f, 1.25f);
        w.flash({143, 255, 240, 255}, 0.2f);
    }
    if (!surging_ && wasSurging && on && !bare) alert(g, "GIGABOSS · Le temps de la serre ralentit (×" + num(base_) + ").", Group);
    tempoMilli_ = static_cast<int>(std::lround(k * static_cast<float>(kMilli)));
    w.setArenaTempo(k);
    // Its ticking: faster with its tempo, running wild before a surge (heard by everyone in the arena).
    if (!on || bare) {
        tickClock_ = 0;
        return;
    }
    if (--tickClock_ <= 0) {
        float interval = 0.5f / k;
        if (tempoWarn_) interval = 0.14f;
        if (surging_) interval = 0.25f;
        tickClock_ = std::max(6, steps(interval));
        const bool tock = (tocks_++ % 2u) == 1u;
        w.playSound(tock ? "sounds/story_tock.wav" : "sounds/story_tick.wav", b.box.center(), surging_ ? 0.9f : 0.6f, surging_ ? 1.3f : 1.0f);
    }
}

// ------------------------------------------------------------------------ « Coup de cisailles »
void JardinierRoutine::stepCuts(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase) {
    if (cutPeriods_.empty() || b.lastStand() || exposed(g)) {
        cuts_.clear();
        if (exposed(g)) cutClock_ = std::max(cutClock_, milli(3.0f));
        return;
    }
    const std::vector<int> play = playing(w);
    const auto here = [&](int seat) { return std::find(play.begin(), play.end(), seat) != play.end(); };
    const Vec2 hinge{b.box.center().x + pivot_.x * b.facing, b.box.bottom() + pivot_.y};
    cutClock_ -= tempoMilli_;
    if (cutClock_ <= 0 && !play.empty()) {
        cutClock_ = std::max(warnM_ + snapM_ + kMilli, milli(at(cutPeriods_, phase, 9.0f) / std::max(1.0f, b.pressure())));
        const int n = static_cast<int>(play.size());
        const int count = phase >= cutDouble_ && n >= 2 ? 2 : 1;
        for (int k = 0; k < count; ++k) {
            Cut cut;
            cut.seat = play[static_cast<size_t>((cutVolley_ * 3 + k * (n / 2 + 1)) % n)];
            cut.pivot = hinge;
            const Vec2 d = w.playerAt(cut.seat).box.center() - hinge;
            cut.aim = std::atan2(d.y, d.x);
            cut.half = at(cutOpen_, phase, 0.32f);
            cut.t = -k * milli(0.8f);  // the second one opens a moment later, toward another player
            cuts_.push_back(cut);
        }
        ++cutVolley_;
        alert(g, count > 1 ? "DANGER · Double coup de cisailles : sortez des deux coins (au-dessus, au-dessous ou derrière une liane) !"
                           : "DANGER · Coup de cisailles : sortez du coin qu'il ouvre (au-dessus, au-dessous ou derrière une liane) !",
              Danger);
        w.playSound("sounds/slash.wav", hinge, 0.6f, 0.55f);
    }
    for (Cut& k : cuts_) {
        const int before = k.t;
        k.t += tempoMilli_;
        if (before < 0 && k.t >= 0) {
            // A second cut opens: from its hinge now, toward its player now.
            k.pivot = hinge;
            if (here(k.seat)) {
                const Vec2 d = w.playerAt(k.seat).box.center() - hinge;
                k.aim = std::atan2(d.y, d.x);
            }
            w.playSound("sounds/slash.wav", hinge, 0.6f, 0.55f);
        }
        // Its hinge follows its hand while the shears open (it walks, it leaps); the wedge only freezes as they snap.
        if (k.t >= 0 && opening(k)) k.pivot = hinge;
        if (!snapping(k)) continue;
        if (before < warnM_) {
            w.playSound("sounds/slash.wav", k.pivot, 1.0f, 0.8f);
            w.particles().emit("slash_sparks", k.pivot + Vec2{std::cos(k.aim), std::sin(k.aim)} * 120.0f, 1.2f);
            w.shakeAt(k.pivot, 0.25f, &b);  // 2.129: the world's, where the shears snap
        }
        const float off = bladeOffset(k);
        for (int i : play) {
            if ((k.hit >> i) & 1u) continue;
            const Rect pb = w.playerAt(i).box;
            const Vec2 d = pb.center() - k.pivot;
            const float dist = d.length();
            if (dist > reach_ + 12.0f) continue;
            const float margin = std::atan2(std::max(pb.w, pb.h) * 0.5f, std::max(1.0f, dist));
            const float diff = std::fabs(wrap(std::atan2(d.y, d.x) - k.aim));
            if (diff > k.half + margin || diff + margin < off) continue;  // out of its wedge, or its blades not there yet
            // A wall, or the stalk of a vine, between its hinge and them: sheltered.
            if (w.physics().raycast(k.pivot, pb.center()).has_value()) continue;
            bool sheltered = false;
            for (const Vine& v : vines_)
                if (!v.gone && v.grown && Collision::segmentIntersectsRect(k.pivot, pb.center(), stalk(v))) sheltered = true;
            if (sheltered) continue;
            const Vec2 cc = pb.center();
            strike(w, b, {cc.x - 1.0f, cc.y - 1.0f, 2.0f, 2.0f}, cutDamage_, 280.0f, cutName_);
            k.hit |= static_cast<uint8_t>(1u << i);
        }
    }
    // Closed: the vines in its wedge are cut (and whoever they held let go); its player out of it avoided it.
    for (Cut& k : cuts_) {
        if (k.t < warnM_ + snapM_) continue;
        for (Vine& v : vines_) {
            if (v.gone || !v.grown) continue;
            const Vec2 d = stalk(v).center() - k.pivot;
            if (d.length() <= reach_ && std::fabs(wrap(std::atan2(d.y, d.x) - k.aim)) <= k.half &&
                !w.physics().raycast(k.pivot, stalk(v).center()).has_value()) {
                wither(w, v, true);
                watch(c);
            }
        }
        if (here(k.seat) && !((k.hit >> k.seat) & 1u)) c.dodged(k.seat, cutDamage_);
    }
    std::erase_if(cuts_, [&](const Cut& k) { return k.t >= warnM_ + snapM_; });
}

// ------------------------------------------------------------------------ « Semis »
void JardinierRoutine::sow(GameWorld& w, Gigaboss& g, Enemy& b) {
    int sown = 0;
    for (int i : playing(w)) {
        if (seized(i)) continue;
        const Player& p = w.playerAt(i);
        // The surface under them (a jump does not escape the seed: it falls to the ground under them).
        const Vec2 from{p.feet().x, p.feet().y - 2.0f};
        const auto hit = w.physics().raycast(from, from + Vec2{0.0f, 640.0f}, true, ColliderTag::Teammate | ColliderTag::Moving);
        if (!hit) continue;
        Vine v;
        v.at = {from.x, from.y + 640.0f * *hit};
        v.seat = i;
        vines_.push_back(v);
        ++sown;
    }
    ++seedVolley_;
    if (sown > 0) {
        alert(g, "DANGER · Semis : une graine sous chacun, une liane dans " + num(grow_) + " s : ne restez pas dessus !", Danger);
        w.playSound("sounds/thorn_wall.wav", b.box.center(), 0.5f, 1.4f);
        w.particles().emit("spores", b.box.center(), 1.5f);
    }
}

void JardinierRoutine::release(GameWorld& w, Vine& v) {
    if (Enemy* e = v.knot ? w.findEnemy(v.knot) : nullptr; e && e->alive()) e->despawn();
    v.knot = 0;
    v.held = -1;
}

void JardinierRoutine::wither(GameWorld& w, Vine& v, bool burst) {
    release(w, v);
    if (v.collider) w.physics().remove(v.collider);
    v.collider = 0;
    v.gone = true;
    if (burst) {
        w.particles().emit("burrow_dirt", {v.at.x, v.at.y - vineH_ * 0.5f}, 1.2f);
        w.playSound("sounds/slash_hit.wav", {v.at.x, v.at.y - vineH_ * 0.5f}, 0.6f, 0.9f);
    }
}

void JardinierRoutine::stepVines(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase) {
    const GigabossRules& r = *rules_;
    const std::vector<int> play = playing(w);
    const auto here = [&](int seat) { return std::find(play.begin(), play.end(), seat) != play.end(); };
    bool changed = false;
    if (!seedPeriods_.empty() && !b.lastStand() && !exposed(g)) {
        seedClock_ -= tempoMilli_;
        if (seedClock_ <= 0) {
            seedClock_ = std::max(milli(grow_) + kMilli, milli(at(seedPeriods_, phase, 10.0f) / std::max(1.0f, b.pressure())));
            sow(w, g, b);
        }
    }
    const int growM = milli(grow_), lifeM = milli(life_);
    for (Vine& v : vines_) {
        if (v.gone) continue;
        if (!v.grown) {
            v.t += tempoMilli_;
            if (v.t < growM) continue;
            // It bursts into a vine: its top a platform, whoever stands on its seed seized at its foot.
            v.grown = true;
            v.age = 0;
            v.collider = w.physics().add({v.at.x - vineW_ * 0.5f, v.at.y - vineH_, vineW_, 8.0f}, ColliderKind::OneWay, ColliderTag::Moving, nullptr, true);
            w.particles().emit("burrow_dirt", {v.at.x, v.at.y - 6.0f}, 1.4f);
            w.playSound("sounds/thorn_wall.wav", v.at, 0.7f, 1.1f);
            int caught = -1;
            std::vector<int> order;
            if (here(v.seat)) order.push_back(v.seat);
            for (int i : play)
                if (i != v.seat) order.push_back(i);
            for (int i : order) {
                const Vec2 f = w.playerAt(i).feet();
                if (seized(i) || std::fabs(f.x - v.at.x) > seedReach_ || f.y < v.at.y - 40.0f || f.y > v.at.y + 6.0f) continue;
                caught = i;
                break;
            }
            // Its stalk bursting up through whoever is in it.
            const Rect st{v.at.x - vineW_ * 0.3f, v.at.y - vineH_, vineW_ * 0.6f, vineH_};
            DamageInfo d;
            d.amount = seedDamage_;
            d.type = DamageType::Explosion;
            d.source = {v.at.x, v.at.y + 20.0f};
            d.knockback = 240.0f;
            w.hurtPlayersByBoss(st, d, &b, &vineName_);
            if (caught >= 0) {
                v.held = caught;
                v.holdLeft = milli(hold_);
                v.sting = milli(every_);
                if (Enemy* e = w.spawnEnemy(knotEnemy_, v.at, b.facing < 0.0f)) {
                    e->summonedBy = b.uid();
                    e->countsForStats = false;
                    e->scaleHealth((1.0f + r.weakHpPerPlayer * static_cast<float>(std::max(0, scaledFor(g) - 1))) * g.healthScale());
                    v.knot = e->uid();
                }
                changed = true;
                alert(g, "GROUPE · Une liane saisit un joueur : brisez son nœud pour le libérer !", Group);
            } else if (here(v.seat)) {
                c.dodged(v.seat, seedDamage_);
            }
            continue;
        }
        v.age += tempoMilli_;
        if (v.held >= 0) {
            const Enemy* knot = v.knot ? w.findEnemy(v.knot) : nullptr;
            if (v.knot && (!knot || !knot->alive())) {
                const int by = c.brokeWeak(v.knot);
                if (by >= 0 && by != v.held) c.rescue(by);
                v.knot = 0;
                v.held = -1;
                changed = true;
                alert(g, "GROUPE · Le nœud est brisé : le joueur est libéré !", Group);
            } else if (!here(v.held)) {
                release(w, v);
                changed = true;
            } else {
                // Seized: held at its foot, stung now and then, until its knot breaks or it lets go.
                Player& pl = w.playerAt(v.held);
                pl.teleportTo(v.at);
                pl.vel = {0.0f, 0.0f};
                v.sting -= tempoMilli_;
                if (v.sting <= 0) {
                    v.sting = milli(every_);
                    const Vec2 cc = pl.box.center();
                    strike(w, b, {cc.x - 1.0f, cc.y - 1.0f, 2.0f, 2.0f}, seedDamage_, 0.0f, vineName_);
                }
                v.holdLeft -= tempoMilli_;
                if (v.holdLeft <= 0) {
                    release(w, v);
                    changed = true;
                    alert(g, "GROUPE · La liane relâche son prisonnier.", Group);
                }
            }
        }
        if (v.age >= lifeM && v.held < 0) {
            wither(w, v, false);
            changed = true;
        }
    }
    // Too many vines standing: the oldest withers first.
    int standing = 0;
    for (const Vine& v : vines_) standing += !v.gone ? 1 : 0;
    for (Vine& v : vines_) {
        if (standing <= kMaxVines) break;
        if (v.gone || !v.grown || v.held >= 0) continue;
        wither(w, v, false);
        --standing;
        changed = true;
    }
    std::erase_if(vines_, [](const Vine& v) { return v.gone; });
    if (changed) watch(c);
}

// ------------------------------------------------------------------------ « Les ronces »
void JardinierRoutine::stepBrambles(GameWorld& w, Gigaboss& g, Enemy& b, int phase, bool bare) {
    const bool on = phase >= brambleFrom_ && floor_ > 0.0f && right_ > left_;
    if (!on) return;
    if (!bramblesSaid_) {
        bramblesSaid_ = true;
        alert(g, "GIGABOSS · Les ronces envahissent la serre depuis les murs : bloquez son ressort pour les faire reculer !", Danger);
    }
    const int maxU = static_cast<int>(std::lround(brambleMax_ * kBrambleUnit));
    if (bare) {
        // Its spring jammed: they wither back to the walls.
        const int back = static_cast<int>(std::lround(retreat_ * kBrambleUnit / static_cast<float>(kSimHz)));
        for (int& s : bramble_) s = std::max(0, s - back);
    } else if (!b.lastStand()) {
        const float speed = at(brambleSpeed_, phase, 12.0f);
        const int grow = static_cast<int>(std::lround(speed * kBrambleUnit / static_cast<float>(kSimHz) * static_cast<float>(tempoMilli_) / kMilli));
        for (int& s : bramble_) {
            const int before = s / (64 * kBrambleUnit);
            s = std::min(maxU, s + grow);
            if (s / (64 * kBrambleUnit) != before) w.playSound("sounds/thorn_wall.wav", {(&s == &bramble_[0]) ? left_ : right_, floor_}, 0.35f, 0.8f);
        }
    }
    for (int side = 0; side < 2; ++side) {
        const Rect r = brambleRect(side);
        if (r.w < 8.0f) continue;
        DamageInfo d;
        d.amount = brambleDamage_;
        d.type = DamageType::Contact;
        d.source = {side == 0 ? left_ - 40.0f : right_ + 40.0f, r.center().y};  // thrown out of them, toward the middle
        d.knockback = 240.0f;
        d.ignoreShield = true;  // no shield keeps out the thorns one stands in
        d.lasting = true;       // 2.142.2: no red flash
        w.hurtPlayersByBoss(r, d, &b, &brambleName_);
        if (ticks_ % 24 == static_cast<uint32_t>(side * 12))
            w.particles().emit("spores", {side == 0 ? r.right() : r.x, floor_ - brambleH_ * 0.5f}, 0.5f);
    }
}

// ------------------------------------------------------------------------ its shared health (a guardian of the Horloger)
void JardinierRoutine::applyShared(GameWorld& w, Gigaboss& g, Enemy& b) {
    // What the other instances took (validated and summed by the server, RAID_STATE): taken here at this same step on every
    // computer of the instance. Zero in its trial arena and in a test: nothing changes.
    const int others = std::clamp<int>(shared(g).others, 0, kUnits);
    if (others <= applied_) return;
    const int add = others - applied_;
    applied_ = others;
    if (!b.alive() || b.maxHp() <= 0.0f) return;
    float amount = static_cast<float>(add) / static_cast<float>(kUnits) * b.maxHp();
    if (others + own_ >= kUnits) amount = std::max(amount, b.hp());  // its whole health gone for the world: it falls here too
    b.wound(w, amount);
    if (add >= 100)
        alert(g, "MONDE · Les autres groupes arrachent " + std::to_string((add + 50) / 100) + " % de sa vie au Jardinier !", Branch);
    updateOwn(b);
}

void JardinierRoutine::updateOwn(const Enemy& b) {
    if (b.maxHp() <= 0.0f) return;
    const int taken = static_cast<int>(std::lround((1.0f - std::clamp(b.hp() / b.maxHp(), 0.0f, 1.0f)) * static_cast<float>(kUnits)));
    own_ = std::clamp(taken - applied_, own_, kUnits);  // never down (its weak points' wounds included)
}

void JardinierRoutine::fell(GameWorld& w, Gigaboss& g) {
    (void)g;
    own_ = std::clamp(kUnits - applied_, own_, kUnits);  // its fall: the rest of its health, this instance's
    for (Vine& v : vines_)
        if (!v.gone) wither(w, v, true);
    vines_.clear();
    cuts_.clear();
    bramble_[0] = bramble_[1] = 0;
    surging_ = tempoWarn_ = false;
    tempoMilli_ = kMilli;
    w.setArenaTempo(1.0f);
}

uint64_t JardinierRoutine::hash() const {
    uint64_t h = 0x9a4d1e75ULL;
    h = mix(h, (static_cast<uint64_t>(phase_) << 16) | (tempoSaid_ ? 1u : 0u) | (bramblesSaid_ ? 2u : 0u) | (guardSaid_ ? 4u : 0u) |
                   (slumped_ ? 8u : 0u) | (surging_ ? 16u : 0u) | (tempoWarn_ ? 32u : 0u));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(cutClock_)) << 32) | static_cast<uint32_t>(cutVolley_));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(seedClock_)) << 32) | static_cast<uint32_t>(seedVolley_));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(tempoMilli_)) << 32) | static_cast<uint32_t>(tempoClock_));
    h = mix(h, (static_cast<uint64_t>(tocks_) << 32) | static_cast<uint32_t>(tickClock_));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(bramble_[0])) << 32) | static_cast<uint32_t>(bramble_[1]));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(applied_)) << 32) | static_cast<uint32_t>(own_));
    for (const Cut& k : cuts_)
        h = mix(h, (static_cast<uint64_t>(k.seat & 0xFF) << 56) ^ (static_cast<uint64_t>(static_cast<uint32_t>(k.t)) << 16) ^ k.hit ^
                       (static_cast<uint64_t>(std::lround(k.aim * 4096.0f)) << 32) ^ static_cast<uint64_t>(std::lround(k.pivot.x * 4.0f)) ^
                       (static_cast<uint64_t>(std::lround(k.pivot.y * 4.0f)) << 8));
    for (const Vine& v : vines_)
        h = mix(h, (static_cast<uint64_t>(v.seat & 0xFF) << 56) ^ (static_cast<uint64_t>(static_cast<uint32_t>(v.t)) << 24) ^
                       (static_cast<uint64_t>(static_cast<uint32_t>(v.age)) << 4) ^ (v.grown ? 1u : 0u) ^ (static_cast<uint64_t>(v.knot) << 32) ^
                       (static_cast<uint64_t>(v.held + 1) << 48) ^ static_cast<uint64_t>(static_cast<uint32_t>(v.holdLeft)) ^
                       static_cast<uint64_t>(std::lround(v.at.x * 4.0f)) ^ (static_cast<uint64_t>(std::lround(v.at.y * 4.0f)) << 20));
    h = mix(h, static_cast<uint64_t>(std::lround(slumpAt_.x * 4.0f)) ^ (static_cast<uint64_t>(std::lround(slumpAt_.y * 4.0f)) << 24));
    return h;
}

// ------------------------------------------------------------------------ display
void JardinierRoutine::marks(const GameWorld& w, const Gigaboss& g, std::vector<BossMark>& out) const {
    const Enemy* b = g.boss(w);
    if (!b || !b->alive()) return;
    // L'heure folle: the whole greenhouse tinted, its dial over it (its hands turning at its tempo).
    if (tempoMilli_ != kMilli || tempoWarn_) {
        BossMark z;
        z.kind = BossMark::Kind::Zone;
        z.soft = true;
        z.area = {left_, floor_ - 900.0f, right_ - left_, 900.0f};
        z.progress = surging_ ? 0.9f : tempoWarn_ ? 0.6f : 0.3f;
        z.strong = surging_;
        z.color = kTime;
        out.push_back(z);
        BossMark d;
        d.kind = BossMark::Kind::Dial;
        d.area = {b->box.center().x - 60.0f, b->box.y - 150.0f, 120.0f, 120.0f};
        d.width = tempo();
        d.strong = surging_;
        d.progress = tempoWarn_ ? 1.0f : 0.0f;
        d.color = kTime;
        d.label = "×" + num(tempo());
        out.push_back(d);
    }
    // Its brambles, from the walls.
    for (int side = 0; side < 2; ++side) {
        const Rect r = brambleRect(side);
        if (r.w < 2.0f) continue;
        BossMark m;
        m.kind = BossMark::Kind::Clip;
        m.area = r;
        m.clip = "bramble";
        m.width = 48.0f;
        m.strong = true;
        m.flip = side == 1;
        m.color = kBark;
        out.push_back(m);
    }
    // Its seeds (a mark closing as the vine comes), its vines, the knots of those seized.
    for (const Vine& v : vines_) {
        if (v.gone) continue;
        BossMark m;
        if (!v.grown) {
            m.kind = BossMark::Kind::Target;
            // At its player's feet, about their size (its ring under their name, never over the names around).
            m.area = {v.at.x - 11.0f, v.at.y - 22.0f, 22.0f, 22.0f};
            m.progress = std::clamp(static_cast<float>(v.t) / static_cast<float>(std::max(1, milli(grow_))), 0.0f, 1.0f);
            m.strong = m.progress > 0.7f;
            m.clip = "seed";
            m.look = "seed";
            m.color = kLeaf;
            out.push_back(m);
            continue;
        }
        m.kind = BossMark::Kind::Clip;
        m.area = {v.at.x - 24.0f, v.at.y - 144.0f, 48.0f, 144.0f};
        const float young = static_cast<float>(v.age) / static_cast<float>(std::max(1, milli(0.3f)));
        m.clip = young < 1.0f ? "vine_grow" : "vine";
        m.progress = std::clamp(young, 0.0f, 1.0f);
        m.strong = young >= 1.0f;
        m.color = kLeaf;
        out.push_back(m);
        if (v.held >= 0) {
            BossMark k;
            k.kind = BossMark::Kind::Target;
            k.area = {v.at.x - 28.0f, v.at.y - 46.0f, 56.0f, 56.0f};
            k.progress = static_cast<float>(v.holdLeft) / static_cast<float>(std::max(1, milli(hold_)));
            k.strong = true;
            k.color = kGreen;
            k.label = "LIBÉREZ-LE";
            out.push_back(k);
        }
    }
    // Its shears' wedges: announced (tinted, filling), then the blades closing on their middle.
    for (const Cut& k : cuts_) {
        if (k.t < 0) continue;
        BossMark m;
        m.kind = BossMark::Kind::Wedge;
        m.area = {k.pivot.x, k.pivot.y, 0.0f, 0.0f};
        m.to = k.pivot + Vec2{std::cos(k.aim), std::sin(k.aim)} * reach_;
        m.width = snapping(k) ? bladeOffset(k) : k.half;
        m.progress = cutProgress(k);
        m.strong = snapping(k);
        m.color = snapping(k) ? Color{255, 236, 220, 255} : kRed;
        if (opening(k)) m.label = "CISAILLES";
        out.push_back(m);
    }
}

void JardinierRoutine::lines(const GameWorld& w, const Gigaboss& g, std::vector<BossLine>& out) const {
    (void)w;
    const std::string ph = "phase " + std::to_string(std::max(1, g.phase())) + " / 3";
    for (const Vine& v : vines_)
        if (!v.gone && v.held >= 0) {
            out.push_back({"+", "Un allié est saisi par une liane : brisez son nœud (" + secs((v.holdLeft + tempoMilli_ - 1) / std::max(1, tempoMilli_)) + ").",
                           kGreen});
            break;
        }
    if (exposed(g)) {
        out.push_back({std::to_string(static_cast<int>(std::ceil(g.exposedLeft()))) + " s",
                       "Son ressort est bloqué (" + ph + ") : brisez son balancier et ses ressorts · points faibles " +
                           std::to_string(g.weakTotal() - g.weakLeft()) + " / " + std::to_string(g.weakTotal()),
                       kGreen});
    } else if (armoured(g)) {
        out.push_back({std::to_string(g.ventsClosed()) + " / " + std::to_string(g.vents().size()),
                       "Écorce de ronces (" + ph + ") : tenez ses " + std::to_string(g.vents().size()) +
                           " remontoirs ensemble (un chacun) : un remontoir bloqué repart au bout de quelques secondes.",
                       kGold});
    } else {
        out.push_back({"→", "Vaincre le Jardinier · " + ph + " : quittez le coin de ses cisailles, ne restez pas sur une graine.", kOrange});
    }
    for (const Cut& k : cuts_)
        if (k.t >= 0 && opening(k)) {
            out.push_back({secs(cutIn(k)), "Coup de cisailles : sortez du coin (au-dessus, au-dessous ou derrière une liane).", kRed});
            break;
        }
    if (bramble(0) >= 1.0f || bramble(1) >= 1.0f)
        out.push_back({std::to_string(static_cast<int>(std::lround(std::max(bramble(0), bramble(1)) / 16.0f))) + " m",
                       "Les ronces avancent depuis les murs : bloquez son ressort pour les faire reculer.", kBark});
    if (tempoMilli_ != kMilli || tempoWarn_)
        out.push_back({"×" + num(surging_ ? surge_ : tempo()),
                       tempoWarn_ ? std::string("Le tic-tac s'emballe : le temps de la serre va filer plus vite !")
                                  : std::string("L'heure folle : tout va plus vite dans la serre, sauf vous ; le Ralenti la freine."),
                       kTime});
}

void JardinierRoutine::threats(const Gigaboss& g, std::vector<Vec2>& out) const {
    (void)g;
    for (const Cut& k : cuts_)
        if (k.t >= 0) out.push_back(k.pivot + Vec2{std::cos(k.aim), std::sin(k.aim)} * std::min(reach_, 400.0f));
    for (const Vine& v : vines_)
        if (!v.gone && (!v.grown || v.held >= 0)) out.push_back(v.at);
}

void JardinierRoutine::targets(std::vector<uint32_t>& out) const {
    for (const Vine& v : vines_)
        if (!v.gone && v.knot) out.push_back(v.knot);
}

std::unique_ptr<GigabossRoutine> makeJardinierRoutine() { return std::make_unique<JardinierRoutine>(); }

}  // namespace cosmic::raid
