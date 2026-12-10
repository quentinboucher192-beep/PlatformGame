#include "game/raid/ForgeronRoutine.h"

#include <algorithm>
#include <cmath>

#include "engine/core/Json.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/Projectile.h"
#include "game/raid/Contributions.h"
#include "game/raid/Gigaboss.h"

namespace cosmic::raid {

namespace {
Vec2 vecOf(const Json& j, Vec2 fallback) { return j.is_array() && j.size() == 2 ? Vec2{j[0].get<float>(), j[1].get<float>()} : fallback; }
std::string secs(int steps) { return std::to_string(std::max(0, (steps + kSimHz - 1) / kSimHz)) + " s"; }
const Color kForge{255, 176, 74, 255};
const Color kGold{255, 210, 122, 255};
const Color kGreen{124, 240, 168, 255};
const Color kRed{255, 120, 100, 255};
const Color kTime{143, 255, 240, 255};
}  // namespace

void ForgeronRoutine::begin(GameWorld& w, const GigabossRules& r) {
    (void)w;
    *this = ForgeronRoutine{};
    rules_ = &r;
    const Json& g = r.extra;
    reportEvery_ = std::clamp(jget<float>(g, "reportEvery", reportEvery_), 5.0f, 60.0f);
    hammer_ = jstr(g, "hammer", hammer_);
    const Json lp = g.value("loop", Json::object());
    const float period = std::clamp(jget<float>(lp, "period", 20.0f), 6.0f, 120.0f);
    periodS_ = steps(period);
    backS_ = std::clamp(steps(jget<float>(lp, "back", 10.0f)), steps(1.0f), periodS_ - steps(1.0f));
    warnS_ = std::clamp(steps(jget<float>(lp, "warn", 7.0f)), steps(1.0f), periodS_ - steps(1.0f));
    firstS_ = std::clamp(steps(jget<float>(lp, "first", period)), backS_ + steps(1.0f), steps(120.0f));
    wheelEnemy_ = jstr(lp, "enemy", wheelEnemy_);
    loopName_ = jstr(lp, "name", loopName_);
    spot_ = vecOf(lp.value("spot", Json()), spot_);
    pinch_ = std::clamp(jget<float>(lp, "pinch", pinch_), 120.0f, 1200.0f);
    pinchH_ = std::clamp(jget<float>(lp, "height", pinchH_), 60.0f, 900.0f);
    stagger_ = std::clamp(jget<float>(lp, "stagger", stagger_), 0.0f, 10.0f);
    if (lp.contains("sides") && lp["sides"].is_array()) {
        sides_.clear();
        for (const auto& v : lp["sides"])
            if (v.is_number()) sides_.push_back(std::clamp(v.get<int>(), 0, 4));
        if (sides_.empty()) sides_ = {1};
    }
    const Json ec = g.value("echoes", Json::object());
    echoFrom_ = std::clamp(jget<int>(ec, "from", echoFrom_), 1, 9);
    echoWaves_ = std::clamp(jget<int>(ec, "waves", echoWaves_), 1, 9);
    echoWarnS_ = std::max(steps(0.4f), steps(std::clamp(jget<float>(ec, "warn", 1.2f), 0.4f, 4.0f)));
    echoW_ = std::clamp(jget<float>(ec, "width", echoW_), 60.0f, 600.0f);
    echoH_ = std::clamp(jget<float>(ec, "height", echoH_), 40.0f, 400.0f);
    echoDamage_ = std::clamp(jget<float>(ec, "damage", echoDamage_), 0.0f, 4.0f);
    echoName_ = jstr(ec, "name", echoName_);
    const Json wv = ec.value("wave", Json::object());
    waveSpeed_ = std::clamp(jget<float>(wv, "speed", waveSpeed_), 60.0f, 1200.0f);
    waveRange_ = std::clamp(jget<float>(wv, "range", waveRange_), 100.0f, 4000.0f);
    waveDamage_ = std::clamp(jget<float>(wv, "damage", waveDamage_), 0.0f, 4.0f);
    loopPos_ = periodS_ - firstS_;  // its first rewind `first` s into the fight (its first hour kept `back` s before)
}

Vec2 ForgeronRoutine::wheelSpot(const Enemy& b) const { return {b.box.center().x + spot_.x * b.facing, b.box.bottom() + spot_.y}; }

int ForgeronRoutine::liveOwn(const Enemy& b) const {
    if (b.maxHp() <= 0.0f) return own_;
    const int taken = static_cast<int>(std::lround((1.0f - std::clamp(b.hp() / b.maxHp(), 0.0f, 1.0f)) * static_cast<float>(kUnits)));
    return std::clamp(taken - applied_, 0, kUnits);
}

// ------------------------------------------------------------------------ the fight
void ForgeronRoutine::step(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) {
    ticks_ = ticks(g);
    phase_ = phase(g);
    applyShared(w, g, b);
    if (!b.alive()) return;
    if (armoured(g)) setFight(g);  // no carapace: its loop is its defence
    pinch(w, b);
    stepBlows(b);
    stepEchoes(w, g, b);
    stepLoop(w, c, g, b);
    if (shownRewind_ > 0) --shownRewind_;
}

void ForgeronRoutine::pinch(GameWorld& w, const Enemy& b) {
    // Caught between players on both of its sides: those in play near it, west and east of its middle.
    const std::vector<int> play = playing(w);
    const int n = static_cast<int>(play.size());
    const int want = sides_[static_cast<size_t>(std::clamp(phase_ - 1, 0, static_cast<int>(sides_.size()) - 1))];
    need_ = n <= 1 ? 0 : n < 6 ? std::min(want, 1) : want;  // alone: nobody to catch it with; fewer than six: one a side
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

// ------------------------------------------------------------------------ its hammer blows, recorded for the next loop
void ForgeronRoutine::stepBlows(const Enemy& b) {
    const AttackDef* a = b.currentAttack();
    const bool now = a && b.state() == EnemyState::Attack && (a->id == hammer_ || a->id == "dernier_" + hammer_);
    if (now && !hammering_ && blows_.size() < 32) blows_.push_back({loopPos_, b.box.bottomCenter().x, b.box.bottom(), b.facing});
    hammering_ = now;
}

// ------------------------------------------------------------------------ « Échos de la boucle »
void ForgeronRoutine::strikeEcho(GameWorld& w, Enemy& b, const Echo& e) {
    strike(w, b, echoArea(e), echoDamage_, 240.0f, echoName_);
    w.particles().emit("slam_dust", {e.x, e.y}, 1.4f);
    w.playSound("sounds/golem_slam.wav", {e.x, e.y}, 0.7f, 1.35f);
    w.shakeAt(Vec2{e.x, e.y}, 0.3f, &b);  // the world's, where the ghost hammer falls (display only)
    if (phase_ < echoWaves_) return;
    // La boucle folle: its shock waves run again from where the ghost hammer fell.
    for (float dir : {-1.0f, 1.0f}) {
        Projectile p;
        p.pos = p.prevPos = Vec2{e.x + dir * 30.0f, e.y - 6.0f};
        p.vel = {dir * waveSpeed_, 0.0f};
        p.damage = waveDamage_;
        p.type = DamageType::Explosion;
        p.clip = "shockwave";
        p.radius = 7.0f;
        p.life = waveRange_ / waveSpeed_;
        p.light = {143, 255, 240, 255};
        p.knockback = 240.0f;
        p.hitEffect = "slam_dust";
        w.spawnProjectile(p);
    }
}

void ForgeronRoutine::stepEchoes(GameWorld& w, Gigaboss& g, Enemy& b) {
    (void)g;
    if (echoesOn() && !b.lastStand()) {
        // The blows of the loop before, announced `warn` s before the moment they fell (at once for those of its first seconds).
        while (nextEcho_ < last_.size() && loopPos_ >= last_[nextEcho_].at - echoWarnS_) {
            const Blow& k = last_[nextEcho_++];
            echoes_.push_back({0, k.x, k.y, k.facing, false});
            if (echoes_.size() == 1 || echoes_.size() % 3 == 1)
                alert(g, "DANGER · Un écho de la boucle d'avant : un marteau fantôme va frapper là où il a frappé !", Danger);
        }
    }
    for (Echo& e : echoes_) {
        ++e.t;
        if (!e.struck && e.t >= echoWarnS_) {
            e.struck = true;
            strikeEcho(w, b, e);
        }
    }
    std::erase_if(echoes_, [&](const Echo& e) { return e.t >= echoWarnS_ + steps(0.4f); });
}

// ------------------------------------------------------------------------ « Rembobinage »
void ForgeronRoutine::dropWheel(GameWorld& w, Contributions& c) {
    if (Enemy* e = balancier_ ? w.findEnemy(balancier_) : nullptr; e && e->alive()) e->despawn();
    balancier_ = 0;
    c.setWatched({});
}

void ForgeronRoutine::stepLoop(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) {
    if (b.lastStand()) {
        // Out of health: no hour to come back to (its fall is its last).
        dropWheel(w, c);
        return;
    }
    ++loopPos_;
    if (!keptNow_ && loopPos_ >= periodS_ - backS_) {
        // The hour it keeps: what this instance took of it until now can no longer be rewound (reported from now on).
        keptNow_ = true;
        kept_ = std::max(own_, liveOwn(b));
        own_ = kept_;
    }
    if (!balancier_ && !brokenNow_ && loopPos_ >= periodS_ - warnS_ && loopPos_ < periodS_) {
        // Its balance wheel comes out on its back, beating backward: the rewind is coming.
        if (Enemy* e = w.spawnEnemy(wheelEnemy_, wheelSpot(b), b.facing < 0.0f)) {
            e->summonedBy = b.uid();
            e->countsForStats = false;
            e->scaleHealth((1.0f + rules_->weakHpPerPlayer * static_cast<float>(std::max(0, scaledFor(g) - 1))) * g.healthScale());
            balancier_ = e->uid();
            wheelFacing_ = b.facing;  // it stops turning while its wheel is out (its back stays where the wheel is)
            c.setWatched({balancier_});
            w.playSound("sounds/story_tock.wav", e->box.center(), 0.9f, 0.7f);
            alert(g,
                  need_ > 0 ? "DANGER · Son balancier sort dans son dos : prenez-le en tenaille (" + std::to_string(need_) +
                                  " de chaque côté) et brisez-le avant qu'il rembobine !"
                            : std::string("DANGER · Son balancier sort dans son dos : brisez-le avant qu'il rembobine !"),
                  Danger);
        }
    }
    if (balancier_) {
        Enemy* e = w.findEnemy(balancier_);
        if (e && e->alive()) {
            // It does not turn round while it rewinds its hour (its wheel stays on its back, where it came out); the wheel is
            // riveted there wherever it goes, and it only breaks while the smith is caught between them.
            b.facing = wheelFacing_;
            e->box = Rect::fromBottomCenter(wheelSpot(b), e->box.size());
            e->prevBox = e->box;
            e->vel = {0.0f, 0.0f};
            e->setRaidGuard(!pinched_, 1.0f);
        } else {
            // Broken: the hour will not come back this time; it staggers.
            const int by = c.brokeWeak(balancier_);
            if (by >= 0) c.weakPoint(by);
            balancier_ = 0;
            c.setWatched({});
            brokenNow_ = true;
            ++breaks_;
            if (stagger_ > 0.0f) b.freeze(stagger_);
            w.particles().emit("hit_weak", wheelSpot(b), 2.0f);
            w.playSound("sounds/shell_shatter.wav", wheelSpot(b), 1.0f, 0.8f);
            w.shakeAt(wheelSpot(b), 0.5f, &b);  // the world's, where its balancier breaks (display only)
            alert(g, "GROUPE · Son balancier est brisé : la même heure ne recommencera pas cette fois !", Group);
        }
    }
    if (loopPos_ < periodS_) return;
    // The end of the loop.
    const int live = liveOwn(b);
    if (brokenNow_) {
        own_ = std::max(own_, live);  // nothing to come back to: all it took is taken for good
        lastGain_ = 0;
    } else {
        // It rewinds: its health back to the hour it kept — this instance's own part only (what the others took stays taken).
        if (!keptNow_) kept_ = own_;
        const int target = std::clamp(applied_ + kept_, 0, kUnits);
        lastGain_ = std::max(0, live - kept_);
        b.restore(b.maxHp() * (1.0f - static_cast<float>(target) / static_cast<float>(kUnits)));
        own_ = std::max(own_, kept_);
        ++rewinds_;
        shownRewind_ = steps(1.2f);
        w.flash({143, 255, 240, 255}, 0.25f);
        w.playSound("sounds/story_gong.wav", b.box.center(), 1.0f, 0.75f);
        w.particles().emit("hit_weak", b.box.center(), 2.5f);
        alert(g,
              lastGain_ >= 50 ? "GIGABOSS · Le Forgeron-fourneau rembobine : il retrouve sa vie d'il y a " + secs(backS_) + " (+" +
                                    std::to_string((lastGain_ + 50) / 100) + " %) !"
                              : "GIGABOSS · Le Forgeron-fourneau rembobine : la même heure recommence !",
              Danger);
    }
    dropWheel(w, c);
    brokenNow_ = keptNow_ = false;
    loopPos_ = 0;
    ++loops_;
    // The blows of the loop just over come back as echoes in the next one.
    last_ = std::move(blows_);
    blows_.clear();
    nextEcho_ = 0;
}

// ------------------------------------------------------------------------ its shared health (a guardian of the Horloger)
void ForgeronRoutine::applyShared(GameWorld& w, Gigaboss& g, Enemy& b) {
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
        alert(g, "MONDE · Les autres groupes arrachent " + std::to_string((add + 50) / 100) + " % de sa vie au Forgeron-fourneau !", Branch);
}

void ForgeronRoutine::fell(GameWorld& w, Gigaboss& g) {
    (void)g;
    own_ = std::clamp(kUnits - applied_, own_, kUnits);  // its fall: the rest of its health, this instance's
    if (Enemy* e = balancier_ ? w.findEnemy(balancier_) : nullptr; e && e->alive()) e->despawn();
    balancier_ = 0;
    echoes_.clear();
    blows_.clear();
    last_.clear();
}

uint64_t ForgeronRoutine::hash() const {
    uint64_t h = 0x6f72676eULL;
    h = mix(h, (static_cast<uint64_t>(phase_) << 40) | (static_cast<uint64_t>(static_cast<uint32_t>(loopPos_)) << 8) | (keptNow_ ? 1u : 0u) |
                   (brokenNow_ ? 2u : 0u) | (pinched_ ? 4u : 0u) | (hammering_ ? 8u : 0u));
    h = mix(h, (static_cast<uint64_t>(balancier_) << 32) | static_cast<uint32_t>(loops_) | (wheelFacing_ < 0.0f ? 0x80000000u : 0u));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(rewinds_)) << 32) | static_cast<uint32_t>(breaks_));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(applied_)) << 32) | static_cast<uint32_t>(own_));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(kept_)) << 32) | static_cast<uint32_t>(lastGain_));
    h = mix(h, (static_cast<uint64_t>(need_) << 16) | (static_cast<uint64_t>(west_) << 8) | static_cast<uint64_t>(east_));
    for (const Blow& k : blows_)
        h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(k.at)) << 32) ^ static_cast<uint64_t>(std::lround(k.x * 4.0f)) ^
                       (static_cast<uint64_t>(std::lround(k.y * 4.0f)) << 20) ^ (k.facing < 0.0f ? 1u : 0u));
    for (const Blow& k : last_)
        h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(k.at)) << 32) ^ static_cast<uint64_t>(std::lround(k.x * 4.0f)) ^ 0x5u);
    h = mix(h, nextEcho_);
    for (const Echo& e : echoes_)
        h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(e.t)) << 32) ^ static_cast<uint64_t>(std::lround(e.x * 4.0f)) ^ (e.struck ? 2u : 0u));
    return h;
}

// ------------------------------------------------------------------------ display
void ForgeronRoutine::marks(const GameWorld& w, const Gigaboss& g, std::vector<BossMark>& out) const {
    // Textures only (its rules' sheet, tools/assetgen/characters/boss_o_forgeron.py « combat »): never a flat shape.
    const Enemy* b = g.boss(w);
    if (!b || !b->alive()) return;
    // The echoes of the loop before: the heat rising on each spot as the blow comes, the ghost hammer coming down.
    for (const Echo& e : echoes_) {
        const float k = std::clamp(static_cast<float>(e.t) / static_cast<float>(std::max(1, echoWarnS_)), 0.0f, 1.0f);
        BossMark z;
        z.kind = BossMark::Kind::Clip;
        z.area = echoArea(e);
        z.clip = "marque";
        z.progress = k;
        z.color = kTime;
        out.push_back(z);
        BossMark m;
        m.kind = BossMark::Kind::Clip;
        m.area = {e.x - 72.0f, e.y - 96.0f, 144.0f, 96.0f};
        m.clip = "echo";
        m.progress = k;
        m.flip = e.facing < 0.0f;
        m.color = kTime;
        out.push_back(m);
    }
    if (b->lastStand()) return;
    // Its dial over it, its cyan hands running backward, while the rewind comes and as it happens.
    const bool warn = balancier_ != 0 || (!brokenNow_ && rewindIn() <= warnS_);
    if (warn || shownRewind_ > 0) {
        BossMark d;
        d.kind = BossMark::Kind::Clip;
        d.area = {b->box.center().x - 72.0f, b->box.y - 120.0f, 144.0f, 96.0f};
        d.clip = "rembobinage";
        d.strong = true;
        d.color = kTime;
        out.push_back(d);
    }
    if (balancier_ && need_ > 0) {
        // The two sides of the pinch, on the floor beside it: bronze heat while a side waits for its players, cyan once held.
        const float cx = b->box.center().x, fy = b->box.bottom(), half = b->box.w * 0.5f;
        for (int side = 0; side < 2; ++side) {
            const int here = side == 0 ? west_ : east_;
            BossMark z;
            z.kind = BossMark::Kind::Clip;
            z.area = side == 0 ? Rect{cx - pinch_, fy - 64.0f, pinch_ - half, 64.0f} : Rect{cx + half, fy - 64.0f, pinch_ - half, 64.0f};
            z.clip = here >= need_ ? "tenaille_tenue" : "tenaille";
            z.strong = true;
            z.color = here >= need_ ? kGreen : kGold;
            out.push_back(z);
        }
    }
}

void ForgeronRoutine::lines(const GameWorld& w, const Gigaboss& g, std::vector<BossLine>& out) const {
    (void)w;
    const std::string ph = "phase " + std::to_string(std::max(1, g.phase())) + " / 3";
    out.push_back({"→", "Vaincre le Forgeron-fourneau · " + ph + " : sautez ses ondes de choc, quittez les échos de ses coups.", kForge});
    if (balancier_) {
        if (need_ > 0)
            out.push_back({secs(rewindIn()), "Son balancier est sorti : prenez-le en tenaille (" + std::to_string(west_) + " / " + std::to_string(need_) +
                                                 " à l'ouest, " + std::to_string(east_) + " / " + std::to_string(need_) +
                                                 " à l'est) et brisez-le avant qu'il rembobine.",
                           pinched_ ? kGreen : kGold});
        else
            out.push_back({secs(rewindIn()), "Son balancier est sorti : brisez-le avant qu'il rembobine.", kGold});
    } else if (brokenNow_) {
        out.push_back({"OK", "Balancier brisé : la même heure ne recommencera pas cette fois.", kGreen});
    } else {
        out.push_back({secs(rewindIn()), "La boucle : il reprendra la vie qu'il avait " + secs(backS_) + " plus tôt, sauf si son balancier est brisé.", kTime});
    }
    if (echoesOn()) out.push_back({"↺", "Ses coups de la boucle d'avant reviennent en échos : quittez leurs marques.", kTime});
    else out.push_back({"↺", "Ses coups de cette boucle reviendront en échos (phase " + std::to_string(echoFrom_) + ").", kRed});
}

void ForgeronRoutine::threats(const Gigaboss& g, std::vector<Vec2>& out) const {
    (void)g;
    for (const Echo& e : echoes_)
        if (!e.struck) out.push_back({e.x, e.y});
}

void ForgeronRoutine::targets(std::vector<uint32_t>& out) const {
    if (balancier_) out.push_back(balancier_);
}

std::unique_ptr<GigabossRoutine> makeForgeronRoutine() { return std::make_unique<ForgeronRoutine>(); }

}  // namespace cosmic::raid
