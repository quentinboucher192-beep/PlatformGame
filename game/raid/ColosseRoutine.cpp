#include "game/raid/ColosseRoutine.h"

#include <algorithm>
#include <cmath>

#include "engine/core/Json.h"
#include "engine/physics/Collision.h"
#include "game/enemies/BossAttackSheet.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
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
std::string secs(int steps) { return std::to_string(std::max(0, (steps + kSimHz - 1) / kSimHz)) + " s"; }
/// « 0,5 » (the French way: the display writes it the English way when it translates).
std::string num(float v) { return sheetNumber(v, 2); }
constexpr int kMaxShards = 24;
const Color kIce{159, 246, 255, 255};
const Color kFrost{191, 246, 255, 255};
const Color kWhite{236, 252, 255, 255};
const Color kGold{255, 210, 122, 255};
const Color kOrange{255, 176, 74, 255};
const Color kRed{255, 120, 100, 255};
const Color kTime{143, 220, 255, 255};
}  // namespace

void ColosseRoutine::begin(GameWorld& w, const GigabossRules& r) {
    *this = ColosseRoutine{};
    rules_ = &r;
    const Json& g = r.extra;
    reportEvery_ = std::clamp(jget<float>(g, "reportEvery", reportEvery_), 5.0f, 60.0f);
    const std::vector<float> bounds = floatsOf(g.value("bounds", Json()), {});
    if (bounds.size() == 3) {
        left_ = bounds[0];
        right_ = std::max(bounds[0] + 64.0f, bounds[1]);
        floor_ = bounds[2];
    }
    const Json sh = g.value("shards", Json::object());
    shardPeriods_ = floatsOf(sh.value("periods", Json()), {10.0f, 9.0f, 8.0f});
    for (float& p : shardPeriods_) p = std::clamp(p, 3.0f, 60.0f);
    shardHang_ = floatsOf(sh.value("hang", Json()), {2.2f, 2.0f, 1.8f});
    for (float& h : shardHang_) h = std::clamp(h, 0.4f, 6.0f);
    shardCount_ = floatsOf(sh.value("count", Json()), {1.0f, 1.0f, 2.0f});
    for (float& n : shardCount_) n = std::clamp(n, 1.0f, 3.0f);
    shardForm_ = std::clamp(jget<float>(sh, "form", shardForm_), 0.1f, 3.0f);
    shardSpeed_ = std::clamp(jget<float>(sh, "speed", shardSpeed_), 100.0f, 3000.0f);
    shardDistance_ = std::clamp(jget<float>(sh, "distance", shardDistance_), 80.0f, 1200.0f);
    shardSize_ = std::clamp(jget<float>(sh, "size", shardSize_), 8.0f, 96.0f);
    shardDamage_ = std::clamp(jget<float>(sh, "damage", shardDamage_), 0.0f, 4.0f);
    shardFirst_ = std::clamp(jget<float>(sh, "first", shardFirst_), 1.0f, 30.0f);
    shardName_ = jstr(sh, "name", shardName_);
    const Json br = g.value("breath", Json::object());
    breathPeriods_ = floatsOf(br.value("periods", Json()), {17.0f, 15.0f, 13.0f});
    for (float& p : breathPeriods_) p = std::clamp(p, 4.0f, 90.0f);
    breathCount_ = floatsOf(br.value("count", Json()), {1.0f, 1.0f, 2.0f});
    for (float& n : breathCount_) n = std::clamp(n, 1.0f, 4.0f);
    breathWarn_ = std::clamp(jget<float>(br, "warn", breathWarn_), 0.4f, 6.0f);
    breathLock_ = std::clamp(jget<float>(br, "lock", breathLock_), 0.1f, 3.0f);
    breathRadius_ = std::clamp(jget<float>(br, "radius", breathRadius_), 16.0f, 256.0f);
    breathHold_ = std::clamp(jget<float>(br, "hold", breathHold_), 1.0f, 20.0f);
    breathEvery_ = std::clamp(jget<float>(br, "every", breathEvery_), 0.5f, 10.0f);
    breathDamage_ = std::clamp(jget<float>(br, "damage", breathDamage_), 0.0f, 4.0f);
    breathFirst_ = std::clamp(jget<float>(br, "first", breathFirst_), 1.0f, 60.0f);
    iceEnemy_ = jstr(br, "enemy", iceEnemy_);
    breathName_ = jstr(br, "name", breathName_);
    const Json fl = g.value("flakes", Json::object());
    flakeFrom_ = std::clamp(jget<int>(fl, "from", flakeFrom_), 1, 9);
    flakePeriods_ = floatsOf(fl.value("periods", Json()), {12.0f, 11.0f, 9.5f});
    for (float& p : flakePeriods_) p = std::clamp(p, 3.0f, 60.0f);
    flakeFall_ = std::clamp(jget<float>(fl, "fall", flakeFall_), 0.5f, 10.0f);
    flakeHeightPx_ = std::clamp(jget<float>(fl, "height", flakeHeightPx_), 64.0f, 2000.0f);
    flakeRadius_ = std::clamp(jget<float>(fl, "radius", flakeRadius_), 16.0f, 300.0f);
    flakeDamage_ = std::clamp(jget<float>(fl, "damage", flakeDamage_), 0.0f, 4.0f);
    flakeFirst_ = std::clamp(jget<float>(fl, "first", flakeFirst_), 0.5f, 30.0f);
    flakeName_ = jstr(fl, "name", flakeName_);
    const Json hg = g.value("hourglass", Json::object());
    hgFrom_ = std::clamp(jget<int>(hg, "from", hgFrom_), 1, 9);
    hgPeriod_ = std::clamp(jget<float>(hg, "period", hgPeriod_), 6.0f, 120.0f);
    hgWarn_ = std::clamp(jget<float>(hg, "warn", hgWarn_), 0.5f, 10.0f);
    hgRadius_ = std::clamp(jget<float>(hg, "radius", hgRadius_), 100.0f, 3000.0f);
    hgSlow_ = std::clamp(jget<float>(hg, "slow", hgSlow_), 0.2f, 1.0f);
    hgTime_ = std::clamp(jget<float>(hg, "time", hgTime_), 0.5f, 20.0f);
    hgFirst_ = std::clamp(jget<float>(hg, "first", hgFirst_), 0.0f, 60.0f);
    hgName_ = jstr(hg, "name", hgName_);
    jetH_ = std::clamp(jget<float>(g.value("jet", Json::object()), "height", jetH_), 16.0f, 900.0f);
    formS_ = std::max(1, steps(shardForm_));
    warnS_ = std::max(1, steps(breathWarn_));
    lockS_ = std::max(1, steps(breathLock_));
    fallS_ = std::max(1, steps(flakeFall_));
    hgWarnS_ = std::max(1, steps(hgWarn_));
    hangS_ = std::max(1, steps(at(shardHang_, 1, 2.2f)));
    shardClock_ = steps(shardFirst_);
    breathClock_ = steps(breathFirst_);
    flakeClock_ = steps(flakeFirst_);
    w.setArenaTempo(1.0f);
}

Vec2 ColosseRoutine::mouth(const Enemy& b) const { return {b.box.center().x + b.facing * b.box.w * 0.42f, b.box.y + b.box.h * 0.42f}; }

float ColosseRoutine::flakeHeight(const Flake& f) const {
    return flakeHeightPx_ * (1.0f - std::clamp(static_cast<float>(f.t) / static_cast<float>(std::max(1, fallS_)), 0.0f, 1.0f));
}

int ColosseRoutine::shardsIn() const {
    if (shards_.empty() || shardsFlying()) return 0;
    return std::max(0, formS_ + hangS_ - shards_.front().t);
}

bool ColosseRoutine::frozenSeat(int seat) const {
    return seat >= 0 && std::any_of(frozen_.begin(), frozen_.end(), [&](const Frozen& f) { return f.seat == seat; });
}

bool ColosseRoutine::spared(int seat) const { return frozenSeat(seat); }

void ColosseRoutine::watch(Contributions& c) const {
    // Its blocks of ice: whoever breaks one frees a player (a rescue).
    std::vector<uint32_t> ices;
    for (const Frozen& f : frozen_)
        if (f.ice) ices.push_back(f.ice);
    c.setWatched(ices);
}

// ------------------------------------------------------------------------ the fight
void ColosseRoutine::step(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) {
    const GigabossRules& r = *rules_;
    const int ph = phase(g);
    phase_ = ph;
    const bool bare = exposed(g);
    const bool quiet = bare || b.lastStand() || !b.alive();  // nothing new while it kneels or for its last breath
    applyShared(w, g, b);
    for (int& s : slowed_) s = std::max(0, s - 1);
    stepShards(w, c, g, b, ph, quiet);
    stepBreath(w, c, g, b, ph, quiet);
    stepFrozen(w, c, g, b);
    stepFlakes(w, c, g, b, ph, quiet);
    stepHourglass(w, c, g, b, ph, quiet);
    updateOwn(b);
    if (!b.alive()) return;
    const bool guard = !b.lastStand() && ph >= r.carapaceFrom && ph < r.carapaceUntil && !r.vents.empty();
    if (bare) {
        // The time started again: it kneels on the floor, its hourglass bare.
        b.box = Rect::fromBottomCenter(kneelAt_, b.box.size());
        b.prevBox = b.box;
        b.vel = {0.0f, 0.0f};
        if (exposedStep(g, w, c, b)) return;
        kneeling_ = false;
        resetPlates(g);
        if (guard) {
            setArmour(g, true);
            alert(g, "GIGABOSS · Le givre regagne le Colosse : sa carapace se referme, relancez de nouveau ses balanciers !", Danger);
        } else {
            setFight(g);
        }
        return;
    }
    if (!guard) {
        if (armoured(g)) alert(g, "GIGABOSS · Sa carapace de givre tombe pour de bon : le Colosse se déchaîne !", Branch);
        setFight(g);
        return;
    }
    if (!armoured(g)) {
        setArmour(g, true);
        resetPlates(g);
        if (!guardSaid_)
            alert(g, "GIGABOSS · Carapace de givre : relancez ses " + std::to_string(r.vents.size()) + " balanciers gelés ensemble (" + num(r.hold) +
                         " s sur chacun) !",
                  Danger);
        guardSaid_ = true;
    }
    if (holdPlates(g, w, c, b, {"GROUPE · Balancier relancé", "GIGABOSS · Un balancier se fige de nouveau : relancez-le !"})) {
        // Its four pendulums swing together: the time starts again, its armour bursts, it kneels.
        const float half = b.box.w * 0.5f;
        kneelAt_ = {std::clamp(b.box.center().x, left_ + half, right_ - half), floor_ > 0.0f ? floor_ : b.box.bottom()};
        b.box = Rect::fromBottomCenter(kneelAt_, b.box.size());
        b.prevBox = b.box;
        kneeling_ = true;
        w.particles().emit("ice_burst", {kneelAt_.x, kneelAt_.y - b.box.h * 0.5f}, 2.5f);
        w.playSound("sounds/ice_shatter.wav", b.box.center(), 1.0f, 0.8f);
        expose(g, w, c, b,
               "GIGABOSS · Les balanciers battent ensemble : sa carapace de givre éclate, le Colosse tombe à genoux ! Brisez son sablier (" +
                   std::to_string(static_cast<int>(std::lround(r.exposed))) + " s) !");
    }
}

// ------------------------------------------------------------------------ « Éclats suspendus »
void ColosseRoutine::stepShards(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase, bool quiet) {
    const std::vector<int> play = playing(w);
    if (!quiet && shards_.empty()) {
        if (--shardClock_ <= 0 && !play.empty()) {
            hangS_ = std::max(1, steps(at(shardHang_, phase, 2.0f)));
            shardClock_ = std::max(formS_ + hangS_ + 2 * kSimHz, steps(at(shardPeriods_, phase, 9.0f) / std::max(1.0f, b.pressure())));
            const int each = static_cast<int>(at(shardCount_, phase, 1.0f));
            for (int i : play) {
                const Vec2 target = w.playerAt(i).box.center();
                for (int k = 0; k < each && static_cast<int>(shards_.size()) < kMaxShards; ++k) {
                    // Above it and to a side (a deterministic angle between 20° and 160° over the horizon), inside the arena.
                    const float n = noise(static_cast<uint32_t>(shardVolley_ * 131 + i * 17 + k * 7 + 3));
                    const float side = ((i + k + shardVolley_) % 2 == 0) ? -1.0f : 1.0f;
                    const float ang = -1.5708f + side * (0.35f + 1.0f * n);
                    Vec2 p = target + Vec2{std::cos(ang), std::sin(ang)} * shardDistance_;
                    p.x = std::clamp(p.x, left_ + 40.0f, right_ - 40.0f);
                    if (floor_ > 0.0f) p.y = std::min(p.y, floor_ - 60.0f);
                    Shard s;
                    s.at = p;
                    s.seat = i;
                    const Vec2 d = target - p;
                    const float len = std::max(1.0f, d.length());
                    s.dir = {d.x / len, d.y / len};
                    shards_.push_back(s);
                }
            }
            ++shardVolley_;
            shardHits_ = 0;
            if (!shards_.empty()) {
                alert(g, "DANGER · Éclats suspendus : ils visent où vous êtes et partiront tous ensemble, quittez leur ligne !", Danger);
                w.playSound("sounds/freeze.wav", b.box.center(), 0.7f, 1.1f);
            }
        }
    }
    const int flyAt = formS_ + hangS_;
    const float stepPx = shardSpeed_ / static_cast<float>(kSimHz);
    const float reach = shardDistance_ * 2.6f;
    bool landed = false;
    for (Shard& s : shards_) {
        if (s.gone) continue;
        ++s.t;
        if (s.t == flyAt) w.playSound("sounds/ice_shatter.wav", s.at, 0.35f, 1.5f);
        if (s.t < flyAt) continue;
        const Vec2 from = s.at, to = s.at + s.dir * stepPx;
        // A wall stops it (the ledges one passes through do not).
        float tw = 1.0f;
        if (const auto hit = w.physics().raycast(from, to, false, ColliderTag::Teammate)) tw = *hit;
        const Vec2 end = from + (to - from) * tw;
        for (int i : play) {
            if (frozenSeat(i)) continue;
            const Rect pb = w.playerAt(i).box;
            if (!Collision::segmentIntersectsRect(from, end, pb.expanded(shardSize_ * 0.5f))) continue;
            const Vec2 cc = pb.center();
            strike(w, b, {cc.x - 1.0f, cc.y - 1.0f, 2.0f, 2.0f}, shardDamage_, 200.0f, shardName_);
            s.hit = true;
            if (i < 8) shardHits_ |= static_cast<uint8_t>(1u << i);
            break;
        }
        s.at = end;
        s.flown += stepPx * tw;
        if (s.hit || tw < 1.0f || s.flown >= reach || s.at.x < left_ - 64.0f || s.at.x > right_ + 64.0f) {
            if (!s.hit && s.seat >= 0) c.dodged(s.seat, shardDamage_);
            s.gone = true;
            landed = true;
            w.particles().emit("ice_burst", s.at, 0.6f);
        }
    }
    (void)landed;
    std::erase_if(shards_, [](const Shard& s) { return s.gone; });
}

// ------------------------------------------------------------------------ « Souffle de givre »
void ColosseRoutine::freeze(GameWorld& w, Gigaboss& g, Enemy& b, int seat, Vec2 feet) {
    const GigabossRules& r = *rules_;
    Frozen f;
    f.seat = seat;
    f.at = feet;
    f.left = std::max(1, steps(breathHold_));
    f.sting = std::max(1, steps(breathEvery_));
    if (Enemy* e = w.spawnEnemy(iceEnemy_, feet, b.facing < 0.0f)) {
        e->summonedBy = b.uid();
        e->countsForStats = false;
        e->scaleHealth((1.0f + r.weakHpPerPlayer * static_cast<float>(std::max(0, scaledFor(g) - 1))) * g.healthScale());
        f.ice = e->uid();
    }
    frozen_.push_back(f);
    Player& pl = w.playerAt(seat);
    const Vec2 cc = pl.box.center();
    strike(w, b, {cc.x - 1.0f, cc.y - 1.0f, 2.0f, 2.0f}, breathDamage_, 0.0f, breathName_);
    w.particles().emit("ice_burst", cc, 1.4f);
    w.playSound("sounds/freeze.wav", cc, 0.9f, 0.9f);
    alert(g, "GROUPE · Un joueur est gelé : frappez sa glace pour le libérer !", Group);
}

void ColosseRoutine::stepBreath(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase, bool quiet) {
    const std::vector<int> play = playing(w);
    const auto here = [&](int seat) { return std::find(play.begin(), play.end(), seat) != play.end(); };
    if (!quiet && breaths_.empty() && --breathClock_ <= 0) {
        breathClock_ = std::max(warnS_ + lockS_ + 3 * kSimHz, steps(at(breathPeriods_, phase, 15.0f) / std::max(1.0f, b.pressure())));
        std::vector<int> free;
        for (int i : play)
            if (!frozenSeat(i)) free.push_back(i);
        const int n = static_cast<int>(free.size());
        // Never every player at once: one stays free to break the ice.
        const int count = std::min(static_cast<int>(at(breathCount_, phase, 1.0f)), std::max(0, n - 1));
        for (int k = 0; k < count; ++k) {
            Breath br;
            br.seat = free[static_cast<size_t>((breathVolley_ * 5 + k * (n / 2 + 1)) % n)];
            br.at = w.playerAt(br.seat).box.center();
            if (std::none_of(breaths_.begin(), breaths_.end(), [&](const Breath& o) { return o.seat == br.seat; })) breaths_.push_back(br);
        }
        ++breathVolley_;
        if (!breaths_.empty()) {
            alert(g, breaths_.size() > 1 ? "DANGER · Souffle de givre sur deux joueurs : quittez sa marque dès qu'elle se fige !"
                                         : "DANGER · Souffle de givre : sa marque vous suit, se fige, puis gèle ; quittez-la à temps !",
                  Danger);
            w.playSound("sounds/frost_nova.wav", mouth(b), 0.6f, 0.8f);
        }
    }
    const Vec2 m = mouth(b);
    for (Breath& br : breaths_) {
        ++br.t;
        if (!here(br.seat) || frozenSeat(br.seat)) {
            br.t = 1 << 20;  // its player is gone: it fades
            continue;
        }
        if (br.t < warnS_) br.at = w.playerAt(br.seat).box.center();  // it follows its player, then holds still
        if (br.t != warnS_ + lockS_) continue;
        // It freezes whoever is at its end, with nothing solid between its mouth and them.
        bool caught = false;
        for (int i : play) {
            if (frozenSeat(i)) continue;
            const Player& pl = w.playerAt(i);
            const Vec2 cc = pl.box.center();
            if ((cc - br.at).length() > breathRadius_ + std::max(pl.box.w, pl.box.h) * 0.5f) continue;
            if (w.physics().raycast(m, cc, false, ColliderTag::Teammate | ColliderTag::Moving).has_value()) continue;  // a wall: sheltered
            freeze(w, g, b, i, pl.feet());
            caught = true;
        }
        if (!caught) c.dodged(br.seat, breathDamage_);
        watch(c);
    }
    std::erase_if(breaths_, [&](const Breath& br) { return br.t >= warnS_ + lockS_; });
}

void ColosseRoutine::thaw(GameWorld& w, Frozen& f) {
    if (Enemy* e = f.ice ? w.findEnemy(f.ice) : nullptr; e && e->alive()) e->despawn();
    f.ice = 0;
    f.seat = -1;
}

void ColosseRoutine::stepFrozen(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) {
    const std::vector<int> play = playing(w);
    const auto here = [&](int seat) { return std::find(play.begin(), play.end(), seat) != play.end(); };
    bool changed = false;
    for (Frozen& f : frozen_) {
        if (f.seat < 0) continue;
        const Enemy* ice = f.ice ? w.findEnemy(f.ice) : nullptr;
        if (f.ice && (!ice || !ice->alive())) {
            const int by = c.brokeWeak(f.ice);
            if (by >= 0 && by != f.seat) c.rescue(by);
            f.ice = 0;
            f.seat = -1;
            changed = true;
            w.playSound("sounds/ice_shatter.wav", f.at, 0.8f, 1.0f);
            alert(g, "GROUPE · La glace éclate : le joueur est libéré !", Group);
            continue;
        }
        if (!here(f.seat)) {
            thaw(w, f);
            changed = true;
            continue;
        }
        // Held in the ice, hurt now and then, until its allies break it or it lets go.
        Player& pl = w.playerAt(f.seat);
        pl.teleportTo(f.at);
        pl.vel = {0.0f, 0.0f};
        if (--f.sting <= 0) {
            f.sting = std::max(1, steps(breathEvery_));
            const Vec2 cc = pl.box.center();
            strike(w, b, {cc.x - 1.0f, cc.y - 1.0f, 2.0f, 2.0f}, breathDamage_, 0.0f, breathName_);
        }
        if (--f.left <= 0) {
            thaw(w, f);
            changed = true;
            alert(g, "GROUPE · La glace fond : le joueur gelé est libre.", Group);
        }
    }
    std::erase_if(frozen_, [](const Frozen& f) { return f.seat < 0; });
    if (changed) watch(c);
}

// ------------------------------------------------------------------------ « Flocons géants »
void ColosseRoutine::stepFlakes(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase, bool quiet) {
    if (phase >= flakeFrom_ && !quiet && flakes_.empty()) {
        if (!flakesSaid_) {
            flakesSaid_ = true;
            flakeClock_ = steps(flakeFirst_);
            alert(g, "GIGABOSS · Le givre gagne : des flocons géants tombent au ralenti sur chacun, quittez leur marque !", Danger);
        }
        if (--flakeClock_ <= 0) {
            flakeClock_ = std::max(fallS_ + 2 * kSimHz, steps(at(flakePeriods_, phase, 11.0f) / std::max(1.0f, b.pressure())));
            for (int i : playing(w)) {
                if (frozenSeat(i)) continue;
                const Player& p = w.playerAt(i);
                // The surface under them (a jump does not escape it: it falls onto the ground under them).
                const Vec2 from{p.feet().x, p.feet().y - 2.0f};
                const auto hit = w.physics().raycast(from, from + Vec2{0.0f, 640.0f}, true, ColliderTag::Teammate | ColliderTag::Moving);
                if (!hit) continue;
                Flake f;
                f.at = {from.x, from.y + 640.0f * *hit};
                f.seat = i;
                flakes_.push_back(f);
            }
            ++flakeVolley_;
            flakeHits_ = 0;
            if (!flakes_.empty()) w.playSound("sounds/frost_nova.wav", b.box.center(), 0.5f, 1.3f);
        }
    }
    const std::vector<int> play = playing(w);
    for (Flake& f : flakes_) {
        if (++f.t != fallS_) continue;
        // It crushes the ground under it.
        const Rect area{f.at.x - flakeRadius_, f.at.y - 110.0f, flakeRadius_ * 2.0f, 112.0f};
        bool hurt = false;
        if (f.seat >= 0 && std::find(play.begin(), play.end(), f.seat) != play.end()) hurt = w.playerAt(f.seat).box.intersects(area);
        for (int i : play)
            if (i < 8 && w.playerAt(i).box.intersects(area)) flakeHits_ |= static_cast<uint8_t>(1u << i);
        strike(w, b, area, flakeDamage_, 260.0f, flakeName_);
        w.particles().emit("ice_burst", {f.at.x, f.at.y - 20.0f}, 1.6f);
        w.playSound("sounds/ice_shatter.wav", f.at, 0.7f, 0.7f);
        w.shakeAt(area, 0.2f, &b);  // 2.129: the world's, where the flake falls (weak in a team)
        if (!hurt && f.seat >= 0) c.dodged(f.seat, flakeDamage_);
    }
    std::erase_if(flakes_, [&](const Flake& f) { return f.t >= fallS_ + steps(0.35f); });
}

// ------------------------------------------------------------------------ « Le sablier retourné »
void ColosseRoutine::stepHourglass(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase, bool quiet) {
    (void)c;
    if (phase < hgFrom_) return;
    if (!hgSaid_) {
        hgSaid_ = true;
        hgClock_ = steps(hgFirst_);
        alert(g, "GIGABOSS · Le sablier brisé : le Colosse le retourne, et tout ralentit autour de lui !", Danger);
    }
    if (!turning_) {
        if (quiet || --hgClock_ > 0) return;
        turning_ = true;
        hgT_ = 0;
        ringR_ = hgRadius_;
        alert(g, "DANGER · Il retourne son sablier : sortez du cercle du temps ralenti avant qu'il tombe !", Danger);
        w.playSound("sounds/story_freeze.wav", b.box.center(), 0.9f, 0.8f);
    }
    ++hgT_;
    if (hgT_ < hgWarnS_) {
        ringAt_ = b.box.center();  // the ring follows it while it lifts its hourglass
        return;
    }
    // It turns: whoever is inside is slowed.
    turning_ = false;
    ++hgTurns_;
    hgClock_ = std::max(hgWarnS_ + kSimHz, steps(hgPeriod_ / std::max(1.0f, b.pressure())));
    int caught = 0;
    for (int i : playing(w)) {
        Player& pl = w.playerAt(i);
        const Vec2 d = pl.box.center() - ringAt_;
        // The ring is flattened like its drawing (its height 0,62 of its width).
        const float k = (d.x * d.x) / (ringR_ * ringR_) + (d.y * d.y) / (ringR_ * ringR_ * 0.62f * 0.62f);
        if (k > 1.0f) continue;
        pl.applySlow(hgSlow_, hgTime_);
        if (i >= 0 && i < 8) slowed_[i] = steps(hgTime_);
        ++caught;
    }
    w.flash({191, 246, 255, 255}, 0.25f);
    w.playSound("sounds/story_gong.wav", ringAt_, 0.8f, 0.7f);
    if (caught > 0) alert(g, "GIGABOSS · Le temps ralentit dans son cercle : " + std::to_string(caught) + " joueur(s) ralenti(s) ×" + num(hgSlow_) + " !", Danger);
}

// ------------------------------------------------------------------------ its shared health (a guardian of the Horloger)
void ColosseRoutine::applyShared(GameWorld& w, Gigaboss& g, Enemy& b) {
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
        alert(g, "MONDE · Les autres groupes arrachent " + std::to_string((add + 50) / 100) + " % de sa vie au Colosse de givre !", Branch);
    updateOwn(b);
}

void ColosseRoutine::updateOwn(const Enemy& b) {
    if (b.maxHp() <= 0.0f) return;
    const int taken = static_cast<int>(std::lround((1.0f - std::clamp(b.hp() / b.maxHp(), 0.0f, 1.0f)) * static_cast<float>(kUnits)));
    own_ = std::clamp(taken - applied_, own_, kUnits);  // never down (its weak point's wounds included)
}

void ColosseRoutine::fell(GameWorld& w, Gigaboss& g) {
    (void)g;
    own_ = std::clamp(kUnits - applied_, own_, kUnits);  // its fall: the rest of its health, this instance's
    for (Frozen& f : frozen_)
        if (f.seat >= 0) thaw(w, f);
    frozen_.clear();
    shards_.clear();
    breaths_.clear();
    flakes_.clear();
    turning_ = false;
    w.setArenaTempo(1.0f);
}

uint64_t ColosseRoutine::hash() const {
    uint64_t h = 0xc0105e77ULL;
    h = mix(h, (static_cast<uint64_t>(phase_) << 16) | (flakesSaid_ ? 1u : 0u) | (hgSaid_ ? 2u : 0u) | (guardSaid_ ? 4u : 0u) | (kneeling_ ? 8u : 0u) |
                   (turning_ ? 16u : 0u));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(shardClock_)) << 32) | static_cast<uint32_t>(shardVolley_));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(breathClock_)) << 32) | static_cast<uint32_t>(breathVolley_));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(flakeClock_)) << 32) | static_cast<uint32_t>(flakeVolley_));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(hgClock_)) << 32) | (static_cast<uint64_t>(static_cast<uint32_t>(hgT_)) << 8) |
                   static_cast<uint32_t>(hgTurns_ & 0xFF));
    h = mix(h, static_cast<uint64_t>(std::lround(ringAt_.x * 4.0f)) ^ (static_cast<uint64_t>(std::lround(ringAt_.y * 4.0f)) << 24) ^
                   (static_cast<uint64_t>(hangS_) << 48));
    for (int s : slowed_) h = mix(h, static_cast<uint64_t>(static_cast<uint32_t>(s)));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(applied_)) << 32) | static_cast<uint32_t>(own_));
    h = mix(h, (static_cast<uint64_t>(shardHits_) << 8) | flakeHits_);

    for (const Shard& s : shards_)
        h = mix(h, (static_cast<uint64_t>(s.seat & 0xFF) << 56) ^ (static_cast<uint64_t>(static_cast<uint32_t>(s.t)) << 16) ^ (s.hit ? 1u : 0u) ^
                       static_cast<uint64_t>(std::lround(s.at.x * 4.0f)) ^ (static_cast<uint64_t>(std::lround(s.at.y * 4.0f)) << 24) ^
                       (static_cast<uint64_t>(std::lround(s.dir.x * 4096.0f) & 0xFFFF) << 40));
    for (const Breath& br : breaths_)
        h = mix(h, (static_cast<uint64_t>(br.seat & 0xFF) << 56) ^ (static_cast<uint64_t>(static_cast<uint32_t>(br.t)) << 8) ^
                       static_cast<uint64_t>(std::lround(br.at.x * 4.0f)) ^ (static_cast<uint64_t>(std::lround(br.at.y * 4.0f)) << 28));
    for (const Frozen& f : frozen_)
        h = mix(h, (static_cast<uint64_t>(f.seat & 0xFF) << 56) ^ (static_cast<uint64_t>(f.ice) << 24) ^ static_cast<uint64_t>(static_cast<uint32_t>(f.left)) ^
                       (static_cast<uint64_t>(static_cast<uint32_t>(f.sting)) << 12) ^ static_cast<uint64_t>(std::lround(f.at.x * 4.0f)));
    for (const Flake& f : flakes_)
        h = mix(h, (static_cast<uint64_t>(f.seat & 0xFF) << 56) ^ (static_cast<uint64_t>(static_cast<uint32_t>(f.t)) << 32) ^
                       static_cast<uint64_t>(std::lround(f.at.x * 4.0f)) ^ (static_cast<uint64_t>(std::lround(f.at.y * 4.0f)) << 16));
    h = mix(h, static_cast<uint64_t>(std::lround(kneelAt_.x * 4.0f)) ^ (static_cast<uint64_t>(std::lround(kneelAt_.y * 4.0f)) << 24));
    return h;
}

// ------------------------------------------------------------------------ display
// Every mark is a texture (the owner's rule: no raw shape): its effects sheet (the shards, the flakes, the ice, the ring of
// slowed time) and the sheet of its marks of frost (tools/assetgen/environment/horloger_glace_fx.py: the frost on the ground,
// the ring of frost, the motes of a line, its pendulums, their gust, the frost filling round a pendulum being started).
namespace {
const char* const kMarks = "animations/colosse_givre_marques.json";

BossMark clipMark(const char* sheet, const char* clip, const Rect& area, float progress, bool loop, Color c, const std::string& label = {}) {
    BossMark m;
    m.kind = BossMark::Kind::Clip;
    m.sheet = sheet ? sheet : "";
    m.clip = clip;
    m.area = area;
    m.progress = std::clamp(progress, 0.0f, 1.0f);
    m.strong = loop;
    m.color = c;
    m.label = label;
    return m;
}

/// A dotted line of frost motes from `a` toward `b` (every `step` px), a few of them lit as `progress` comes.
void dotted(std::vector<BossMark>& out, Vec2 a, Vec2 b, float step, float size, Color c) {
    const Vec2 d = b - a;
    const float len = d.length();
    if (len < 1.0f) return;
    const int n = std::clamp(static_cast<int>(len / step), 1, 40);
    for (int i = 1; i <= n; ++i) {
        const Vec2 p = a + d * (static_cast<float>(i) / static_cast<float>(n));
        out.push_back(clipMark(kMarks, "trace", {p.x - size * 0.5f, p.y - size * 0.5f, size, size}, 0.0f, true, c));
    }
}
}  // namespace

void ColosseRoutine::marks(const GameWorld& w, const Gigaboss& g, std::vector<BossMark>& out) const {
    const Enemy* b = g.boss(w);
    if (!b || !b->alive()) return;
    // Its pendulums (the rules' vents): a brass pendulum swinging while the time runs there, caught in its block of ice while it
    // is frozen (its carapace), the frost filling round it as a player starts it, its gust of frost announced then blowing.
    const bool fighting = g.stage() == Gigaboss::Stage::Carapace || g.stage() == Gigaboss::Stage::Exposed;
    for (int k = 0; k < static_cast<int>(g.vents().size()); ++k) {
        const Gigaboss::Vent& v = g.vents()[static_cast<size_t>(k)];
        const float cx = v.area.center().x, bottom = v.area.bottom();
        const Rect place{cx - 40.0f, bottom - 92.0f, 80.0f, 92.0f};
        if (!fighting || v.closed) {
            out.push_back(clipMark(kMarks, "balancier", place, 0.0f, true, kGold));
            continue;
        }
        out.push_back(clipMark(kMarks, "balancier_gele", place, 0.0f, true, kIce));
        if (g.holdRatio(k) > 0.0f) out.push_back(clipMark(kMarks, "jauge", {cx - 26.0f, bottom - 150.0f, 52.0f, 52.0f}, g.holdRatio(k), false, kFrost));
        if (g.jetWarning(k) || g.jetting(k)) {
            BossMark z = clipMark(kMarks, "bise", {cx - 34.0f, bottom - jetH_, 68.0f, jetH_}, g.jetting(k) ? 1.0f : 0.4f, g.jetting(k), kFrost);
            if (g.jetWarning(k)) z.clip = "trace";  // announced: motes of frost rising where it will blow
            out.push_back(z);
        }
    }
    // The ring of slowed time while it lifts its hourglass (it spreads as it comes), then round each player it slowed.
    if (turning_) {
        const float p = static_cast<float>(hgT_) / static_cast<float>(std::max(1, hgWarnS_));
        out.push_back(clipMark(nullptr, "ralenti", {ringAt_.x - ringR_, ringAt_.y - ringR_ * 0.62f, ringR_ * 2.0f, ringR_ * 1.24f}, p, false, kTime));
        out.push_back(clipMark(kMarks, "cible", {ringAt_.x - 40.0f, b->box.y - 110.0f, 80.0f, 80.0f}, p, false, kTime, "SABLIER"));
    }
    for (int i = 0; i < w.teamSize() && i < 8; ++i) {
        if (slowed_[i] <= 0) continue;
        const Rect pb = w.playerAt(i).box;
        out.push_back(clipMark(nullptr, "ralenti", {pb.center().x - 44.0f, pb.bottom() - 40.0f, 88.0f, 56.0f}, 0.0f, true, kTime));
    }
    // Its giant snowflakes: the frost on the ground where each lands (filling as it comes), the flake falling slowly over it,
    // then its crush.
    for (const Flake& f : flakes_) {
        if (f.t < fallS_) {
            const float p = static_cast<float>(f.t) / static_cast<float>(std::max(1, fallS_));
            out.push_back(clipMark(kMarks, "marque_sol", {f.at.x - flakeRadius_ * 1.15f, f.at.y - flakeRadius_ * 0.75f, flakeRadius_ * 2.3f,
                                                          flakeRadius_ * 1.0f},
                                   p, false, kWhite));
            const float s = flakeRadius_ * 1.6f;
            out.push_back(clipMark(nullptr, "flocon", {f.at.x - s * 0.5f, f.at.y - flakeHeight(f) - s, s, s}, 0.0f, true, kWhite));
        } else {
            const float s = flakeRadius_ * 2.0f;
            out.push_back(clipMark(nullptr, "flocon_impact", {f.at.x - s * 0.5f, f.at.y - s, s, s},
                                   static_cast<float>(f.t - fallS_) / static_cast<float>(std::max(1, steps(0.35f))), false, kWhite));
        }
    }
    // Its shards: forming, hanging (motes of frost along their line toward where their player stood), then flying.
    const bool flying = shardsFlying();
    for (const Shard& s : shards_) {
        const float sz = shardSize_ * 1.8f;
        BossMark m = clipMark(nullptr, s.t < formS_ ? "eclat_forme" : flying ? "eclat_vol" : "eclat", {s.at.x - sz * 0.5f, s.at.y - sz * 0.5f, sz, sz},
                              static_cast<float>(s.t) / static_cast<float>(std::max(1, formS_)), s.t >= formS_, kIce);
        m.flip = s.dir.x < 0.0f;
        out.push_back(m);
        if (!flying && s.t >= formS_) dotted(out, s.at, s.at + s.dir * std::min(shardDistance_ * 1.6f, 900.0f), 64.0f, 22.0f, kFrost);
    }
    // Its breath: motes of frost from its mouth to its player (following, then holding still), the ring of frost at its end.
    const Vec2 m0 = mouth(*b);
    for (const Breath& br : breaths_) {
        const float p = static_cast<float>(br.t) / static_cast<float>(std::max(1, warnS_ + lockS_));
        dotted(out, m0, br.at, breathLocked(br) ? 36.0f : 56.0f, breathLocked(br) ? 30.0f : 22.0f, kIce);
        out.push_back(clipMark(kMarks, "cible", {br.at.x - breathRadius_, br.at.y - breathRadius_, breathRadius_ * 2.0f, breathRadius_ * 2.0f}, p, false,
                               kIce, "GEL"));
    }
    // The players held in the ice (their ice is an enemy, drawn as it is): the ring of frost over them, the time left.
    for (const Frozen& f : frozen_)
        out.push_back(clipMark(kMarks, "cible", {f.at.x - 36.0f, f.at.y - 92.0f, 72.0f, 72.0f},
                               static_cast<float>(f.left) / static_cast<float>(std::max(1, steps(breathHold_))), false, kFrost, "LIBÉREZ-LE"));
}

void ColosseRoutine::lines(const GameWorld& w, const Gigaboss& g, std::vector<BossLine>& out) const {
    (void)w;
    const std::string ph = "phase " + std::to_string(std::max(1, g.phase())) + " / 3";
    for (const Frozen& f : frozen_) {
        out.push_back({"+", "Un allié est gelé : frappez sa glace pour le libérer (" + secs(f.left) + ").", kFrost});
        break;
    }
    if (exposed(g)) {
        out.push_back({std::to_string(static_cast<int>(std::ceil(g.exposedLeft()))) + " s",
                       "Le Colosse est à genoux (" + ph + ") : brisez son sablier · points faibles " + std::to_string(g.weakTotal() - g.weakLeft()) +
                           " / " + std::to_string(g.weakTotal()),
                       kFrost});
    } else if (armoured(g)) {
        out.push_back({std::to_string(g.ventsClosed()) + " / " + std::to_string(g.vents().size()),
                       "Carapace de givre (" + ph + ") : relancez ses " + std::to_string(g.vents().size()) +
                           " balanciers ensemble (un chacun) : un balancier relancé se fige de nouveau au bout de quelques secondes.",
                       kGold});
    } else {
        out.push_back({"→", "Vaincre le Colosse de givre · " + ph + " : quittez la ligne de ses éclats, libérez qui il gèle.", kOrange});
    }
    if (!shards_.empty() && !shardsFlying())
        out.push_back({secs(shardsIn()), "Éclats suspendus : ils partiront tous ensemble, quittez leur ligne.", kIce});
    for (const Breath& br : breaths_) {
        out.push_back({secs(breathIn(br)), "Souffle de givre : quittez sa marque dès qu'elle se fige.", kRed});

        break;
    }
    if (!flakes_.empty() && flakes_.front().t < fallS_)
        out.push_back({secs(flakeIn(flakes_.front())), "Flocons géants : quittez leur marque avant qu'ils tombent.", kWhite});
    if (turning_)
        out.push_back({secs(hourglassIn()), "Il retourne son sablier : sortez du cercle, tout va ralentir dedans.", kTime});
}

void ColosseRoutine::threats(const Gigaboss& g, std::vector<Vec2>& out) const {
    (void)g;
    for (const Shard& s : shards_) out.push_back(s.at);
    for (const Breath& br : breaths_) out.push_back(br.at);
    for (const Flake& f : flakes_) out.push_back(f.at);
    for (const Frozen& f : frozen_) out.push_back(f.at);
}

void ColosseRoutine::targets(std::vector<uint32_t>& out) const {
    for (const Frozen& f : frozen_)
        if (f.ice) out.push_back(f.ice);
}

std::unique_ptr<GigabossRoutine> makeColosseRoutine() { return std::make_unique<ColosseRoutine>(); }

}  // namespace cosmic::raid
