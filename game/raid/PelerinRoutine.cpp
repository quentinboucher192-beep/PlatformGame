#include "game/raid/PelerinRoutine.h"

#include <algorithm>
#include <cmath>

#include "engine/core/Json.h"
#include "engine/physics/Collision.h"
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
constexpr int kMaxNeedles = 48;
constexpr int kMaxColumns = 12;
constexpr float kTau = 6.2831853f;
const Color kViolet{214, 168, 255, 255};
const Color kPale{240, 200, 255, 255};
const Color kGold{255, 210, 122, 255};
const Color kGreen{124, 240, 168, 255};
const Color kRed{255, 120, 100, 255};
const Color kStone{200, 186, 220, 255};
}  // namespace

void PelerinRoutine::begin(GameWorld& w, const GigabossRules& r) {
    (void)w;
    *this = PelerinRoutine{};
    rules_ = &r;
    const Json& g = r.extra;
    reportEvery_ = std::clamp(jget<float>(g, "reportEvery", reportEvery_), 5.0f, 60.0f);
    left_ = jget<float>(g, "left", left_);
    right_ = std::max(left_ + 64.0f, jget<float>(g, "right", right_));
    floor_ = jget<float>(g, "floor", floor_);
    const Json nd = g.value("needles", Json::object());
    periods_ = floatsOf(nd.value("periods", Json()), {13.0f, 13.0f, 12.0f});
    for (float& p : periods_) p = std::clamp(p, 4.0f, 60.0f);
    out_ = floatsOf(nd.value("out", Json()), {12.0f, 12.0f, 24.0f});
    for (float& n : out_) n = std::clamp(n, 0.0f, 24.0f);
    inward_ = floatsOf(nd.value("inward", Json()), {0.0f, 12.0f, 0.0f});
    for (float& n : inward_) n = std::clamp(n, 0.0f, 24.0f);
    hangs_ = floatsOf(nd.value("hang", Json()), {3.5f, 3.2f, 3.0f});
    for (float& h : hangs_) h = std::clamp(h, 0.5f, 8.0f);
    warn_ = std::clamp(jget<float>(nd, "warn", warn_), 0.3f, 5.0f);
    speed_ = std::clamp(jget<float>(nd, "speed", speed_), 100.0f, 3000.0f);
    range_ = std::clamp(jget<float>(nd, "range", range_), 80.0f, 2400.0f);
    size_ = std::clamp(jget<float>(nd, "size", size_), 6.0f, 96.0f);
    damage_ = std::clamp(jget<float>(nd, "damage", damage_), 0.0f, 4.0f);
    first_ = std::clamp(jget<float>(nd, "first", first_), 0.5f, 30.0f);
    needleName_ = jstr(nd, "name", needleName_);
    // Its hanging hands are its weak points (the rules' weakEnemy, as its sheet names them), each sent back taking the
    // rules' weakShare of its health.
    needleEnemy_ = jstr(nd, "enemy", r.weakEnemy.empty() ? needleEnemy_ : r.weakEnemy);
    const Json rv = g.value("renvoi", Json::object());
    need8_ = floatsOf(rv.value("need", Json()), {3.0f, 4.0f, 5.0f});
    for (float& n : need8_) n = std::clamp(n, 1.0f, 24.0f);
    share_ = std::clamp(jget<float>(rv, "share", r.weakShare > 0.0f ? r.weakShare : share_), 0.0f, 0.05f);
    stagger_ = std::clamp(jget<float>(rv, "stagger", stagger_), 0.0f, 10.0f);
    const Json co = g.value("columns", Json::object());
    colPeriods_ = floatsOf(co.value("periods", Json()), {10.0f, 9.5f, 9.0f});
    for (float& p : colPeriods_) p = std::clamp(p, 3.0f, 60.0f);
    colCount_ = floatsOf(co.value("count", Json()), {2.0f, 3.0f, 4.0f});
    for (float& n : colCount_) n = std::clamp(n, 0.0f, 8.0f);
    colWarn_ = std::clamp(jget<float>(co, "warn", colWarn_), 0.3f, 6.0f);
    colH_ = std::clamp(jget<float>(co, "height", colH_), 32.0f, 400.0f);
    colW_ = std::clamp(jget<float>(co, "width", colW_), 24.0f, 200.0f);
    colStay_ = std::clamp(jget<float>(co, "stay", colStay_), 1.0f, 30.0f);
    colDamage_ = std::clamp(jget<float>(co, "damage", colDamage_), 0.0f, 4.0f);
    colFirst_ = std::clamp(jget<float>(co, "first", colFirst_), 0.5f, 60.0f);
    colName_ = jstr(co, "name", colName_);
    const Json an = g.value("annul", Json::object());
    annulFrom_ = std::clamp(jget<int>(an, "from", annulFrom_), 1, 9);
    annulPeriods_ = floatsOf(an.value("periods", Json()), {0.0f, 24.0f, 19.0f});
    for (float& p : annulPeriods_) p = p <= 0.0f ? 0.0f : std::clamp(p, 8.0f, 120.0f);
    annulWarn_ = std::clamp(jget<float>(an, "warn", annulWarn_), 1.0f, 10.0f);
    annulBack_ = std::clamp(jget<float>(an, "back", annulBack_), 0.5f, annulWarn_);
    annulFirst_ = std::clamp(jget<float>(an, "first", annulFirst_), 1.0f, 60.0f);
    annulName_ = jstr(an, "name", annulName_);
    const Json ob = g.value("orbit", Json::object());
    orbitCount_ = floatsOf(ob.value("count", Json()), {0.0f, 3.0f, 5.0f});
    for (float& n : orbitCount_) n = std::clamp(n, 0.0f, 8.0f);
    orbitSpeed_ = floatsOf(ob.value("speed", Json()), {0.0f, 55.0f, 75.0f});
    for (float& s : orbitSpeed_) s = std::clamp(s, 0.0f, 360.0f);
    orbitRadius_ = std::clamp(jget<float>(ob, "radius", orbitRadius_), 60.0f, 800.0f);
    flip_ = std::clamp(jget<float>(ob, "flip", flip_), 2.0f, 60.0f);
    stoneSize_ = std::clamp(jget<float>(ob, "size", stoneSize_), 12.0f, 120.0f);
    stoneDamage_ = std::clamp(jget<float>(ob, "damage", stoneDamage_), 0.0f, 4.0f);
    orbitName_ = jstr(ob, "name", orbitName_);
    warnS_ = std::max(1, steps(warn_));
    colWarnS_ = std::max(1, steps(colWarn_));
    colStayS_ = std::max(1, steps(colStay_));
    annulWarnS_ = std::max(2, steps(annulWarn_));
    annulBackS_ = std::clamp(steps(annulBack_), 1, annulWarnS_ - 1);
    flipS_ = std::max(1, steps(flip_));
    needleClock_ = steps(first_);
    colClock_ = steps(colFirst_);
}

Vec2 PelerinRoutine::halo(const Enemy& b) const { return {b.box.center().x - b.facing * b.box.w * 0.04f, b.box.y + b.box.h * 0.14f}; }

int PelerinRoutine::needleIn(const Needle& n) const {
    switch (n.leg) {
        case Leg::Warn: return std::max(0, warnS_ - n.t);
        case Leg::Hang: return std::max(0, hangS_ - n.t);
        case Leg::Out:
        case Leg::Back: return 0;
        default: return -1;
    }
}

std::vector<Vec2> PelerinRoutine::stones(const Enemy& b) const {
    std::vector<Vec2> out;
    const int n = static_cast<int>(at(orbitCount_, phase_, 0.0f));
    if (n <= 0 || !b.alive()) return out;
    const Vec2 c = b.box.center();
    for (int k = 0; k < n; ++k) {
        const float a = orbitAngle_ + kTau * static_cast<float>(k) / static_cast<float>(n);
        out.push_back({c.x + std::cos(a) * orbitRadius_, c.y + std::sin(a) * orbitRadius_});
    }
    return out;
}

void PelerinRoutine::watch(Contributions& c) const {
    // Its hanging hands: whoever strikes one down sends it back (Contributions::brokeWeak).
    std::vector<uint32_t> hung;
    for (const Needle& n : needles_)
        if (n.enemy) hung.push_back(n.enemy);
    c.setWatched(hung);
}

// ------------------------------------------------------------------------ the fight
void PelerinRoutine::step(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) {
    const int ph = phase(g);
    phase_ = ph;
    const bool bare = exposed(g);
    const bool quiet = bare || b.lastStand() || !b.alive();  // nothing new while it is « désaccordé » or for its last breath
    applyShared(w, g, b);
    if (armoured(g)) setFight(g);  // no carapace: its renvoi is its opening
    stepNeedles(w, c, g, b, ph, quiet);
    stepColumns(w, c, g, b, ph, quiet);
    stepAnnul(w, g, b, ph, quiet);
    stepOrbit(w, c, b, ph);
    updateOwn(b);
    if (!b.alive()) return;
    if (bare && !exposedStep(g, w, c, b)) {
        setFight(g);
        alert(g, "GIGABOSS · Le Pèlerin se raccorde : ses aiguilles repartent !", Danger);
    }
}

// ------------------------------------------------------------------------ « Aiguilles du retour » and « Le renvoi »
void PelerinRoutine::volley(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase) {
    (void)c;
    const std::vector<int> play = playing(w);
    const int n = static_cast<int>(play.size());
    hangS_ = std::max(1, steps(at(hangs_, phase, 2.8f)));
    // What it takes to send it out of tune: `need` for eight, fewer when fewer play (one alone: one hand).
    const float want = at(need8_, phase, 5.0f);
    need_ = std::max(1, static_cast<int>(std::lround(want * static_cast<float>(std::clamp(n, 1, 8)) / 8.0f)));
    sent_ = 0;
    volleyOn_ = true;
    const Vec2 from = halo(b);
    // Turned a little at each volley (never twice the same lines), evenly round its halo.
    const float turn = noise(static_cast<uint32_t>(volleys_ * 97 + 13)) * kTau;
    const auto ring = [&](int count, bool inward, float offset) {
        for (int k = 0; k < count && static_cast<int>(needles_.size()) < kMaxNeedles; ++k) {
            const float a = turn + offset + kTau * static_cast<float>(k) / static_cast<float>(count);
            const Vec2 dir{std::cos(a), std::sin(a)};
            Vec2 to = from + dir * range_;
            // A wall (or the floor) stops it: its end a little before.
            if (const auto hit = w.physics().raycast(from, to, false, ColliderTag::Teammate | ColliderTag::Moving)) to = from + dir * std::max(0.0f, range_ * *hit - size_);
            to.x = std::clamp(to.x, left_ + size_, right_ - size_);
            if (floor_ > 0.0f) to.y = std::min(to.y, floor_ - size_ * 0.5f);
            if ((to - from).length() < size_ * 2.0f) continue;  // nowhere to go
            Needle nd;
            nd.from = from;
            nd.to = to;
            nd.at = inward ? to : from;
            nd.inward = inward;
            needles_.push_back(nd);
        }
    };
    const int outs = static_cast<int>(at(out_, phase, 12.0f)), ins = static_cast<int>(at(inward_, phase, 0.0f));
    ring(outs, false, 0.0f);
    if (ins > 0) ring(ins, true, kTau / static_cast<float>(std::max(2, ins * 2)));
    ++volleys_;
    alert(g,
          ins > 0 ? "DANGER · Aiguilles du retour, et un anneau à rebours : frappez celles qui pendent pour les lui renvoyer (" + std::to_string(need_) +
                        "), quittez leur ligne avant qu'elles reviennent !"
                  : "DANGER · Aiguilles du retour : elles partent, puis reviennent par le même chemin ; frappez celles qui pendent pour les lui renvoyer (" +
                        std::to_string(need_) + ") !",
          Danger);
    w.playSound("sounds/story_tick.wav", from, 0.8f, 0.8f);
}

void PelerinRoutine::hang(GameWorld& w, Gigaboss& g, Enemy& b, Needle& n) {
    n.leg = Leg::Hang;
    n.t = 0;
    n.at = n.to;
    n.hit = 0;
    if (Enemy* e = w.spawnEnemy(needleEnemy_, {n.to.x, n.to.y + 20.0f}, n.to.x < n.from.x)) {
        e->summonedBy = b.uid();
        e->countsForStats = false;
        e->scaleHealth((1.0f + rules_->weakHpPerPlayer * static_cast<float>(std::max(0, scaledFor(g) - 1))) * g.healthScale());
        n.enemy = e->uid();
    }
}

void PelerinRoutine::drop(GameWorld& w, Contributions& c, bool all) {
    // Its hands fall (out of tune, or its fall): the hanging ones vanish, the others too when `all`.
    for (Needle& n : needles_) {
        if (n.enemy) {
            if (Enemy* e = w.findEnemy(n.enemy); e && e->alive()) e->despawn();
            n.enemy = 0;
        }
        if (all || n.leg == Leg::Hang || n.leg == Leg::Warn || n.leg == Leg::Out) {
            if (n.leg != Leg::Gone) w.particles().emit("rock_shatter", n.at, 0.5f);
            n.leg = Leg::Gone;
        }
    }
    watch(c);
}

void PelerinRoutine::stepNeedles(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase, bool quiet) {
    const std::vector<int> play = playing(w);
    // Its clock runs from one volley to the next (a volley lasts its warning, its flight, its hang and its way back).
    if (!quiet) --needleClock_;
    if (!quiet && !volleyOn_ && needleClock_ <= 0 && !play.empty()) {
        volley(w, c, g, b, phase);
        const int flight = static_cast<int>(std::ceil(range_ / speed_ * static_cast<float>(kSimHz)));
        needleClock_ = std::max(warnS_ + hangS_ + 2 * flight + 2 * kSimHz, steps(at(periods_, phase, 12.0f) / std::max(1.0f, b.pressure())));
    }
    const float stepPx = speed_ / static_cast<float>(kSimHz);
    bool changed = false;
    const auto fly = [&](Needle& n, Vec2 goal, float px, bool hurts) {
        const Vec2 from = n.at;
        const Vec2 d = goal - from;
        const float len = d.length();
        const Vec2 to = len <= px ? goal : from + d * (px / std::max(1.0f, len));
        if (hurts)
            for (int i : play) {
                if (i < 8 && (n.hit & (1u << i))) continue;
                const Rect pb = w.playerAt(i).box;
                if (!Collision::segmentIntersectsRect(from, to, pb.expanded(size_ * 0.5f))) continue;
                const Vec2 cc = pb.center();
                strike(w, b, {cc.x - 1.0f, cc.y - 1.0f, 2.0f, 2.0f}, damage_, 180.0f, needleName_);
                if (i < 8) n.hit |= static_cast<uint8_t>(1u << i);
            }
        n.at = to;
        return len <= px;
    };
    for (Needle& n : needles_) {
        if (n.leg == Leg::Gone) continue;
        ++n.t;
        switch (n.leg) {
            case Leg::Warn:
                if (n.t < warnS_) break;
                if (n.inward) {
                    hang(w, g, b, n);  // à rebours: there at once, at its end
                    changed = true;
                } else {
                    n.leg = Leg::Out;
                    n.t = 0;
                    n.hit = 0;
                }
                break;
            case Leg::Out:
                if (fly(n, n.to, stepPx, true)) {
                    hang(w, g, b, n);
                    changed = true;
                }
                break;
            case Leg::Hang: {
                const Enemy* e = n.enemy ? w.findEnemy(n.enemy) : nullptr;
                if (n.enemy && (!e || !e->alive())) {
                    // Struck down: sent back to it (it hurts it as it arrives).
                    const int by = c.brokeWeak(n.enemy);
                    if (by >= 0) c.weakPoint(by);
                    n.enemy = 0;
                    n.leg = Leg::Sent;
                    n.t = 0;
                    ++sent_;
                    ++totalSent_;
                    changed = true;
                    w.playSound("sounds/story_tock.wav", n.at, 0.7f, 1.3f);
                    if (sent_ == need_ && !exposed(g) && !b.lastStand() && b.alive()) {
                        // Enough of its volley sent back: out of tune.
                        ++detunes_;
                        broken_ = true;  // its next annulation breaks
                        if (stagger_ > 0.0f) b.freeze(stagger_);
                        expose(g, w, c, b,
                               "GIGABOSS · " + std::to_string(need_) + " aiguilles renvoyées : le Pèlerin est désaccordé ! Frappez-le (× 2, " +
                                   std::to_string(static_cast<int>(std::lround(rules_->exposed))) + " s), son annulation suivante échouera.");
                    } else if (sent_ < need_) {
                        alert(g, "GROUPE · Aiguille renvoyée (" + std::to_string(sent_) + " / " + std::to_string(need_) + ")", Group);
                    }
                    break;
                }
                if (n.enemy && e) {
                    // It hangs where it stopped.
                    Enemy* ee = w.findEnemy(n.enemy);
                    ee->box = Rect::fromBottomCenter({n.to.x, n.to.y + ee->box.h * 0.5f}, ee->box.size());
                    ee->prevBox = ee->box;
                    ee->vel = {0.0f, 0.0f};
                }
                if (n.t < hangS_) break;
                if (Enemy* ee = n.enemy ? w.findEnemy(n.enemy) : nullptr; ee && ee->alive()) ee->despawn();
                n.enemy = 0;
                n.leg = Leg::Back;
                n.t = 0;
                n.hit = 0;
                changed = true;
                break;
            }
            case Leg::Back:
                // Back to where it was thrown from, along the same line (wherever the Pilgrim went).
                if (fly(n, n.from, stepPx, true)) n.leg = Leg::Gone;
                break;
            case Leg::Sent: {
                // To the Pilgrim himself, twice as fast, harmless; it hurts him as it arrives.
                if (fly(n, b.box.center(), stepPx * 2.0f, false) || !b.alive()) {
                    n.leg = Leg::Gone;
                    if (b.alive() && b.maxHp() > 0.0f && share_ > 0.0f) {
                        b.wound(w, share_ * b.maxHp());
                        w.particles().emit("rock_shatter", b.box.center(), 0.9f);
                    }
                }
                break;
            }
            default: break;
        }
    }
    std::erase_if(needles_, [](const Needle& n) { return n.leg == Leg::Gone; });
    if (volleyOn_ && exposed(g)) drop(w, c, false);  // out of tune: the rest of its volley falls
    if (needles_.empty()) volleyOn_ = false;
    if (changed) watch(c);
}

// ------------------------------------------------------------------------ « Colonnes du retour »
void PelerinRoutine::raise(GameWorld& w, Column& col) {
    col.risen = true;
    col.fallen = false;
    col.t = 0;
    if (col.collider) w.physics().remove(col.collider);
    col.collider = w.physics().add({col.at.x - colW_ * 0.5f, col.at.y - colH_, colW_, 8.0f}, ColliderKind::OneWay, ColliderTag::Moving, nullptr, true);
    w.particles().emit("crumble_debris", {col.at.x, col.at.y - 8.0f}, 1.2f);
    w.playSound("sounds/story_stone.wav", col.at, 0.7f, 1.0f);
}

void PelerinRoutine::lower(GameWorld& w, Column& col) {
    if (col.collider) w.physics().remove(col.collider);
    col.collider = 0;
    col.risen = false;
    col.fallen = true;
    col.again = false;
    col.t = 0;
    w.particles().emit("rock_shatter", {col.at.x, col.at.y - colH_ * 0.5f}, 1.0f);
    w.playSound("sounds/story_stone.wav", col.at, 0.5f, 0.7f);
}

void PelerinRoutine::stepColumns(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase, bool quiet) {
    const std::vector<int> play = playing(w);
    if (!quiet && --colClock_ <= 0) {
        colClock_ = std::max(colWarnS_ + kSimHz, steps(at(colPeriods_, phase, 9.0f) / std::max(1.0f, b.pressure())));
        const int n = static_cast<int>(play.size());
        const int count = std::min(n, static_cast<int>(at(colCount_, phase, 2.0f)));
        int made = 0;
        for (int k = 0; k < count; ++k) {
            const int seat = play[static_cast<size_t>((colVolleys_ * 3 + k * std::max(1, n / std::max(1, count))) % n)];
            const Player& p = w.playerAt(seat);
            // The surface under them (a jump does not escape it).
            const Vec2 from{p.feet().x, p.feet().y - 2.0f};
            const auto hit = w.physics().raycast(from, from + Vec2{0.0f, 720.0f}, true, ColliderTag::Teammate | ColliderTag::Moving);
            if (!hit) continue;
            Column col;
            col.at = {std::clamp(from.x, left_ + colW_, right_ - colW_), from.y + 720.0f * *hit};
            col.seat = seat;
            if (std::any_of(columns_.begin(), columns_.end(), [&](const Column& o) { return std::fabs(o.at.x - col.at.x) < colW_ && std::fabs(o.at.y - col.at.y) < 8.0f; }))
                continue;
            // Room for it: the oldest fallen stones go first.
            if (static_cast<int>(columns_.size()) >= kMaxColumns) {
                const auto old = std::find_if(columns_.begin(), columns_.end(), [](const Column& o) { return o.fallen; });
                if (old == columns_.end()) break;
                columns_.erase(old);
            }
            columns_.push_back(col);
            ++made;
        }
        ++colVolleys_;
        if (made > 0) alert(g, "DANGER · Colonnes du retour : quittez la marque, la colonne se relève là ; montez dessus ensuite !", Danger);
    }
    for (Column& col : columns_) {
        ++col.t;
        if (col.fallen) continue;
        if (!col.risen) {
            if (col.t < colWarnS_) continue;
            raise(w, col);
            // It rises through whoever stands on its mark.
            const Rect body{col.at.x - colW_ * 0.5f, col.at.y - colH_, colW_, colH_};
            bool caught = false;
            for (int i : play)
                if (w.playerAt(i).box.intersects(body)) caught = true;
            strike(w, b, body, colDamage_, 260.0f, colName_);
            if (!caught && col.seat >= 0) c.dodged(col.seat, colDamage_);
            continue;
        }
        if (col.t >= colStayS_) lower(w, col);
    }
}

// ------------------------------------------------------------------------ « L'annulation »
void PelerinRoutine::stepAnnul(GameWorld& w, Gigaboss& g, Enemy& b, int phase, bool quiet) {
    const float period = at(annulPeriods_, phase, 0.0f);
    if (phase < annulFrom_ || period <= 0.0f) return;
    if (!annulSaid_) {
        annulSaid_ = true;
        annulClock_ = steps(annulFirst_);
        alert(g, "GIGABOSS · Son cadran tourne à l'envers : à chaque annulation, chacun revient où il était " + secs(annulBackS_) + " plus tôt !",
              Danger);
    }
    if (annulWarnT_ < 0) {
        if (quiet || --annulClock_ > 0) return;
        annulWarnT_ = 0;
        for (Pin& p : pins_) p = Pin{};
        alert(g,
              broken_ ? "GIGABOSS · Il lève son cadran, mais il est grippé : cette annulation échouera."
                      : "DANGER · L'annulation : dans " + secs(annulWarnS_) + ", chacun revient où il sera dans " + secs(annulWarnS_ - annulBackS_) +
                            " ; soyez-y où vous voulez revenir !",
              Danger);
        w.playSound("sounds/story_tick.wav", b.box.center(), 1.0f, 0.6f);
    }
    ++annulWarnT_;
    if (annulWarnT_ == annulWarnS_ - annulBackS_) {
        // Its pins: where each player stands now is where they will come back to.
        for (int i : playing(w))
            if (i < 8) pins_[static_cast<size_t>(i)] = {true, w.playerAt(i).feet()};
        w.playSound("sounds/story_tock.wav", b.box.center(), 0.8f, 0.6f);
    }
    if (annulWarnT_ < annulWarnS_) return;
    // It strikes.
    annulWarnT_ = -1;
    annulClock_ = std::max(annulWarnS_ + kSimHz, steps(period / std::max(1.0f, b.pressure())));
    if (broken_ || exposed(g)) {
        broken_ = false;
        ++fizzles_;
        for (Pin& p : pins_) p = Pin{};
        w.particles().emit("rock_shatter", halo(b), 1.4f);
        alert(g, "GROUPE · Son cadran grippé se brise : l'annulation échoue !", Group);
        return;
    }
    ++annuls_;
    int back = 0;
    for (int i : playing(w)) {
        if (i >= 8 || !pins_[static_cast<size_t>(i)].on) continue;
        Player& pl = w.playerAt(i);
        const Vec2 f = pins_[static_cast<size_t>(i)].feet;
        const Rect there = Rect::fromBottomCenter(f, pl.box.size());
        if (w.physics().overlapsSolid(there, MoveOptions{false, ColliderTag::Teammate})) continue;  // something stands there now
        w.particles().emit("recall_set", pl.box.center(), 0.8f);
        pl.teleportTo(f);
        pl.vel = {0.0f, 0.0f};
        w.particles().emit("recall_arrive", pl.box.center(), 0.8f);
        ++back;
    }
    for (Pin& p : pins_) p = Pin{};
    // Its fallen columns stand again (no blow: they lift whoever is on their top).
    int stood = 0;
    for (Column& col : columns_)
        if (col.fallen) {
            raise(w, col);
            col.again = true;
            col.seat = -1;
            ++stood;
        }
    w.flash({214, 168, 255, 255}, 0.25f);
    w.playSound("sounds/story_gong.wav", b.box.center(), 0.9f, 0.6f);
    alert(g,
          "GIGABOSS · L'annulation : " + std::to_string(back) + " joueur(s) ramené(s) en arrière" +
              (stood > 0 ? ", " + std::to_string(stood) + " colonne(s) relevée(s) !" : std::string(" !")),
          Danger);
}

// ------------------------------------------------------------------------ « Pierres en orbite »
void PelerinRoutine::stepOrbit(GameWorld& w, Contributions& c, Enemy& b, int phase) {
    (void)c;
    const int n = static_cast<int>(at(orbitCount_, phase, 0.0f));
    if (n <= 0 || !b.alive() || b.lastStand()) return;
    if (!orbitSaid_) {
        orbitSaid_ = true;
        flipT_ = 0;
    }
    if (++flipT_ >= flipS_) {
        flipT_ = 0;
        orbitDir_ = -orbitDir_;
        w.playSound("sounds/story_stone.wav", b.box.center(), 0.5f, 1.2f);
    }
    orbitAngle_ += static_cast<float>(orbitDir_) * at(orbitSpeed_, phase, 55.0f) * (kTau / 360.0f) / static_cast<float>(kSimHz);
    if (orbitAngle_ > kTau) orbitAngle_ -= kTau;
    if (orbitAngle_ < 0.0f) orbitAngle_ += kTau;
    const float r = stoneSize_ * 0.5f;
    for (const Vec2& s : stones(b)) strike(w, b, {s.x - r, s.y - r, 2.0f * r, 2.0f * r}, stoneDamage_, 220.0f, orbitName_);
}

// ------------------------------------------------------------------------ its shared health (a guardian of the Horloger)
void PelerinRoutine::applyShared(GameWorld& w, Gigaboss& g, Enemy& b) {
    // What the other instances took (validated and summed by the server, RAID_STATE): taken here at this same step on every
    // computer of the instance. Zero in its trial arena and in a test: nothing changes. Its annulation never touches it.
    const int others = std::clamp<int>(shared(g).others, 0, kUnits);
    if (others <= applied_) return;
    const int add = others - applied_;
    applied_ = others;
    if (!b.alive() || b.maxHp() <= 0.0f) return;
    float amount = static_cast<float>(add) / static_cast<float>(kUnits) * b.maxHp();
    if (others + own_ >= kUnits) amount = std::max(amount, b.hp());  // its whole health gone for the world: it falls here too
    b.wound(w, amount);
    if (add >= 100) alert(g, "MONDE · Les autres groupes arrachent " + std::to_string((add + 50) / 100) + " % de sa vie au Pèlerin !", Branch);
    updateOwn(b);
}

void PelerinRoutine::updateOwn(const Enemy& b) {
    if (b.maxHp() <= 0.0f) return;
    const int taken = static_cast<int>(std::lround((1.0f - std::clamp(b.hp() / b.maxHp(), 0.0f, 1.0f)) * static_cast<float>(kUnits)));
    own_ = std::clamp(taken - applied_, own_, kUnits);  // never down
}

void PelerinRoutine::fell(GameWorld& w, Gigaboss& g) {
    (void)g;
    own_ = std::clamp(kUnits - applied_, own_, kUnits);  // its fall: the rest of its health, this instance's
    for (Needle& n : needles_)
        if (Enemy* e = n.enemy ? w.findEnemy(n.enemy) : nullptr; e && e->alive()) e->despawn();
    needles_.clear();
    for (Column& col : columns_)
        if (col.collider) w.physics().remove(col.collider);
    columns_.clear();
    for (Pin& p : pins_) p = Pin{};
    annulWarnT_ = -1;
    volleyOn_ = false;
}

uint64_t PelerinRoutine::hash() const {
    uint64_t h = 0x7065'6c65ULL;
    h = mix(h, (static_cast<uint64_t>(phase_) << 48) | (volleyOn_ ? 1u : 0u) | (annulSaid_ ? 2u : 0u) | (orbitSaid_ ? 4u : 0u) | (broken_ ? 8u : 0u) |
                   (orbitDir_ < 0 ? 16u : 0u));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(needleClock_)) << 32) | static_cast<uint32_t>(volleys_));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(hangS_)) << 48) | (static_cast<uint64_t>(static_cast<uint32_t>(sent_)) << 32) |
                   (static_cast<uint64_t>(static_cast<uint32_t>(need_)) << 16) | static_cast<uint32_t>(totalSent_ & 0xFFFF));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(colClock_)) << 32) | static_cast<uint32_t>(colVolleys_));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(annulClock_)) << 32) | static_cast<uint32_t>(annulWarnT_));
    h = mix(h, (static_cast<uint64_t>(annuls_ & 0xFFFF) << 48) | (static_cast<uint64_t>(fizzles_ & 0xFFFF) << 32) | static_cast<uint32_t>(detunes_));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(flipT_)) << 32) | static_cast<uint64_t>(std::lround(orbitAngle_ * 100000.0f)));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(applied_)) << 32) | static_cast<uint32_t>(own_));
    for (const Needle& n : needles_)
        h = mix(h, (static_cast<uint64_t>(n.leg) << 60) ^ (static_cast<uint64_t>(static_cast<uint32_t>(n.t)) << 40) ^ (static_cast<uint64_t>(n.hit) << 32) ^
                       (static_cast<uint64_t>(n.enemy) << 8) ^ static_cast<uint64_t>(std::lround(n.at.x * 4.0f)) ^
                       (static_cast<uint64_t>(std::lround(n.at.y * 4.0f)) << 20) ^ (n.inward ? 0x80ULL : 0ULL) ^
                       (static_cast<uint64_t>(std::lround(n.to.x * 4.0f)) << 24));
    for (const Column& col : columns_)
        h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(col.t)) << 40) ^ (static_cast<uint64_t>(col.collider) << 20) ^
                       static_cast<uint64_t>(std::lround(col.at.x * 4.0f)) ^ (static_cast<uint64_t>(std::lround(col.at.y * 4.0f)) << 16) ^
                       (col.risen ? 1ULL : 0ULL) ^ (col.fallen ? 2ULL : 0ULL) ^ (col.again ? 4ULL : 0ULL));
    for (const Pin& p : pins_)
        h = mix(h, (p.on ? 1ULL : 0ULL) ^ (static_cast<uint64_t>(std::lround(p.feet.x * 4.0f)) << 4) ^ (static_cast<uint64_t>(std::lround(p.feet.y * 4.0f)) << 32));
    return h;
}

// ------------------------------------------------------------------------ display
// Textures only (the owner's rule: no raw shape): its effects sheet (rules().fx, tools/assetgen/characters/boss_o_pelerin.py:
// its hands flying out and coming back, the mark of a blow played backward, a column, a stone), the aim lines and seals of
// the raids' marks (raid_mark_strips « aim », the seals), the brass dial (its hands running backward).
namespace {
BossMark clipMark(const char* clip, const Rect& area, float progress, bool loop, Color c, const std::string& label = {}) {
    BossMark m;
    m.kind = BossMark::Kind::Clip;
    m.clip = clip;
    m.area = area;
    m.progress = std::clamp(progress, 0.0f, 1.0f);
    m.strong = loop;
    m.color = c;
    m.label = label;
    return m;
}
BossMark aimLine(Vec2 a, Vec2 b, float progress, bool strong, Color c) {
    BossMark m;
    m.kind = BossMark::Kind::Beam;
    m.area = {a.x, a.y, 0.0f, 0.0f};
    m.to = b;
    m.width = 2.0f;
    m.progress = std::clamp(progress, 0.0f, 1.0f);
    m.strong = strong;
    m.color = c;
    m.look = "aim";
    return m;
}
BossMark seal(Vec2 c, float r, float progress, bool strong, Color col, const std::string& look, const std::string& label = {}) {
    BossMark m;
    m.kind = BossMark::Kind::Target;
    m.area = {c.x - r, c.y - r, 2.0f * r, 2.0f * r};
    m.progress = std::clamp(progress, 0.0f, 1.0f);
    m.strong = strong;
    m.color = col;
    m.look = look;
    m.label = label;
    return m;
}
}  // namespace

void PelerinRoutine::marks(const GameWorld& w, const Gigaboss& g, std::vector<BossMark>& out) const {
    const Enemy* b = g.boss(w);
    if (!b || !b->alive()) return;
    // Its blow played backward (its definition's « frappe_envers »): the mark of the impact first, where it will strike.
    if (const AttackDef* a = b->currentAttack(); a && b->state() == EnemyState::Telegraph && (a->id == "frappe_envers" || a->id == "dernier_retour"))
        for (const Vec2& t : b->telegraphTargets()) out.push_back(clipMark("marque_envers", {t.x - 48.0f, t.y - 72.0f, 96.0f, 72.0f}, 0.5f, false, kPale));
    // Its hands: the dotted line of where they go (out, then back), the ring at their end, the hand itself.
    const float sz = size_ * 2.2f;
    for (const Needle& n : needles_) {
        const bool back = n.leg == Leg::Back || n.leg == Leg::Sent;
        switch (n.leg) {
            case Leg::Warn: {
                const float p = static_cast<float>(n.t) / static_cast<float>(std::max(1, warnS_));
                out.push_back(aimLine(n.inward ? n.to : n.from, n.inward ? n.from : n.to, p, false, kViolet));
                out.push_back(seal(n.to, size_ * 1.3f, p, false, kPale, ""));
                break;
            }
            case Leg::Out: out.push_back(aimLine(n.at, n.to, 0.0f, false, kViolet)); break;
            case Leg::Hang: {
                // Its way back to where it was thrown, closing as it comes.
                const float p = static_cast<float>(n.t) / static_cast<float>(std::max(1, hangS_));
                out.push_back(aimLine(n.to, n.from, p, false, p > 0.6f ? kRed : kViolet));
                break;
            }
            case Leg::Back: out.push_back(aimLine(n.at, n.from, 0.0f, true, kRed)); break;
            default: break;
        }
        if (n.leg == Leg::Warn && n.inward) continue;
        if (n.leg == Leg::Warn) continue;
        if (n.leg == Leg::Hang) continue;  // an enemy: drawn as it is
        BossMark m = clipMark(back ? "aiguille_retour" : "aiguille", {n.at.x - sz * 0.5f, n.at.y - sz * 0.5f, sz, sz * 1.5f}, 0.0f, true,
                              n.leg == Leg::Sent ? kGold : kPale);
        m.flip = (back ? n.from.x - n.at.x : n.to.x - n.from.x) < 0.0f;
        out.push_back(m);
    }
    // Its columns: the mark where one will rise (closing), the column while it stands, its stones once it fell.
    for (const Column& col : columns_) {
        if (!col.risen && !col.fallen) {
            const float p = static_cast<float>(col.t) / static_cast<float>(std::max(1, colWarnS_));
            out.push_back(seal({col.at.x, col.at.y - 8.0f}, colW_ * 0.7f, p, false, kRed, "fist"));
            continue;
        }
        if (col.risen) {
            const float grow = std::clamp(static_cast<float>(col.t) / static_cast<float>(std::max(1, steps(0.25f))), 0.0f, 1.0f);
            out.push_back(clipMark("colonne", {col.at.x - colW_ * 0.75f, col.at.y - colH_ - 16.0f, colW_ * 1.5f, colH_ + 16.0f}, 0.4f + 0.6f * grow, false,
                                   col.again ? kGold : kStone));
        } else {
            out.push_back(clipMark("pierre", {col.at.x - colW_ * 0.5f, col.at.y - colW_ * 0.75f, colW_, colW_ * 0.75f}, 0.0f, false, kStone));
        }
    }
    // Its stones in orbit.
    for (const Vec2& s : stones(*b))
        out.push_back(clipMark("pierre", {s.x - stoneSize_ * 0.6f, s.y - stoneSize_ * 0.9f, stoneSize_ * 1.2f, stoneSize_ * 1.8f}, 0.0f, true, kStone));
    // Its annulation: its dial over it, the hands running backward; each player's pin once it is set.
    if (annulWarnT_ >= 0) {
        BossMark d;
        d.kind = BossMark::Kind::Dial;
        d.area = {b->box.center().x - 64.0f, b->box.y - 150.0f, 128.0f, 128.0f};
        d.width = broken_ ? 1.0f : 6.0f;
        d.progress = static_cast<float>(annulWarnT_) / static_cast<float>(std::max(1, annulWarnS_));
        d.strong = annulIn() <= steps(0.5f);
        d.flip = true;
        d.color = broken_ ? kStone : kViolet;
        d.label = broken_ ? "GRIPPÉ" : "ANNULATION";
        out.push_back(d);
        const float p = std::clamp(static_cast<float>(annulWarnT_ - (annulWarnS_ - annulBackS_)) / static_cast<float>(std::max(1, annulBackS_)), 0.0f, 1.0f);
        for (int i = 0; i < 8 && !broken_; ++i) {
            const Pin& pn = pins_[static_cast<size_t>(i)];
            if (!pn.on) continue;
            out.push_back(seal({pn.feet.x, pn.feet.y - 14.0f}, 22.0f, p, false, kViolet, "spiral"));
        }
    }
}

void PelerinRoutine::lines(const GameWorld& w, const Gigaboss& g, std::vector<BossLine>& out) const {
    (void)w;
    const std::string ph = "phase " + std::to_string(std::max(1, g.phase())) + " / 3";
    if (exposed(g)) {
        out.push_back({std::to_string(static_cast<int>(std::ceil(g.exposedLeft()))) + " s",
                       "Le Pèlerin est désaccordé (" + ph + ") : frappez-le, ses dégâts subis sont doublés.", kGreen});
    } else {
        out.push_back({"→", "Vaincre le Pèlerin · " + ph + " : renvoyez-lui ses aiguilles, quittez leur ligne quand elles reviennent.", kViolet});
    }
    if (volleyOn_ && need_ > 0 && !exposed(g))
        out.push_back({std::to_string(sent_) + " / " + std::to_string(need_),
                       "Aiguilles renvoyées : frappez celles qui pendent avant qu'elles reviennent (désaccordé à " + std::to_string(need_) + ").",
                       sent_ >= need_ ? kGreen : kGold});
    if (annulWarnT_ >= 0)
        out.push_back({secs(annulIn()), broken_ ? std::string("Son cadran est grippé : cette annulation échouera.")
                                                : annulWarnT_ >= annulWarnS_ - annulBackS_
                                                      ? std::string("L'annulation : vous reviendrez à votre marque violette.")
                                                      : "L'annulation : là où vous serez dans " + secs(annulWarnS_ - annulBackS_ - annulWarnT_) +
                                                            ", vous y reviendrez.",
                       broken_ ? kStone : kViolet});
    else if (broken_)
        out.push_back({"OK", "Son cadran est grippé : sa prochaine annulation échouera.", kGreen});
    for (const Column& col : columns_)
        if (!col.risen && !col.fallen) {
            out.push_back({secs(columnIn(col)), "Colonne du retour : quittez sa marque, montez dessus une fois relevée.", kRed});
            break;
        }
    if (at(orbitCount_, phase_, 0.0f) > 0.0f) out.push_back({secs(flipIn()), "Pierres en orbite : leur sens s'inverse.", kStone});
}

void PelerinRoutine::threats(const Gigaboss& g, std::vector<Vec2>& out) const {
    (void)g;
    for (const Needle& n : needles_)
        if (n.leg != Leg::Sent) out.push_back(n.at);
    for (const Column& col : columns_)
        if (!col.risen && !col.fallen) out.push_back(col.at);
}

void PelerinRoutine::targets(std::vector<uint32_t>& out) const {
    for (const Needle& n : needles_)
        if (n.enemy) out.push_back(n.enemy);
}

std::unique_ptr<GigabossRoutine> makePelerinRoutine() { return std::make_unique<PelerinRoutine>(); }

}  // namespace cosmic::raid
