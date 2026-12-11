#include "game/raid/SentinelleRoutine.h"

#include <algorithm>
#include <cmath>

#include "engine/core/Json.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/raid/Contributions.h"
#include "game/raid/Gigaboss.h"

namespace cosmic::raid {

namespace {
std::string secs(int steps) { return std::to_string(std::max(0, (steps + kSimHz - 1) / kSimHz)) + " s"; }
std::string num(float v) {
    const int t = static_cast<int>(std::lround(v * 10.0f));
    return std::to_string(t / 10) + (t % 10 ? "," + std::to_string(t % 10) : std::string());
}
const Color kGold{255, 224, 138, 255};
const Color kGreen{124, 240, 168, 255};
const Color kRed{255, 120, 100, 255};
const Color kViolet{201, 168, 255, 255};
const Color kIce{170, 240, 255, 255};
const Color kVine{150, 230, 120, 255};
const Color kTime{143, 255, 240, 255};
constexpr int kStill = 0, kNear = 1, kHigh = 2, kPack = 3;
// The hours of each law, clockwise from I (its numeral: the law of the hour).
constexpr int kHourLaw[13] = {6, 0, 1, 2, 3, 4, 5, 0, 1, 2, 3, 4, 6};
}  // namespace

SentinelleRoutine::Law SentinelleRoutine::lawOf(int hour) {
    if (hour < 1 || hour > 12) return Law::None;
    return static_cast<Law>(kHourLaw[hour]);
}

const std::string& SentinelleRoutine::lawName(Law l) const {
    static const std::string none;
    const int k = static_cast<int>(l);
    return k >= 0 && k < 7 ? names_[k] : none;
}

const char* SentinelleRoutine::advice(Law l) {
    switch (l) {
        case Law::Ronces: return "quittez la marque sous vos pieds";
        case Law::Gel: return "sortez du gel, dispersez-vous";
        case Law::Boucle: return "les marques de l'heure d'avant reviennent";
        case Law::Rebours: return "ses aiguilles balaient à rebours : derrière elle";
        case Law::Memoire: return "elle frappe là où vous étiez : bougez";
        case Law::Instabilite: return "le temps de l'arène change pour une heure";
        case Law::Midi: return "tenez les cases sûres du cadran";
        default: return "";
    }
}

const char* SentinelleRoutine::numeral(int hour) {
    static const char* const n[13] = {"", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII"};
    return hour >= 1 && hour <= 12 ? n[hour] : "";
}

void SentinelleRoutine::begin(GameWorld& w, const GigabossRules& r) {
    (void)w;
    *this = SentinelleRoutine{};
    rules_ = &r;
    const Json& g = r.extra;
    reportEvery_ = std::clamp(jget<float>(g, "reportEvery", reportEvery_), 5.0f, 60.0f);
    const Json hs = g.value("hours", Json::object());
    if (hs.contains("period") && hs["period"].is_array()) {
        periodS_.clear();
        for (const auto& v : hs["period"])
            if (v.is_number()) periodS_.push_back(steps(std::clamp(v.get<float>(), 3.0f, 60.0f)));
        if (periodS_.empty()) periodS_ = {steps(8.0f)};
    }
    warnS_ = steps(std::clamp(jget<float>(hs, "warn", 1.6f), 0.5f, 4.0f));
    firstS_ = steps(std::clamp(jget<float>(hs, "first", 5.0f), 1.0f, 30.0f));
    const Json cs = g.value("concepts", Json::object());
    static const char* const keys[6] = {"ronces", "gel", "boucle", "rebours", "memoire", "instabilite"};
    for (int k = 0; k < 6; ++k) names_[k] = jstr(cs.value(keys[k], Json::object()), "name", names_[k]);
    const Json ro = cs.value("ronces", Json::object());
    roncesW_ = std::clamp(jget<float>(ro, "width", roncesW_), 32.0f, 400.0f);
    roncesH_ = std::clamp(jget<float>(ro, "height", roncesH_), 32.0f, 600.0f);
    roncesDamage_ = std::clamp(jget<float>(ro, "damage", roncesDamage_), 0.0f, 4.0f);
    const Json ge = cs.value("gel", Json::object());
    gelR_ = std::clamp(jget<float>(ge, "radius", gelR_), 60.0f, 900.0f);
    gelSlow_ = std::clamp(jget<float>(ge, "slow", gelSlow_), 0.2f, 1.0f);
    gelSeconds_ = std::clamp(jget<float>(ge, "seconds", gelSeconds_), 0.0f, 10.0f);
    gelDamage_ = std::clamp(jget<float>(ge, "damage", gelDamage_), 0.0f, 4.0f);
    reboursAttack_ = jstr(cs.value("rebours", Json::object()), "attack", reboursAttack_);
    const Json me = cs.value("memoire", Json::object());
    memoireBackS_ = steps(std::clamp(jget<float>(me, "back", 3.0f), 0.5f, 5.0f));
    memoireW_ = std::clamp(jget<float>(me, "width", memoireW_), 32.0f, 400.0f);
    memoireH_ = std::clamp(jget<float>(me, "height", memoireH_), 32.0f, 600.0f);
    memoireDamage_ = std::clamp(jget<float>(me, "damage", memoireDamage_), 0.0f, 4.0f);
    const Json in = cs.value("instabilite", Json::object());
    if (in.contains("tempo") && in["tempo"].is_array()) {
        tempos_.clear();
        for (const auto& v : in["tempo"])
            if (v.is_number()) tempos_.push_back(std::clamp(v.get<float>(), 0.3f, 3.0f));
        if (tempos_.empty()) tempos_ = {1.0f};
    }
    const Json ob = g.value("observe", Json::object());
    observeFrom_ = std::clamp(jget<int>(ob, "from", observeFrom_), 1, 9);
    observeEveryS_ = steps(std::clamp(jget<float>(ob, "every", 0.5f), 0.1f, 2.0f));
    const Json no = g.value("noon", Json::object());
    names_[6] = jstr(no, "name", names_[6]);
    auto ints = [](const Json& a, std::vector<int>& out, int lo, int hi) {
        if (!a.is_array()) return;
        std::vector<int> v;
        for (const auto& x : a)
            if (x.is_number()) v.push_back(std::clamp(x.get<int>(), lo, hi));
        if (!v.empty()) out = v;
    };
    ints(no.value("every", Json()), noonEvery_, 3, 24);
    ints(no.value("safe", Json()), noonSafe_, 1, 12);
    noonWarnS_ = steps(std::clamp(jget<float>(no, "warn", 6.0f), 2.0f, 12.0f));
    noonDamage_ = std::clamp(jget<float>(no, "damage", noonDamage_), 0.0f, 6.0f);
    noonStun_ = std::clamp(jget<float>(no, "stun", noonStun_), 0.0f, 12.0f);
    noonHeight_ = std::clamp(jget<float>(no, "height", noonHeight_), 16.0f, 400.0f);
    const Json ce = g.value("cells", Json::object());
    cellCount_ = std::clamp(jget<int>(ce, "count", 12), 4, 24);
    cellW_ = std::clamp(jget<float>(ce, "width", 512.0f), 64.0f, 2000.0f);
    floor_ = jget<float>(g, "floor", 0.0f);
    const float left = jget<float>(g, "left", 0.0f), right = jget<float>(g, "right", left + cellW_ * static_cast<float>(cellCount_));
    cellX0_ = jget<float>(ce, "x0", left + (right - left - cellW_ * static_cast<float>(cellCount_)) * 0.5f);
    top_ = std::min(floor_ - 64.0f, jget<float>(g, "top", floor_ - 56.0f * 32.0f));  // its vault
    const Json di = g.value("dial", Json::object());
    dial_ = {jget<float>(di, "x", (left + right) * 0.5f), jget<float>(di, "y", floor_ - 1280.0f)};
    dialR_ = std::clamp(jget<float>(di, "radius", dialR_), 64.0f, 1200.0f);
    hands_ = jstr(g, "hands", hands_);
    if (g.contains("sweeps") && g["sweeps"].is_array()) {
        sweeps_.clear();
        for (const auto& v : g["sweeps"])
            if (v.is_string()) sweeps_.push_back(v.get<std::string>());
    }
    periodNow_ = periodFor(1);
    clock_ = std::max(0, periodNow_ - firstS_);  // her first hour `first` s into the fight
    announceAt_ = std::max(0, periodNow_ - warnS_);
}

int SentinelleRoutine::periodFor(int phase) const {
    return periodS_[static_cast<size_t>(std::clamp(phase - 1, 0, static_cast<int>(periodS_.size()) - 1))];
}

int SentinelleRoutine::noonEvery() const {
    return noonEvery_[static_cast<size_t>(std::clamp(phase_ - 1, 0, static_cast<int>(noonEvery_.size()) - 1))];
}

int SentinelleRoutine::safeFor() const {
    return std::min(cellCount_, noonSafe_[static_cast<size_t>(std::clamp(phase_ - 1, 0, static_cast<int>(noonSafe_.size()) - 1))]);
}

int SentinelleRoutine::hoursToNoon() const {
    if (next_ == 12) return 0;
    return std::max(1, noonEvery() - sinceNoon_ - (next_ ? 1 : 0));
}

Rect SentinelleRoutine::cellRect(int k) const {
    const float x = cellX0_ + cellW_ * static_cast<float>(k);
    return {x, top_, cellW_, floor_ - top_};
}

Rect SentinelleRoutine::cellFloor(int k) const {
    const float x = cellX0_ + cellW_ * static_cast<float>(k);
    return {x, floor_ - noonHeight_, cellW_, noonHeight_};
}

// ------------------------------------------------------------------------ the fight
void SentinelleRoutine::step(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) {
    ticks_ = ticks(g);
    const int ph = phase(g);
    if (phase_ > 0 && ph > phase_ && ph == observeFrom_)
        alert(g, "GIGABOSS · La Sentinelle vous observe : chaque heure choisira la loi qui vous contre !", Danger);
    phase_ = ph;
    applyShared(w, g, b);
    if (shownStrike_ > 0) --shownStrike_;
    if (b.alive() && b.maxHp() > 0.0f) {
        const int taken = static_cast<int>(std::lround((1.0f - std::clamp(b.hp() / b.maxHp(), 0.0f, 1.0f)) * static_cast<float>(kUnits)));
        own_ = std::clamp(taken - applied_, own_, kUnits);
    }
    if (!b.alive()) return;
    if (armoured(g)) setFight(g);  // no carapace: her hours are her defence
    remember(w);
    if (exposed(g)) {
        // Put back on time: she stands still, bare, her hours stopped until she wakes.
        b.vel = {0.0f, 0.0f};
        exposedStep(g, w, c, b);
        return;
    }
    if (b.lastStand()) {
        // Her last sweep: no hour any more.
        marks_.clear();
        next_ = 0;
        if (tempoOn_) {
            tempoOn_ = false;
            tempo_ = 1.0f;
            w.setArenaTempo(1.0f);
        }
        return;
    }
    observe(w, b);
    if (next_) {
        countCells(w);
        if (--left_ <= 0) strikeHour(w, c, g, b);
        return;
    }
    ++clock_;
    if (clock_ >= announceAt_) announce(w, g, b);
}

void SentinelleRoutine::remember(GameWorld& w) {
    // Where each seat stands, every observe step (the memory of the Archives: where they were `back` s ago).
    if (trailIn_ > 0) {
        --trailIn_;
        return;
    }
    trailIn_ = std::max(1, observeEveryS_ / 2) - 1;
    auto& row = trail_[static_cast<size_t>(trailAt_)];
    auto& on = trailOn_[static_cast<size_t>(trailAt_)];
    for (int i = 0; i < 8; ++i) {
        on[static_cast<size_t>(i)] = false;
        if (i >= w.teamSize()) continue;
        if (w.member(i).presence != GameWorld::Presence::Playing || !w.playerAt(i).alive()) continue;
        row[static_cast<size_t>(i)] = w.playerAt(i).feet();
        on[static_cast<size_t>(i)] = true;
    }
    trailAt_ = (trailAt_ + 1) % kTrail;
    trailN_ = std::min(kTrail, trailN_ + 1);
}

void SentinelleRoutine::observe(GameWorld& w, const Enemy& b) {
    // « Elle vous observe »: every `every` s, what each player in play does (still, near her, high up, in a pack).
    if (sampleIn_ > 0) {
        --sampleIn_;
        return;
    }
    sampleIn_ = observeEveryS_ - 1;
    const std::vector<int> play = playing(w);
    const Vec2 bc = b.box.bottomCenter();
    for (int i : play) {
        if (i < 0 || i >= 8) continue;
        const Vec2 f = w.playerAt(i).feet();
        Vec2& last = lastSeen_[static_cast<size_t>(i)];
        if ((f - last).lengthSq() < 24.0f * 24.0f) ++seen_[kStill];
        last = f;
        if (std::fabs(f.x - bc.x) < 460.0f && std::fabs(f.y - bc.y) < 320.0f) ++seen_[kNear];
        if (f.y < floor_ - 4.0f * 32.0f) ++seen_[kHigh];
        int close = 0;
        for (int j : play)
            if (j != i && (w.playerAt(j).feet() - f).lengthSq() < 300.0f * 300.0f) ++close;
        if (close >= 3) ++seen_[kPack];
    }
}

int SentinelleRoutine::choose(Gigaboss& g) {
    (void)g;
    reason_.clear();
    if (sinceNoon_ + 1 >= noonEvery()) return 12;
    if (phase_ < observeFrom_) {
        // In order: the next hour (XII only at noon).
        int h = hour_ % 12 + 1;
        if (h == 12) h = 1;
        return h;
    }
    // She counters what most players did during the hour: still → the memory, near her → the brambles, high up → her hands
    // backward (they reach the walkways), in a pack → the frost; never the same law twice in a row (then the instability).
    static const Law counter[4] = {Law::Memoire, Law::Ronces, Law::Rebours, Law::Gel};
    static const char* const why[4] = {"Vous restez immobiles", "Vous restez près d'elle", "Vous restez en hauteur", "Vous restez groupés"};
    int best = -1, bestN = 0;
    for (int k = 0; k < 4; ++k)
        if (seen_[static_cast<size_t>(k)] > bestN) {
            best = k;
            bestN = seen_[static_cast<size_t>(k)];
        }
    Law want = best >= 0 ? counter[best] : Law::Boucle;
    if (best >= 0) reason_ = why[best];
    if (want == lastLaw_) {
        want = lastLaw_ == Law::Instabilite ? Law::Boucle : Law::Instabilite;
        reason_ = "Elle change de loi";
    }
    // The hour of that law nearest ahead of hers on the dial (its numeral the same law, as always).
    for (int d = 1; d <= 12; ++d) {
        const int h = (hour_ + d - 1) % 12 + 1;
        if (h != 12 && lawOf(h) == want) return h;
    }
    return hour_ % 11 + 1;
}

void SentinelleRoutine::announce(GameWorld& w, Gigaboss& g, Enemy& b) {
    next_ = choose(g);
    nextLaw_ = lawOf(next_);
    warnNow_ = next_ == 12 ? noonWarnS_ : warnS_;
    left_ = warnNow_;
    marks_.clear();
    safe_.clear();
    heldNow_ = needNow_ = 0;
    if (next_ == 12) {
        // Midi: a safe cell in each group of cells (the same steps, the same cells on every computer).
        const int n = safeFor();
        const int group = std::max(1, cellCount_ / n);
        for (int k = 0; k < n; ++k) {
            const int span = k == n - 1 ? cellCount_ - group * k : group;
            const uint32_t seed = ticks_ * 2654435761u + static_cast<uint32_t>(noons_) * 40503u + static_cast<uint32_t>(k) * 97u + 0x5e17u;
            const int at = group * k + std::min(span - 1, static_cast<int>(noise(seed) * static_cast<float>(span)));
            safe_.push_back(at);
        }
        countCells(w);
        w.playSound("sounds/story_gong.wav", b.box.center(), 1.0f, 0.8f);
        alert(g, "DANGER · MIDI : ses deux aiguilles se rejoignent ! Tenez les " + std::to_string(n) + " cases sûres du cadran (" + secs(warnNow_) +
                     ") : tenues toutes, elle est remise à l'heure.",
              Danger);
        return;
    }
    markLaw(w, nextLaw_, b);
    w.playSound("sounds/story_tock.wav", b.box.center(), 0.9f, 1.0f);
    std::string text = "L'HEURE · " + std::string(numeral(next_)) + " — " + lawName(nextLaw_) + " : " + advice(nextLaw_) + " !";
    if (!reason_.empty()) text = "ELLE VOUS OBSERVE · " + reason_ + " → " + std::string(numeral(next_)) + " — " + lawName(nextLaw_) + " : " + advice(nextLaw_) + " !";
    alert(g, text, Danger);
}

void SentinelleRoutine::markLaw(GameWorld& w, Law l, const Enemy& b) {
    (void)b;
    const std::vector<int> play = playing(w);
    switch (l) {
        case Law::Ronces:
            // Under each player, where they stand now: the brambles grow from their floor.
            for (int i : play) {
                const Vec2 f = w.playerAt(i).feet();
                marks_.push_back({{f.x - roncesW_ * 0.5f, f.y - roncesH_, roncesW_, roncesH_}, Law::Ronces, i});
            }
            break;
        case Law::Gel: {
            // On the densest pack (its middle: the mean of those around its densest player).
            int best = -1, bestN = -1;
            for (int i : play) {
                int n = 0;
                for (int j : play) n += (w.playerAt(j).center() - w.playerAt(i).center()).lengthSq() < gelR_ * gelR_ ? 1 : 0;
                if (n > bestN) {
                    best = i;
                    bestN = n;
                }
            }
            if (best < 0) break;
            Vec2 sum;
            int n = 0;
            for (int j : play)
                if ((w.playerAt(j).center() - w.playerAt(best).center()).lengthSq() < gelR_ * gelR_) {
                    sum = sum + w.playerAt(j).center();
                    ++n;
                }
            const Vec2 m = sum * (1.0f / static_cast<float>(std::max(1, n)));
            marks_.push_back({{m.x - gelR_, m.y - gelR_, gelR_ * 2.0f, gelR_ * 2.0f}, Law::Gel});
            break;
        }
        case Law::Boucle:
            // The hour before, at the same places (none: its brambles under everyone).
            if (!lastMarks_.empty()) {
                for (const Mark& m : lastMarks_) marks_.push_back({m.area, Law::Boucle, m.seat});
            } else if (lastLaw_ != Law::Rebours && lastLaw_ != Law::Instabilite) {
                markLaw(w, Law::Ronces, b);
                for (Mark& m : marks_) m.law = Law::Boucle;
            }
            break;
        case Law::Memoire: {
            // Where each player stood `back` s ago (the samples of her memory).
            const int every = std::max(1, std::max(1, observeEveryS_ / 2));
            const int back = std::clamp(memoireBackS_ / every, 1, std::max(1, trailN_ - 1));
            const int at = ((trailAt_ - back) % kTrail + kTrail) % kTrail;
            for (int i : play) {
                if (i < 0 || i >= 8 || back >= trailN_ || !trailOn_[static_cast<size_t>(at)][static_cast<size_t>(i)]) continue;
                const Vec2 f = trail_[static_cast<size_t>(at)][static_cast<size_t>(i)];
                marks_.push_back({{f.x - memoireW_ * 0.5f, f.y - memoireH_, memoireW_, memoireH_}, Law::Memoire, i});
            }
            break;
        }
        default: break;
    }
}

void SentinelleRoutine::countCells(GameWorld& w) {
    if (next_ != 12) return;
    const std::vector<int> play = playing(w);
    needNow_ = std::min(static_cast<int>(safe_.size()), static_cast<int>(play.size()));
    heldNow_ = 0;
    for (int k : safe_) {
        const Rect cell = cellFloor(k);
        bool held = false;
        for (int i : play) {
            const Vec2 f = w.playerAt(i).feet();
            held = held || (f.x >= cell.x && f.x <= cell.right() && f.y >= cell.y && f.y <= floor_ + 8.0f);
        }
        heldNow_ += held ? 1 : 0;
    }
}

void SentinelleRoutine::strikeHour(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) {
    const Law law = nextLaw_;
    hour_ = next_;
    next_ = 0;
    ++struck_;
    shownStrike_ = steps(0.6f);
    if (tempoOn_) {
        // The instability's hour is over: the arena's time back to its pace.
        tempoOn_ = false;
        tempo_ = 1.0f;
        w.setArenaTempo(1.0f);
    }
    switch (law) {
        case Law::Ronces:
        case Law::Boucle:
        case Law::Memoire:
        case Law::Gel:
            for (const Mark& m : marks_) {
                const bool frost = m.area.w >= gelR_ * 1.5f && (law == Law::Gel || law == Law::Boucle);
                const float dmg = frost ? gelDamage_ : law == Law::Memoire ? memoireDamage_ : roncesDamage_;
                // The player it was laid under and who left it: a blow dodged (the contributions' « dégâts évités »).
                if (m.seat >= 0 && m.seat < w.teamSize() && w.member(m.seat).presence == GameWorld::Presence::Playing && w.playerAt(m.seat).alive() &&
                    !w.playerAt(m.seat).box.intersects(m.area))
                    c.dodged(m.seat, dmg);
                strike(w, b, m.area, dmg, frost ? 120.0f : 220.0f, lawName(law));
                if (frost && gelSeconds_ > 0.0f)
                    for (int i : playing(w))
                        if (w.playerAt(i).box.intersects(m.area)) w.playerAt(i).applySlow(gelSlow_, gelSeconds_);
                w.particles().emit(frost ? "frost_burst" : law == Law::Memoire ? "rune_glow" : "spore_cloud", {m.area.center().x, m.area.bottom()},
                                   frost ? 2.0f : 1.2f);
            }
            if (law == Law::Boucle && marks_.empty() && (lastLaw_ == Law::Rebours || lastLaw_ == Law::Instabilite)) {
                // The same hour again: her backward sweep, or the arena's tempo once more.
                if (lastLaw_ == Law::Rebours) b.forceAttack(w, reboursAttack_);
                else {
                    tempo_ = tempos_[static_cast<size_t>(std::max(0, instab_ - 1) % static_cast<int>(tempos_.size()))];
                    tempoOn_ = true;
                    w.setArenaTempo(tempo_);
                }
            }
            break;
        case Law::Rebours: b.forceAttack(w, reboursAttack_); break;
        case Law::Instabilite:
            tempo_ = tempos_[static_cast<size_t>(instab_ % static_cast<int>(tempos_.size()))];
            ++instab_;
            tempoOn_ = true;
            w.setArenaTempo(tempo_);
            alert(g, "GIGABOSS · L'instabilité : le temps de l'arène passe à ×" + num(tempo_) + " pour une heure !", Branch);
            break;
        case Law::Midi: {
            countCells(w);
            // On a safe cell at the stroke: the blow of noon dodged.
            for (int i : playing(w)) {
                const Vec2 f = w.playerAt(i).feet();
                for (int k : safe_)
                    if (const Rect cell = cellFloor(k); f.x >= cell.x && f.x <= cell.right() && f.y >= cell.y && f.y <= floor_ + 8.0f) {
                        c.dodged(i, noonDamage_);
                        break;
                    }
            }
            // Outside the safe cells: struck, whatever their height.
            for (int k = 0; k < cellCount_; ++k) {
                if (std::find(safe_.begin(), safe_.end(), k) != safe_.end()) continue;
                strike(w, b, cellRect(k), noonDamage_, 200.0f, lawName(Law::Midi));
            }
            // And past the dial's cells (its margins by the walls).
            const Rect west{cellX0_ - 400.0f, top_, 400.0f, floor_ - top_};
            const Rect east{cellX0_ + cellW_ * static_cast<float>(cellCount_), top_, 400.0f, floor_ - top_};
            strike(w, b, west, noonDamage_, 200.0f, lawName(Law::Midi));
            strike(w, b, east, noonDamage_, 200.0f, lawName(Law::Midi));
            ++noons_;
            sinceNoon_ = 0;
            w.flash({255, 242, 192, 255}, 0.3f);
            w.playSound("sounds/story_gong.wav", b.box.center(), 1.0f, 0.6f);
            if (needNow_ > 0 && heldNow_ >= needNow_) {
                ++held_;
                if (noonStun_ > 0.0f) b.freeze(noonStun_);
                expose(g, w, c, b, "GROUPE · Toutes les cases sûres tenues : la Sentinelle est remise à l'heure ! Frappez-la (dégâts ×" +
                                        num(rules_->exposedMult) + ") !");
            } else {
                alert(g, "GIGABOSS · Midi sonne : " + std::to_string(heldNow_) + " case(s) sûre(s) tenue(s) sur " + std::to_string(needNow_) +
                             " — elle garde son heure.",
                      Danger);
            }
            safe_.clear();
            break;
        }
        default: break;
    }
    if (law != Law::Midi) ++sinceNoon_;
    // What this hour struck comes back with « La même heure » (its own places: never a loop of loops growing).
    if (law == Law::Ronces || law == Law::Gel || law == Law::Memoire) lastMarks_ = marks_;
    else if (law != Law::Boucle) lastMarks_.clear();
    if (law != Law::Boucle) lastLaw_ = law;
    marks_.clear();
    seen_ = {};
    periodNow_ = periodFor(phase_);
    clock_ = 0;
    // Noon is announced longer: the hour before it ends sooner.
    const bool noonNext = sinceNoon_ + 1 >= noonEvery();
    announceAt_ = std::max(steps(0.5f), periodNow_ - (noonNext ? noonWarnS_ : warnS_));
}

// ------------------------------------------------------------------------ her shared health (a guardian of the Horloger)
void SentinelleRoutine::applyShared(GameWorld& w, Gigaboss& g, Enemy& b) {
    // What the other instances took (validated and summed by the server, RAID_STATE): taken here at this same step on every
    // computer of the instance. Zero in her trial arena and in a test: nothing changes.
    const int others = std::clamp<int>(shared(g).others, 0, kUnits);
    if (others <= applied_) return;
    const int add = others - applied_;
    applied_ = others;
    if (!b.alive() || b.maxHp() <= 0.0f) return;
    float amount = static_cast<float>(add) / static_cast<float>(kUnits) * b.maxHp();
    if (others + own_ >= kUnits) amount = std::max(amount, b.hp());  // her whole health gone for the world: she falls here too
    b.wound(w, amount);
    if (add >= 100)
        alert(g, "MONDE · Les autres groupes arrachent " + std::to_string((add + 50) / 100) + " % de sa vie à la Sentinelle !", Branch);
}

void SentinelleRoutine::fell(GameWorld& w, Gigaboss& g) {
    (void)g;
    own_ = std::clamp(kUnits - applied_, own_, kUnits);  // her fall: the rest of her health, this instance's
    marks_.clear();
    lastMarks_.clear();
    safe_.clear();
    next_ = 0;
    if (tempoOn_) {
        tempoOn_ = false;
        tempo_ = 1.0f;
        w.setArenaTempo(1.0f);
    }
}

uint64_t SentinelleRoutine::hash() const {
    uint64_t h = 0x73656e74ULL;
    h = mix(h, (static_cast<uint64_t>(phase_) << 48) | (static_cast<uint64_t>(static_cast<uint32_t>(clock_)) << 16) |
                   static_cast<uint64_t>(static_cast<uint32_t>(announceAt_) & 0xffffu));
    h = mix(h, (static_cast<uint64_t>(hour_) << 40) | (static_cast<uint64_t>(next_) << 32) | (static_cast<uint64_t>(static_cast<uint32_t>(left_)) << 8) |
                   static_cast<uint64_t>(nextLaw_) | (static_cast<uint64_t>(lastLaw_) << 4));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(sinceNoon_)) << 48) | (static_cast<uint64_t>(static_cast<uint32_t>(struck_)) << 24) |
                   (static_cast<uint64_t>(static_cast<uint32_t>(noons_)) << 12) | static_cast<uint64_t>(static_cast<uint32_t>(held_)));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(instab_)) << 32) | static_cast<uint32_t>(tempoMilli()) | (tempoOn_ ? 0x80000000u : 0u));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(applied_)) << 32) | static_cast<uint32_t>(own_));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(heldNow_)) << 8) | static_cast<uint64_t>(static_cast<uint32_t>(needNow_)));
    for (int k = 0; k < 4; ++k) h = mix(h, static_cast<uint64_t>(static_cast<uint32_t>(seen_[static_cast<size_t>(k)])) + static_cast<uint64_t>(k));
    h = mix(h, (static_cast<uint64_t>(static_cast<uint32_t>(sampleIn_)) << 32) | (static_cast<uint64_t>(static_cast<uint32_t>(trailAt_)) << 16) |
                   (static_cast<uint64_t>(static_cast<uint32_t>(trailN_)) << 8) | static_cast<uint64_t>(static_cast<uint32_t>(trailIn_)));
    for (int k : safe_) h = mix(h, static_cast<uint64_t>(k) + 0x100u);
    for (const Mark& m : marks_)
        h = mix(h, static_cast<uint64_t>(std::lround(m.area.x * 4.0f)) ^ (static_cast<uint64_t>(std::lround(m.area.y * 4.0f)) << 24) ^
                       (static_cast<uint64_t>(m.law) << 56));
    for (const Mark& m : lastMarks_) h = mix(h, static_cast<uint64_t>(std::lround(m.area.x * 4.0f)) ^ 0x7u);
    return h;
}

// ------------------------------------------------------------------------ display
void SentinelleRoutine::marks(const GameWorld& w, const Gigaboss& g, std::vector<BossMark>& out) const {
    // Textures only (her sheets, tools/assetgen/characters/boss_o_sentinelle.py, and the laws of the worlds' guardians):
    // never a flat shape.
    const Enemy* b = g.boss(w);
    if (!b || !b->alive()) return;
    const float announced = next_ ? std::clamp(1.0f - static_cast<float>(left_) / static_cast<float>(std::max(1, warnNow_)), 0.0f, 1.0f) : 0.0f;
    // The great dial in the vault: her hour on its hour hand, the minute hand going round the hour (backward its rebours).
    {
        BossMark d;
        d.kind = BossMark::Kind::Clock;
        d.area = {dial_.x - dialR_, dial_.y - dialR_, dialR_ * 2.0f, dialR_ * 2.0f};
        const float frac = next_ ? 1.0f : std::clamp(static_cast<float>(clock_) / static_cast<float>(std::max(1, announceAt_ + warnS_)), 0.0f, 1.0f);
        const float hourAt = static_cast<float>(next_ == 12 || hour_ == 0 ? 12 : hour_ % 12);
        d.width = (lastLaw_ == Law::Rebours && hour_ && lawOf(hour_) == Law::Rebours ? -frac : frac) * 6.2831853f;  // the minute hand
        d.to = {(next_ == 12 ? 0.0f : hourAt / 12.0f * 6.2831853f), 0.0f};                                         // the hour hand
        d.strong = next_ == 12 || shownStrike_ > 0;
        d.progress = announced;
        d.color = next_ == 12 ? Color{255, 255, 255, 255} : kGold;
        out.push_back(d);
    }
    // The numeral of the hour announced over her head (and a moment after it struck).
    if (next_ || shownStrike_ > 0) {
        const int h = next_ ? next_ : hour_;
        BossMark n;
        n.kind = BossMark::Kind::Clip;
        n.area = {b->box.center().x - 56.0f, b->box.y - 132.0f, 112.0f, 112.0f};
        n.clip = "chiffres";
        n.progress = static_cast<float>(h % 12) / 11.0f;
        n.color = kGold;
        n.label = next_ ? std::string(numeral(h)) + " · " + lawName(lawOf(h)) : std::string();
        out.push_back(n);
    }
    // The places of the hour announced: the law of each world drawn with its guardian's own textures.
    for (const Mark& m : marks_) {
        BossMark k;
        switch (m.law) {
            case Law::Ronces:
                k.kind = BossMark::Kind::Clip;
                k.sheet = "animations/jardinier_fx.json";
                k.clip = "vine_grow";
                k.color = kVine;
                break;
            case Law::Memoire:
                k.kind = BossMark::Kind::Zone;
                k.look = "time";
                k.color = kViolet;
                break;
            case Law::Boucle:
                k.kind = BossMark::Kind::Clip;
                k.sheet = "animations/forgeron_fourneau_combat.json";
                k.clip = m.area.w >= gelR_ * 1.5f ? "rembobinage" : "marque";
                k.color = kTime;
                break;
            default:
                k.kind = BossMark::Kind::Zone;
                k.look = "field";
                k.color = kIce;
                break;
        }
        k.area = m.area;
        k.progress = announced;
        out.push_back(k);
    }
    // Midi: the safe cells of the dial (a ring of gold on its floor), the others in warning; the two hands joined on XII.
    if (next_ == 12) {
        for (int c = 0; c < cellCount_; ++c) {
            const bool safe = std::find(safe_.begin(), safe_.end(), c) != safe_.end();
            BossMark k;
            k.kind = BossMark::Kind::Clip;
            k.sheet = "animations/sentinelle_cadran_fx.json";
            k.clip = safe ? "case_sure" : "case_alerte";
            k.strong = true;
            k.width = 64.0f;
            const Rect f = cellFloor(c);
            k.area = {f.x + 8.0f, floor_ - 64.0f, f.w - 16.0f, 64.0f};
            k.color = safe ? kGreen : kRed;
            if (safe) k.label = "Case sûre";
            out.push_back(k);
        }
        for (int hand = 0; hand < 2; ++hand) {
            BossMark k;
            k.kind = BossMark::Kind::Hand;
            k.sheet = hands_;
            k.clip = hand == 0 ? "minute_alerte" : "heure_alerte";
            k.area = {dial_.x, dial_.y, 0.0f, 0.0f};
            k.to = {dial_.x, dial_.y - dialR_ * (hand == 0 ? 0.95f : 0.7f)};
            k.width = hand == 0 ? 40.0f : 52.0f;
            k.progress = announced;
            out.push_back(k);
        }
    }
    // Her giant hands as she sweeps (her lance: the minute hand; backward: the hour hand), from her arm across the arena.
    const AttackDef* a = b->currentAttack();
    if (a && a->type == AttackType::Laser && (b->state() == EnemyState::Telegraph || b->state() == EnemyState::Attack) &&
        std::find(sweeps_.begin(), sweeps_.end(), a->id) != sweeps_.end()) {
        const bool striking = b->state() == EnemyState::Attack;
        float ang = b->laserAngle();
        if (striking) {
            const float prog = a->active > 0.0f ? 1.0f - std::max(0.0f, b->stateTimer()) / a->active : 1.0f;
            ang += a->sweepDegrees * 0.0174533f * b->facing * prog;
        }
        const Vec2 o = b->attackOrigin();
        BossMark k;
        k.kind = BossMark::Kind::Hand;
        k.sheet = hands_;
        const bool backward = a->sweepDegrees < 0.0f;
        k.clip = std::string(backward ? "heure" : "minute") + (striking ? "" : "_alerte");
        k.area = {o.x, o.y, 0.0f, 0.0f};
        k.to = o + Vec2{std::cos(ang), std::sin(ang)} * a->laserLength;
        k.width = 56.0f;
        k.strong = striking;
        out.push_back(k);
    }
}

void SentinelleRoutine::lines(const GameWorld& w, const Gigaboss& g, std::vector<BossLine>& out) const {
    (void)w;
    const std::string ph = "phase " + std::to_string(std::max(1, g.phase())) + " / 3";
    out.push_back({"→", "Vaincre la Sentinelle · " + ph + " : lisez le chiffre de chaque heure, passez derrière ses aiguilles.", kGold});
    if (next_ == 12) {
        out.push_back({secs(left_), "MIDI : tenez les cases sûres du cadran, sur le sol (" + std::to_string(heldNow_) + " / " + std::to_string(needNow_) +
                                        ") pour la remettre à l'heure.",
                       heldNow_ >= needNow_ && needNow_ > 0 ? kGreen : kRed});
    } else if (next_) {
        out.push_back({secs(left_), std::string(numeral(next_)) + " — " + lawName(nextLaw_) + " : " + advice(nextLaw_) + ".", kRed});
    } else {
        const int h = hour_ % 12 + 1;
        out.push_back({secs(announceIn()), observing() ? "Prochaine heure : elle choisira la loi qui vous contre." :
                                                         "Prochaine heure : " + std::string(numeral(h == 12 && hoursToNoon() > 1 ? 1 : h)) + ".",
                       kGold});
    }
    if (next_ != 12) out.push_back({"XII", "Midi dans " + std::to_string(hoursToNoon()) + " heure(s) : tenez alors toutes les cases sûres.", kTime});
    if (observing())
        out.push_back({"◉", "Elle vous observe : immobiles " + std::to_string(seen_[kStill]) + ", près d'elle " + std::to_string(seen_[kNear]) +
                                ", en hauteur " + std::to_string(seen_[kHigh]) + ", groupés " + std::to_string(seen_[kPack]) + ".",
                       kViolet});
    if (tempoOn_) out.push_back({"×" + num(tempo_), "L'instabilité : le temps de l'arène change jusqu'à la prochaine heure.", kTime});
}

void SentinelleRoutine::threats(const Gigaboss& g, std::vector<Vec2>& out) const {
    (void)g;
    for (const Mark& m : marks_) out.push_back({m.area.center().x, m.area.bottom()});
    for (int k : safe_) out.push_back({cellFloor(k).center().x, floor_});
}

std::unique_ptr<GigabossRoutine> makeSentinelleRoutine() { return std::make_unique<SentinelleRoutine>(); }

}  // namespace cosmic::raid
