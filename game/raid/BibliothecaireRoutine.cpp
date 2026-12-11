#include "game/raid/BibliothecaireRoutine.h"

#include <algorithm>
#include <cmath>

#include "engine/core/Json.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/Projectile.h"
#include "game/gameplay/entities/ClockworkEntities.h"
#include "game/player/Player.h"
#include "game/raid/Contributions.h"
#include "game/raid/Gigaboss.h"

namespace cosmic::raid {

namespace {
std::string secs(int steps) { return std::to_string(std::max(0, (steps + kSimHz - 1) / kSimHz)) + " s"; }
const Color kInk{201, 212, 255, 255};
const Color kGold{255, 210, 122, 255};
const Color kGreen{124, 240, 168, 255};
const Color kRed{255, 120, 100, 255};
const Color kPaper{244, 232, 200, 255};

using Rule = BibliothecaireRoutine::Rule;

Rule ruleOf(const std::string& id) {
    if (id == "vitesse") return Rule::Vitesse;
    if (id == "plateformes") return Rule::Plateformes;
    if (id == "memoire") return Rule::Memoire;
    if (id == "gravite") return Rule::Gravite;
    if (id == "ennemis") return Rule::Ennemis;
    if (id == "projectiles") return Rule::Projectiles;
    return Rule::None;
}

/// The attack each arm carries (its id in data/enemies/bibliothecaire.json).
const char* attackOf(Rule r) {
    switch (r) {
        case Rule::Vitesse: return "etoiles";
        case Rule::Plateformes: return "pages";
        case Rule::Memoire: return "plume";
        case Rule::Gravite: return "tampon";
        case Rule::Ennemis: return "coupe";
        case Rule::Projectiles: return "rayon";
        default: return "";
    }
}

/// His parts in his drawing (tools/assetgen/characters/boss_o_bibliothecaire.py, frame px from his feet, facing east).
struct PartFrame {
    const char* name;
    float x0, x1, y0, y1;
};
constexpr PartFrame kParts[] = {
    {"tête", -27.0f, 28.0f, -243.0f, -156.0f},          {"bras plume", 8.0f, 76.0f, -163.0f, -75.0f},
    {"bras livre", -86.0f, -18.0f, -162.0f, -48.0f},     {"bras coupe-papier", 14.0f, 93.0f, -97.0f, -26.0f},
    {"bras tampon", -75.0f, -42.0f, -221.0f, -142.0f},  {"bras loupe", 17.0f, 79.0f, -227.0f, -156.0f},
    {"bras montre", -73.0f, -28.0f, -95.0f, -37.0f},     {"torse", -56.0f, 24.0f, -183.0f, -33.0f},
};
constexpr float kScale = 2.5f;  // its definition's scale
}  // namespace

const char* BibliothecaireRoutine::ruleName(Rule r) {
    switch (r) {
        case Rule::Vitesse: return "Vitesse";
        case Rule::Plateformes: return "Plateformes";
        case Rule::Memoire: return "Mémoire";
        case Rule::Gravite: return "Gravité";
        case Rule::Ennemis: return "Ennemis";
        case Rule::Projectiles: return "Projectiles";
        default: return "";
    }
}

void BibliothecaireRoutine::begin(GameWorld& w, const GigabossRules& r) {
    (void)w;
    *this = BibliothecaireRoutine{};
    rules_ = &r;
    const Json& g = r.extra;
    reportEvery_ = std::clamp(jget<float>(g, "reportEvery", reportEvery_), 5.0f, 60.0f);
    secondId_ = jstr(g, "second", "");
    warnS_ = steps(std::clamp(jget<float>(g, "warn", 3.0f), 1.0f, 8.0f));
    floor_ = jget<float>(g, "floor", 0.0f);
    left_ = jget<float>(g, "left", 0.0f);
    right_ = jget<float>(g, "right", 0.0f);
    const Json pg = g.value("pages", Json::object());
    pageName_ = jstr(pg, "name", pageName_);
    leadS_ = steps(std::clamp(jget<float>(pg, "lead", 1.2f), 0.4f, 3.0f));
    pageSteps_ = std::clamp(jget<int>(pg, "steps", pageSteps_), 2, 12);
    pageFirst_ = std::clamp(jget<float>(pg, "first", pageFirst_), 20.0f, 200.0f);
    pageRise_ = std::clamp(jget<float>(pg, "rise", pageRise_), 20.0f, 90.0f);
    pageRun_ = std::clamp(jget<float>(pg, "run", pageRun_), 16.0f, 120.0f);
    pageNear_ = std::clamp(jget<float>(pg, "near", pageNear_), 40.0f, 300.0f);
    pageR_ = std::clamp(jget<float>(pg, "radius", pageR_), 6.0f, 24.0f);
    pageDamage_ = std::clamp(jget<float>(pg, "damage", pageDamage_), 0.0f, 4.0f);
    const Json hd = g.value("head", Json::object());
    head_ = jstr(hd, "part", head_);
    headRunning_ = std::clamp(jget<float>(hd, "running", headRunning_), 0.0f, 4.0f);
    headFrozen_ = std::clamp(jget<float>(hd, "frozen", headFrozen_), 0.0f, 8.0f);
    const Json am = g.value("arms", Json::object());
    share_ = std::clamp(jget<float>(am, "share", share_), 0.005f, 0.2f);
    if (am.contains("list") && am["list"].is_array()) {
        size_t k = 0;
        for (const auto& a : am["list"]) {
            if (k >= arms_.size() || !a.is_object()) continue;
            Arm& arm = arms_[k++];
            arm.part = jstr(a, "part", "");
            arm.rule = ruleOf(jstr(a, "rule", ""));
            arm.from = std::clamp(jget<int>(a, "from", 1), 1, 3);
            arm.name = jstr(a, "name", ruleName(arm.rule));
        }
    }
    const Json tp = g.value("tempo", Json::object());
    tempoFast_ = std::clamp(jget<float>(tp, "fast", tempoFast_), 1.0f, 2.0f);
    tempoSlow_ = std::clamp(jget<float>(tp, "slow", tempoSlow_), 0.25f, 1.0f);
    tempoS_ = steps(std::clamp(jget<float>(tp, "seconds", 4.0f), 1.0f, 10.0f));
    const Json ik = g.value("ink", Json::object());
    inkW_ = std::clamp(jget<float>(ik, "width", inkW_), 40.0f, 300.0f);
    inkH_ = std::clamp(jget<float>(ik, "height", inkH_), 40.0f, 300.0f);
    inkDamage_ = std::clamp(jget<float>(ik, "damage", inkDamage_), 0.0f, 4.0f);
    inkBack_ = std::clamp(jget<float>(ik, "back", inkBack_), 0.0f, 0.05f);
    const Json st = g.value("stamp", Json::object());
    stampWarnS_ = steps(std::clamp(jget<float>(st, "warn", 1.5f), 0.5f, 4.0f));
    stampW_ = std::clamp(jget<float>(st, "width", stampW_), 40.0f, 300.0f);
    stampH_ = std::clamp(jget<float>(st, "height", stampH_), 40.0f, 300.0f);
    stampDamage_ = std::clamp(jget<float>(st, "damage", stampDamage_), 0.0f, 4.0f);
    const Json lf = g.value("lift", Json::object());
    liftW_ = std::clamp(jget<float>(lf, "width", liftW_), 32.0f, 240.0f);
    liftSpeed_ = std::clamp(jget<float>(lf, "speed", liftSpeed_), 40.0f, 400.0f);
    liftNear_ = std::clamp(jget<float>(lf, "near", liftNear_), 60.0f, 400.0f);
    const Json mn = g.value("minions", Json::object());
    minionEnemy_ = jstr(mn, "enemy", minionEnemy_);
    if (mn.contains("count") && mn["count"].is_array()) {
        minionCount_.clear();
        for (const auto& v : mn["count"])
            if (v.is_number()) minionCount_.push_back(std::clamp(v.get<int>(), 0, 6));
        if (minionCount_.empty()) minionCount_ = {2};
    }
    minionMax_ = std::clamp(jget<int>(mn, "max", minionMax_), 0, 8);
    const Json sh = g.value("shots", Json::object());
    shotDouble_ = std::clamp(jget<float>(sh, "double", shotDouble_), 1.0f, 4.0f);
    shardOver_ = std::clamp(jget<float>(sh, "over", shardOver_), 60.0f, 400.0f);
    shardSpeed_ = std::clamp(jget<float>(sh, "speed", shardSpeed_), 60.0f, 900.0f);
    shardR_ = std::clamp(jget<float>(sh, "radius", shardR_), 4.0f, 20.0f);
    shardDamage_ = std::clamp(jget<float>(sh, "damage", shardDamage_), 0.0f, 4.0f);
}

SuspendedSecondEntity* BibliothecaireRoutine::second(GameWorld& w) const {
    return secondId_.empty() ? nullptr : dynamic_cast<SuspendedSecondEntity*>(w.entity(secondId_));
}

int BibliothecaireRoutine::liveOwn(const Enemy& b) const {
    if (b.maxHp() <= 0.0f) return own_;
    const int taken = static_cast<int>(std::lround((1.0f - std::clamp(b.hp() / b.maxHp(), 0.0f, 1.0f)) * static_cast<float>(kUnits)));
    return std::clamp(taken - applied_, 0, kUnits);
}

int BibliothecaireRoutine::armsBroken() const {
    int n = 0;
    for (const Arm& a : arms_) n += a.broken ? 1 : 0;
    return n;
}

bool BibliothecaireRoutine::broken(Rule r) const {
    for (const Arm& a : arms_)
        if (a.rule == r) return a.broken;
    return false;
}

Rect BibliothecaireRoutine::partBox(const Enemy& b, const std::string& part) const {
    const Vec2 f = b.box.bottomCenter();
    for (const PartFrame& p : kParts) {
        if (part != p.name) continue;
        float x0 = p.x0 * kScale, x1 = p.x1 * kScale;
        if (b.facing < 0.0f) {
            const float t = x0;
            x0 = -x1;
            x1 = -t;
        }
        return {f.x + x0, f.y + p.y0 * kScale, x1 - x0, (p.y1 - p.y0) * kScale};
    }
    return b.box;
}

bool BibliothecaireRoutine::isPage(const Projectile& p) const {
    return p.alive && !p.fromPlayer && p.clip == "feather" && std::fabs(p.radius - pageR_) < 0.01f;
}

// ------------------------------------------------------------------------ the fight
void BibliothecaireRoutine::step(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) {
    ticks_ = ticks(g);
    phase_ = phase(g);
    applyShared(w, g, b);
    if (!b.alive()) return;
    if (armoured(g)) setFight(g);  // no carapace: frozen time is his defence and his weakness
    watch(b);
    stepArms(w, g, b);
    stepTime(w, c, g, b);
    scaleParts(b);
    own_ = std::max(own_, liveOwn(b));  // never rewound: what this instance took is taken
    if (shownThaw_ > 0) --shownThaw_;
}

void BibliothecaireRoutine::watch(Enemy& b) {
    if (watched_) return;
    watched_ = true;
    std::vector<std::string> names{head_};
    for (const Arm& a : arms_) names.push_back(a.part);
    b.watchParts(names);
    headIdx_ = b.watchedPart(head_);
    for (Arm& a : arms_) {
        a.watched = b.watchedPart(a.part);
        const std::string id = attackOf(a.rule);
        const auto& list = b.def().attacks;
        for (size_t i = 0; i < list.size(); ++i)
            if (list[i].id == id) a.attack = static_cast<int>(i);
    }
}

void BibliothecaireRoutine::scaleParts(Enemy& b) const {
    const float boost = boost_ > 0 ? shotDouble_ : 1.0f;  // Projectiles turned: the players' blows doubled
    b.setPartScale(headIdx_, (frozen_ ? headFrozen_ : headRunning_) * boost);
    for (const Arm& a : arms_) b.setPartScale(a.watched, boost);
}

void BibliothecaireRoutine::hurtSelf(GameWorld& w, Enemy& b, float share, Vec2 at) {
    if (share <= 0.0f || b.maxHp() <= 0.0f || b.lastStand()) return;
    const float amount = std::min(share * b.maxHp(), b.hp() - 1.0f);  // never its fall: that is the players'
    if (amount > 0.0f) b.wound(w, amount);
    w.particles().emit("hit_weak", at, 1.2f);
}

// ------------------------------------------------------------------------ his arms
void BibliothecaireRoutine::stepArms(GameWorld& w, Gigaboss& g, Enemy& b) {
    uint32_t ban = 0;
    for (Arm& a : arms_) {
        if (a.watched < 0) continue;
        if (!a.on && phase_ >= a.from) {
            a.on = true;
            a.base = b.partTaken(a.watched);  // what it took before its phase does not count
        }
        if (a.on && !a.broken && !b.lastStand() && b.partTaken(a.watched) - a.base >= share_ * b.maxHp()) {
            a.broken = true;
            a.brokeAt = ticks_;
            const Rect box = partBox(b, a.part);
            w.particles().emit("hit_weak", box.center(), 2.0f);
            w.playSound("sounds/shell_shatter.wav", box.center(), 1.0f, 0.9f);
            alert(g, "GROUPE · Son bras « " + a.name + " » est brisé : sa règle se retourne contre lui !", Group);
        }
        if (a.broken && a.attack >= 0 && a.attack < 32) ban |= 1u << a.attack;
    }
    b.banAttacks(ban);
}

// ------------------------------------------------------------------------ « Le temps figé »
void BibliothecaireRoutine::pickRule() {
    // In turn among the rules of the arms of the phase (Plateformes is every thaw's).
    std::vector<Rule> list;
    for (const Arm& a : arms_)
        if (a.rule != Rule::Plateformes && a.rule != Rule::None && phase_ >= a.from) list.push_back(a.rule);
    next_ = list.empty() ? Rule::None : list[rot_ % list.size()];
    ++rot_;
}

void BibliothecaireRoutine::stepTime(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) {
    (void)c;
    SuspendedSecondEntity* sec = second(w);
    if (!sec) return;
    frozenS_ = std::max(1, static_cast<int>(std::lround((sec->cycleLength() - sec->runningLength()) * static_cast<float>(kSimHz))));
    frozen_ = sec->frozenNow();
    freezeIn_ = frozen_ ? 0 : std::max(0, static_cast<int>(std::lround((sec->runningLength() - sec->runningFor(sec->localClock())) * static_cast<float>(kSimHz))));
    if (!seen_) {
        seen_ = true;
        wasFrozen_ = frozen_;
        if (frozen_) frozenFor_ = frozenS_;  // a freeze already under way when it woke: no rule for it
    }
    if (frozen_ && !wasFrozen_) onFreeze(w, g, b);
    else if (!frozen_ && wasFrozen_) onThaw(w, g, b);
    wasFrozen_ = frozen_;
    if (frozen_) {
        ++frozenFor_;
        stepFrozen(w, g, b);
    } else {
        if (!warned_ && freezeIn_ <= warnS_ && !b.lastStand()) {
            warned_ = true;
            pickRule();
            std::string text = "DANGER · Le temps se fige dans " + secs(freezeIn_) + " : ses pages-lames resteront en marches jusqu'à sa tête";
            if (next_ != Rule::None)
                text += broken(next_) ? std::string(" · à la reprise, sa règle « ") + ruleName(next_) + " » se retourne contre lui"
                                      : std::string(" · à la reprise, sa règle « ") + ruleName(next_) + " »";
            alert(g, text + " !", Danger);
        }
        if (!thrown_ && freezeIn_ <= leadS_ && !b.lastStand()) {
            thrown_ = true;
            throwPages(w, b);
        }
        if (tempoLeft_ > 0 && --tempoLeft_ == 0) w.setArenaTempo(1.0f);
        if (boost_ > 0) --boost_;
    }
}

void BibliothecaireRoutine::throwPages(GameWorld& w, Enemy& b) {
    // A staircase on each of his sides, each page reaching its place as time freezes (freezeIn_ steps from now).
    const float cx = b.box.center().x;
    const float floorY = floor_ > 0.0f ? floor_ : b.box.bottom();
    const Rect book = partBox(b, "bras livre");
    const Vec2 from = book.center();
    const float t = std::max(1.0f, static_cast<float>(std::max(1, freezeIn_))) / static_cast<float>(kSimHz);
    stairs_.clear();
    for (float side : {-1.0f, 1.0f})
        for (int k = 0; k < pageSteps_; ++k) {
            Vec2 to{cx + side * (pageNear_ + static_cast<float>(pageSteps_ - 1 - k) * pageRun_), floorY - pageFirst_ - static_cast<float>(k) * pageRise_ + pageR_};
            if (right_ > left_) to.x = std::clamp(to.x, left_ + 24.0f, right_ - 24.0f);
            stairs_.push_back({to.x, to.y - pageR_});
            Projectile p;
            p.pos = p.prevPos = from;
            p.vel = {(to.x - from.x) / t, (to.y - from.y) / t};
            p.damage = pageDamage_;
            p.type = DamageType::Projectile;
            p.clip = "feather";
            p.spin = true;
            p.radius = pageR_;
            p.life = t + static_cast<float>(frozenS_) / static_cast<float>(kSimHz) + 2.5f;
            p.light = kPaper;
            p.knockback = 160.0f;
            p.hitEffect = "hit_spark";
            w.spawnProjectile(p);
        }
    w.playSound("sounds/story_tick.wav", from, 0.9f, 1.3f);
}

void BibliothecaireRoutine::onFreeze(GameWorld& w, Gigaboss& g, Enemy& b) {
    frozenFor_ = 0;
    ++freezes_;
    thrown_ = warned_ = false;
    inks_.clear();
    stamps_.clear();
    shards_.clear();
    lifts_.clear();
    if (b.lastStand()) return;
    const std::vector<int> play = playing(w);
    if (next_ == Rule::Memoire) {
        // His quill writes where each player stands as time freezes.
        for (int i : play) {
            const Vec2 f = w.playerAt(i).feet();
            inks_.push_back({f.x - inkW_ * 0.5f, f.y - inkH_, inkW_, inkH_});
        }
    }
    if (next_ == Rule::Projectiles && !broken(Rule::Projectiles)) {
        // A shard of star hangs over each player: frozen, a step; it falls at the thaw.
        for (int i : play) {
            const Vec2 f = w.playerAt(i).feet();
            Projectile p;
            p.pos = p.prevPos = Vec2{f.x, f.y - shardOver_};
            p.vel = {0.0f, shardSpeed_};
            p.damage = shardDamage_;
            p.clip = "star_shard";
            p.radius = shardR_;
            p.life = static_cast<float>(frozenS_) / static_cast<float>(kSimHz) + 3.0f;
            p.light = kInk;
            p.hitEffect = "hit_spark";
            w.spawnProjectile(p);
            shards_.push_back(p.pos);
        }
    }
    if (next_ == Rule::Gravite && broken(Rule::Gravite)) {
        const float cx = b.box.center().x, fy = b.box.bottom(), top = headBox(b).y;
        for (float side : {-1.0f, 1.0f}) lifts_.push_back({cx + side * liftNear_ - liftW_ * 0.5f, top, liftW_, fy - top});
    }
    (void)g;
}

void BibliothecaireRoutine::stepFrozen(GameWorld& w, Gigaboss& g, Enemy& b) {
    b.easeInvulnerability(1.0f / static_cast<float>(kSimHz));  // frozen, it does not step: the blows still wear it off
    // Gravité: its stamp marks the floor under each player on it, `warn` s before the thaw.
    if (next_ == Rule::Gravite && !broken(Rule::Gravite) && stamps_.empty() && thawIn() <= stampWarnS_ && !b.lastStand()) {
        const float fy = b.box.bottom();
        for (int i : playing(w)) {
            const Vec2 f = w.playerAt(i).feet();
            if (f.y < fy - 40.0f) continue;  // up on its pages: out of its reach
            stamps_.push_back({f.x - stampW_ * 0.5f, fy - stampH_, stampW_, stampH_});
        }
        if (!stamps_.empty()) alert(g, "DANGER · Son tampon marque le sol : il écrase à la reprise, quittez les sceaux !", Danger);
    }
    // Gravité turned: the columns beside him lift the players toward his head.
    for (const Rect& col : lifts_)
        for (int i : playing(w)) {
            Player& p = w.playerAt(i);
            if (!p.box.intersects(col) || p.feet().y < col.y + 24.0f) continue;
            p.vel.y = std::min(p.vel.y, -liftSpeed_);
        }
}

void BibliothecaireRoutine::onThaw(GameWorld& w, Gigaboss& g, Enemy& b) {
    shownThaw_ = steps(1.0f);
    if (b.lastStand()) {
        inks_.clear();
        stamps_.clear();
        lifts_.clear();
        return;
    }
    // Plateformes: his pages fly on (intact) or back into him (broken).
    if (broken(Rule::Plateformes)) {
        int n = 0;
        for (Projectile& p : w.projectiles())
            if (isPage(p)) {
                p.alive = false;
                w.particles().emit("hit_spark", p.pos, 0.8f);
                ++n;
            }
        if (n > 0) {
            hurtSelf(w, b, 0.0015f * static_cast<float>(n), b.box.center());
            alert(g, "GROUPE · Ses pages reviennent le blesser (" + std::to_string(n) + ") !", Group);
        }
    }
    switch (next_) {
        case Rule::Vitesse:
            w.setArenaTempo(broken(Rule::Vitesse) ? tempoSlow_ : tempoFast_);
            tempoLeft_ = tempoS_;
            alert(g, broken(Rule::Vitesse) ? "GROUPE · Sa montre brisée le ralentit : frappez !" : "DANGER · Sa montre accélère tout ce qui est à lui !",
                  broken(Rule::Vitesse) ? Group : Danger);
            break;
        case Rule::Memoire:
            if (broken(Rule::Memoire)) {
                hurtSelf(w, b, inkBack_ * static_cast<float>(inks_.size()), b.box.center());
                if (!inks_.empty()) alert(g, "GROUPE · L'encre notée retombe sur lui !", Group);
            } else
                for (const Rect& r : inks_) {
                    strike(w, b, r, inkDamage_, 160.0f, "Encre");
                    w.particles().emit("slam_dust", r.bottomCenter(), 1.0f);
                }
            break;
        case Rule::Gravite:
            for (const Rect& r : stamps_) {
                strike(w, b, r, stampDamage_, 260.0f, "Tampon");
                w.particles().emit("slam_dust", r.bottomCenter(), 1.4f);
                w.shakeAt(r.bottomCenter(), 0.3f, &b);
            }
            break;
        case Rule::Ennemis: {
            std::erase_if(minions_, [&](uint32_t id) {
                const Enemy* e = w.findEnemy(id);
                return !e || !e->alive();
            });
            if (broken(Rule::Ennemis)) {
                const int n = static_cast<int>(minions_.size());
                for (uint32_t id : minions_)
                    if (Enemy* e = w.findEnemy(id)) e->despawn();
                minions_.clear();
                if (n > 0) {
                    hurtSelf(w, b, 0.01f * static_cast<float>(n), b.box.center());
                    alert(g, "GROUPE · Son coupe-papier brisé découpe ses propres éclats !", Group);
                }
                break;
            }
            const int want = minionCount_[static_cast<size_t>(std::clamp(phase_ - 1, 0, static_cast<int>(minionCount_.size()) - 1))];
            const int room = std::max(0, minionMax_ - static_cast<int>(minions_.size()));
            const float cx = b.box.center().x;
            for (int k = 0; k < std::min(want, room); ++k) {
                const float side = k % 2 == 0 ? -1.0f : 1.0f;
                const Vec2 at{cx + side * (220.0f + 60.0f * static_cast<float>(k / 2)), b.box.bottom() - 220.0f};
                if (Enemy* e = w.spawnEnemy(minionEnemy_, at, side > 0.0f)) {
                    e->summonedBy = b.uid();
                    e->countsForStats = false;
                    minions_.push_back(e->uid());
                }
            }
            if (want > 0 && room > 0) alert(g, "DANGER · Son coupe-papier découpe des éclats d'étoile !", Danger);
            break;
        }
        case Rule::Projectiles:
            if (broken(Rule::Projectiles)) {
                boost_ = tempoS_;
                alert(g, "GROUPE · Sa loupe brisée grossit vos coups : dégâts doublés " + secs(tempoS_) + " !", Group);
            }
            break;
        default: break;
    }
    if (next_ != Rule::Memoire) inks_.clear();
    if (next_ != Rule::Gravite) stamps_.clear();
    lifts_.clear();
    shards_.clear();
    next_ = Rule::None;
}

// ------------------------------------------------------------------------ its shared health (a guardian of the Horloger)
void BibliothecaireRoutine::applyShared(GameWorld& w, Gigaboss& g, Enemy& b) {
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
    if (add >= 100) alert(g, "MONDE · Les autres groupes arrachent " + std::to_string((add + 50) / 100) + " % de sa vie au Bibliothécaire !", Branch);
}

void BibliothecaireRoutine::fell(GameWorld& w, Gigaboss& g) {
    (void)g;
    own_ = std::clamp(kUnits - applied_, own_, kUnits);  // its fall: the rest of its health, this instance's
    for (uint32_t id : minions_)
        if (Enemy* e = w.findEnemy(id); e && e->alive()) e->despawn();
    minions_.clear();
    if (tempoLeft_ > 0) w.setArenaTempo(1.0f);
    tempoLeft_ = boost_ = 0;
    inks_.clear();
    stamps_.clear();
    lifts_.clear();
    shards_.clear();
    stairs_.clear();
}

uint64_t BibliothecaireRoutine::hash() const {
    uint64_t h = 0x62696273ULL;
    h = mix(h, (static_cast<uint64_t>(phase_) << 48) | (static_cast<uint64_t>(static_cast<uint32_t>(freezeIn_)) << 16) | (frozen_ ? 1u : 0u) |
                   (wasFrozen_ ? 2u : 0u) | (thrown_ ? 4u : 0u) | (warned_ ? 8u : 0u) | (seen_ ? 16u : 0u) | (watched_ ? 32u : 0u));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(frozenFor_)) << 32) | static_cast<uint32_t>(freezes_));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint8_t>(next_)) << 40) | (static_cast<uint64_t>(rot_) << 8));
    for (const Arm& a : arms_)
        h = mix(h, (static_cast<uint64_t>(a.brokeAt) << 16) | (a.on ? 1u : 0u) | (a.broken ? 2u : 0u) | (static_cast<uint64_t>(a.attack & 0xFF) << 4) |
                       (static_cast<uint64_t>(std::lround(a.base * 16.0f)) << 48));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(applied_)) << 32) | static_cast<uint32_t>(own_));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(tempoLeft_)) << 32) | static_cast<uint32_t>(boost_));
    for (const Rect& r : inks_) h = mix(h, static_cast<uint64_t>(std::lround(r.x * 4.0f)) ^ (static_cast<uint64_t>(std::lround(r.y * 4.0f)) << 24) ^ 0x1u);
    for (const Rect& r : stamps_) h = mix(h, static_cast<uint64_t>(std::lround(r.x * 4.0f)) ^ (static_cast<uint64_t>(std::lround(r.y * 4.0f)) << 24) ^ 0x2u);
    for (const Rect& r : lifts_) h = mix(h, static_cast<uint64_t>(std::lround(r.x * 4.0f)) ^ 0x3u);
    for (const Vec2& v : stairs_) h = mix(h, static_cast<uint64_t>(std::lround(v.x * 4.0f)) ^ (static_cast<uint64_t>(std::lround(v.y * 4.0f)) << 24) ^ 0x4u);
    for (const Vec2& v : shards_) h = mix(h, static_cast<uint64_t>(std::lround(v.x * 4.0f)) ^ 0x5u);
    for (uint32_t id : minions_) h = mix(h, 0x6000000000ULL | id);
    return h;
}

// ------------------------------------------------------------------------ display
void BibliothecaireRoutine::marks(const GameWorld& w, const Gigaboss& g, std::vector<BossMark>& out) const {
    // Textures only (its rules' sheet, tools/assetgen/characters/boss_o_bibliothecaire.py « combat »): never a flat shape.
    const Enemy* b = g.boss(w);
    if (!b || !b->alive()) return;
    // The freeze coming: his dial over him, its hands slowing to a stop.
    if (!frozen_ && freezeIn_ <= warnS_ && !b->lastStand()) {
        BossMark d;
        d.kind = BossMark::Kind::Dial;
        d.area = {b->box.center().x - 60.0f, headBox(*b).y - 110.0f, 120.0f, 96.0f};
        d.width = 1.0f;
        d.strong = freezeIn_ <= leadS_;
        d.progress = 1.0f - static_cast<float>(freezeIn_) / static_cast<float>(std::max(1, warnS_));
        d.color = kInk;
        out.push_back(d);
    }
    // Time frozen: his head bare (its light), and each page-blade hanging there a step.
    if (frozen_) {
        BossMark f;
        f.kind = BossMark::Kind::Clip;
        f.area = headBox(*b).expanded(18.0f);
        f.clip = "fige";
        f.strong = true;
        f.color = kGold;
        out.push_back(f);
        for (const Projectile& p : w.projectiles()) {
            if (!isPage(p)) continue;
            BossMark m;
            m.kind = BossMark::Kind::Clip;
            m.area = {p.pos.x - 22.0f, p.pos.y - 16.0f, 44.0f, 32.0f};
            m.clip = "page_figee";
            m.strong = true;
            m.color = kPaper;
            out.push_back(m);
        }
    } else if (thrown_) {
        // The pages flying to their places: where each will hang.
        for (const Vec2& s : stairs_) {
            BossMark m;
            m.kind = BossMark::Kind::Clip;
            m.area = {s.x - 18.0f, s.y - 8.0f, 36.0f, 24.0f};
            m.clip = "page";
            m.strong = true;
            m.color = Color{244, 232, 200, 150};
            out.push_back(m);
        }
    }
    const float k = frozen_ ? std::clamp(static_cast<float>(frozenFor_) / static_cast<float>(std::max(1, frozenS_)), 0.0f, 1.0f) : 1.0f;
    for (const Rect& r : inks_) {
        BossMark m;
        m.kind = BossMark::Kind::Clip;
        m.area = r;
        m.clip = "encre";
        m.progress = k;
        m.color = broken(Rule::Memoire) ? kGreen : kInk;
        out.push_back(m);
    }
    for (const Rect& r : stamps_) {
        BossMark m;
        m.kind = BossMark::Kind::Clip;
        m.area = r;
        m.clip = "sceau";
        m.progress = std::clamp(1.0f - static_cast<float>(thawIn()) / static_cast<float>(std::max(1, stampWarnS_)), 0.0f, 1.0f);
        m.color = kRed;
        out.push_back(m);
    }
    for (const Rect& r : lifts_) {
        BossMark m;
        m.kind = BossMark::Kind::Clip;
        m.area = r;
        m.clip = "loupe";
        m.strong = true;
        m.color = kGreen;
        out.push_back(m);
    }
    for (const Vec2& s : shards_) {
        BossMark m;
        m.kind = BossMark::Kind::Target;
        m.area = {s.x - 40.0f, s.y + shardOver_ - 20.0f, 80.0f, 20.0f};
        m.progress = k;
        m.look = "star";
        m.color = kRed;
        out.push_back(m);
    }
    // An arm just broken: its shards for a second.
    for (const Arm& a : arms_) {
        if (!a.broken || ticks_ - a.brokeAt > static_cast<uint32_t>(steps(1.2f))) continue;
        BossMark m;
        m.kind = BossMark::Kind::Clip;
        m.area = partBox(*b, a.part).expanded(20.0f);
        m.clip = "bras_brise";
        m.progress = std::clamp(static_cast<float>(ticks_ - a.brokeAt) / static_cast<float>(steps(1.2f)), 0.0f, 1.0f);
        m.color = kGold;
        out.push_back(m);
    }
}

void BibliothecaireRoutine::lines(const GameWorld& w, const Gigaboss& g, std::vector<BossLine>& out) const {
    (void)w;
    const std::string ph = "phase " + std::to_string(std::max(1, g.phase())) + " / 3";
    if (frozen_)
        out.push_back({secs(thawIn()), "Temps figé : montez sur ses pages-lames et frappez sa tête (dégâts × " +
                                            std::to_string(static_cast<int>(std::lround(headFrozen_))) + ")",
                       kGold});
    else
        out.push_back({secs(freezeIn_), "Vaincre le Bibliothécaire · " + ph + " : brisez ses bras tant que le temps court, le temps se fige bientôt", kInk});
    if (next_ != Rule::None) {
        std::string t = std::string("À la reprise : ") + ruleName(next_);
        switch (next_) {
            case Rule::Vitesse: t += broken(next_) ? ", il ralentit" : ", ses coups accélèrent"; break;
            case Rule::Memoire: t += broken(next_) ? ", l'encre retombe sur lui" : ", l'encre tombe où vous étiez quand le temps s'est figé"; break;
            case Rule::Gravite: t += broken(next_) ? ", les colonnes vous soulèvent vers sa tête" : ", son tampon écrase les sceaux au sol"; break;
            case Rule::Ennemis: t += broken(next_) ? ", ses éclats sont découpés" : ", des éclats d'étoile arrivent"; break;
            case Rule::Projectiles: t += broken(next_) ? ", vos coups doublés" : ", l'éclat au-dessus de chacun tombe"; break;
            default: break;
        }
        out.push_back({"!", t, broken(next_) ? kGreen : kRed});
    }
    out.push_back({std::to_string(armsBroken()) + " / 6", "Bras brisés : chacun retourne sa règle contre lui", armsBroken() > 0 ? kGreen : kGold});
}

void BibliothecaireRoutine::threats(const Gigaboss& g, std::vector<Vec2>& out) const {
    (void)g;
    for (const Rect& r : inks_) out.push_back(r.bottomCenter());
    for (const Rect& r : stamps_) out.push_back(r.bottomCenter());
    for (const Vec2& s : shards_) out.push_back({s.x, s.y + shardOver_});
}

void BibliothecaireRoutine::targets(std::vector<uint32_t>& out) const {
    for (uint32_t id : minions_) out.push_back(id);
}

std::unique_ptr<GigabossRoutine> makeBibliothecaireRoutine() { return std::make_unique<BibliothecaireRoutine>(); }

}  // namespace cosmic::raid
