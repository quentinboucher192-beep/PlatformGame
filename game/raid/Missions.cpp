#include "game/raid/Missions.h"

#include <algorithm>
#include <cstring>

#include "game/enemies/Enemy.h"
#include "game/player/Player.h"
#include "game/powers/Power.h"

namespace cosmic::raid {

namespace {
using P = GameWorld::Presence;

uint64_t mix(uint64_t h, uint64_t v) {
    h ^= v + 0x9E3779B97F4A7C15ULL + (h << 6) + (h >> 2);
    return h * 0x100000001B3ULL;
}
uint64_t bits(float f) {
    uint32_t u = 0;
    std::memcpy(&u, &f, sizeof u);
    return u;
}
int popcount(uint8_t v) {
    int n = 0;
    for (; v; v &= static_cast<uint8_t>(v - 1)) ++n;
    return n;
}
bool interactPressed(const InputFrame& f) { return (f.pressed >> static_cast<int>(Action::Interact)) & 1u; }

/// The powers a carrier cannot use: the dashes and the shots (docs/HORLOGER.md « Porter des pièces »).
bool forbiddenWhileCarrying(const std::string& id) {
    static const char* kIds[] = {"dash", "air_dash", "wave", "charge_shot", "boomerang", "boomerang_charge", "plasma_bomb"};
    for (const char* k : kIds)
        if (id == k) return true;
    return false;
}

/// The blows and shots that wind a key.
bool winds(const std::string& power) {
    return power == "melee" || power == "wave" || power == "charge_shot" || power == "boomerang" || power == "impulse";
}

std::string shortLabel(const MissionRules& m) { return m.label.substr(0, m.label.find(" (")); }
}  // namespace

bool Missions::available(const MissionRules& m, uint32_t mask) { return ambushesLeft(m, mask) == 0; }

int Missions::ambushesLeft(const MissionRules& m, uint32_t mask) {
    int n = 0;
    for (int a : m.ambushIndex) n += a >= 0 && !Branch::done(mask, a) ? 1 : 0;
    return n;
}

int Missions::springSteps(const MissionRules& m, int playing) {
    // Fewer players: more time to go round the keys (alone, two and a half times as long).
    const float k = playing <= 1 ? 2.5f : playing == 2 ? 1.8f : playing == 3 ? 1.5f : playing <= 5 ? 1.25f : 1.0f;
    return std::max(1, static_cast<int>(std::lround(m.seconds * k * static_cast<float>(kSimHz))));
}

std::vector<int> Missions::plateNeeds(const MissionRules& m, int playing) {
    std::vector<int> out;
    int budget = std::max(0, playing - 1);  // one works the lever
    for (const MissionPlate& p : m.plates) {
        const int n = std::min(p.players, budget);
        out.push_back(n);
        budget -= n;
    }
    return out;
}

uint8_t Missions::inPlay(const GameWorld& w) {
    uint8_t out = 0;
    for (int i = 0; i < w.teamSize() && i < kMaxInstancePlayers; ++i) {
        const Player& pl = w.playerAt(i);
        if (w.member(i).presence == P::Playing && pl.alive() && !pl.respawning()) out |= static_cast<uint8_t>(1u << i);
    }
    return out;
}

void Missions::load(const ZoneRules& rules, uint32_t mask) {
    states_.assign(rules.missions.size(), MissionState{});
    for (size_t k = 0; k < rules.missions.size(); ++k) {
        const MissionRules& m = rules.missions[k];
        MissionState& s = states_[k];
        s.done = Branch::done(mask, m.index);
        for (const Vec2& at : m.pieces) {
            MissionPiece p;
            p.at = p.home = at;
            p.delivered = s.done;
            s.pieces.push_back(p);
        }
        s.wind.assign(m.keys.size(), 0);
        s.waveTimer = 2 * kSimHz;  // Wind, Hold: their first reinforcements 2 s after the mission is under way
    }
}

int Missions::carrierPiece(int seat, int* mission) const {
    for (size_t k = 0; k < states_.size(); ++k)
        for (size_t p = 0; p < states_[k].pieces.size(); ++p)
            if (states_[k].pieces[p].carrier == seat) {
                if (mission) *mission = static_cast<int>(k);
                return static_cast<int>(p);
            }
    return -1;
}

void Missions::before(const GameWorld& w, InputFrame* frames, int count) {
    for (int i = 0; i < count && i < w.teamSize() && i < kMaxInstancePlayers; ++i) {
        const Player& pl = w.playerAt(i);
        health_[i] = pl.health;
        if (carrierPiece(i) < 0) continue;
        // Carrying: neither dash nor shot. The keys of those powers are taken off the frame (the replays keep the frame
        // as the player sent it: this rule is the same on every computer, at every replay).
        InputFrame& f = frames[i];
        for (const auto& pw : pl.powers()) {
            if (!forbiddenWhileCarrying(pw->id())) continue;
            const int key = static_cast<int>(pw->key());
            if (key >= 0 && key < InputFrame::kActions) {
                const uint32_t bit = ~(1u << key);
                f.held &= bit;
                f.pressed &= bit;
                f.released &= bit;
            }
            if (pw->id() == "charge_shot") {  // its shot comes from the attack key held then released
                const uint32_t bit = ~(1u << static_cast<int>(Action::Attack));
                f.held &= bit;
                f.pressed &= bit;
                f.released &= bit;
            }
        }
    }
}

void Missions::drop(GameWorld& w, MissionPiece& p, int seat) {
    p.carrier = -1;
    p.vy = 0.0f;
    if (seat >= 0 && seat < w.teamSize()) p.at = w.playerAt(seat).feet();
}

void Missions::fall(const GameWorld& w, MissionPiece& p) const {
    const Rect bounds = w.level().bounds;
    if (p.at.y >= std::min(bounds.bottom(), w.level().effectiveKillY()) - 2.0f || p.at.x < bounds.x || p.at.x > bounds.right()) {
        // Into the void: back to its place.
        p.at = p.home;
        p.vy = 0.0f;
        return;
    }
    Rect box = pieceBox(p.at);
    const PhysicsWorld& ph = w.physics();
    if (ph.groundBelow(box)) {
        p.vy = 0.0f;
        return;
    }
    p.vy = std::min(p.vy + 900.0f * kSimDt, 600.0f);
    const MoveResult r = ph.move(box, {0.0f, p.vy * kSimDt});
    p.at = box.bottomCenter();
    if (r.hitBottom) p.vy = 0.0f;
}

void Missions::clearFoes(GameWorld& w, MissionState& s) {
    for (uint32_t uid : s.foes)
        if (Enemy* e = w.findEnemy(uid); e && e->alive()) e->despawn();
    s.foes.clear();
}

size_t Missions::waveSize(size_t listed, int playing) {
    if (listed == 0 || playing >= 4) return listed;
    // Fewer than four players in play: a share of it (its first ones: the guardian first), never none.
    return std::max<size_t>(1, (listed * static_cast<size_t>(std::max(1, playing)) + 3) / 4);
}

void Missions::waves(GameWorld& w, const MissionRules& m, MissionState& s, bool engaged, size_t cap, int playing) {
    s.foes.erase(std::remove_if(s.foes.begin(), s.foes.end(),
                                [&](uint32_t uid) {
                                    const Enemy* e = w.findEnemy(uid);
                                    return !e || !e->alive();
                                }),
                 s.foes.end());
    if (!engaged || m.waves.empty()) return;
    // HORLOGER_REVISION 2 (docs/HORLOGER.md §16, « aucune réapparition infinie »): the waves of its list, each once, never
    // again in a loop: a mission has a finite number of foes (those of a wave slain never come back).
    if (s.wave >= static_cast<int>(m.waves.size())) return;
    if (--s.waveTimer > 0) return;
    s.waveTimer = std::max(1, static_cast<int>(std::lround(m.every * static_cast<float>(kSimHz))));
    if (s.foes.size() >= cap) return;
    const std::vector<MissionSpawn>& wave = m.waves[static_cast<size_t>(s.wave)];
    const size_t n = std::min(wave.size(), waveSize(wave.size(), playing));
    for (size_t i = 0; i < n; ++i) {
        const MissionSpawn& sp = wave[i];
        if (Enemy* e = w.spawnEnemy(sp.enemy, sp.at, sp.at.x > m.target.center().x, "mission:" + m.id, 64.0f)) s.foes.push_back(e->uid());
    }
    ++s.wave;
}

int Missions::wavesLeft(const MissionRules& m, const MissionState& s) { return std::max(0, static_cast<int>(m.waves.size()) - s.wave); }

void Missions::release(GameWorld& w, int seat) {
    for (MissionState& s : states_)
        for (MissionPiece& p : s.pieces)
            if (p.carrier == seat) drop(w, p, seat);
}

void Missions::sync(GameWorld& w, const ZoneRules& rules, uint32_t mask) {
    for (size_t k = 0; k < states_.size() && k < rules.missions.size(); ++k) {
        MissionState& s = states_[k];
        if (s.done || !Branch::done(mask, rules.missions[k].index)) continue;
        s.done = true;
        clearFoes(w, s);
        for (MissionPiece& p : s.pieces) {
            p.carrier = -1;
            p.delivered = true;
        }
    }
}

void Missions::after(GameWorld& w, const InputFrame* frames, int count, const ZoneRules& rules, uint32_t mask, std::vector<MissionHit>& hits,
                     std::vector<MissionDone>& done, std::vector<std::string>& alerts) {
    const uint8_t playing = inPlay(w);
    const int nPlaying = popcount(playing);
    const int n = std::min({count, w.teamSize(), kMaxInstancePlayers});
    auto pressed = [&](int i) { return i < n && ((playing >> i) & 1u) && interactPressed(frames[i]); };
    for (size_t k = 0; k < states_.size() && k < rules.missions.size(); ++k) {
        const MissionRules& m = rules.missions[k];
        MissionState& s = states_[k];
        if (s.done) continue;
        const bool avail = available(m, mask);
        bool finished = false;
        switch (m.kind) {
            case MissionKind::Carry: {
                for (MissionPiece& p : s.pieces) {
                    if (p.delivered) continue;
                    if (p.carrier >= 0) {
                        const int c = p.carrier;
                        const bool keeps = c < n && ((playing >> c) & 1u) && w.playerAt(c).health >= health_[c];
                        if (!keeps) {
                            drop(w, p, c);
                            if (c < w.teamSize() && w.member(c).presence == P::Playing) w.hint("Touché : vous lâchez la pièce", 2.5f, c);
                            continue;
                        }
                        p.at = w.playerAt(c).feet();
                        if (m.target.intersects(w.playerAt(c).box)) {
                            p.delivered = true;
                            p.carrier = -1;
                            ++s.delivered;
                            s.helpers |= p.carried;
                            alerts.push_back("GROUPE · " + shortLabel(m) + " : pièce posée (" + std::to_string(s.delivered) + " / " + std::to_string(m.need) + ")");
                        }
                    } else {
                        fall(w, p);
                    }
                }
                if (avail)
                    for (int i = 0; i < n; ++i) {
                        if (!pressed(i) || carrierPiece(i) >= 0) continue;
                        const Rect reach = w.playerAt(i).box.expanded(kPickupReach);
                        for (MissionPiece& p : s.pieces) {
                            if (p.delivered || p.carrier >= 0 || !pieceBox(p.at).intersects(reach)) continue;
                            p.carrier = i;
                            p.carried |= static_cast<uint8_t>(1u << i);
                            health_[i] = w.playerAt(i).health;
                            w.hint("Pièce prise : portez-la au mécanisme du puits (ni dash ni tir)", 3.0f, i);
                            break;
                        }
                    }
                finished = s.delivered >= m.need;
                break;
            }
            case MissionKind::Wind: {
                if (s.wind.size() != m.keys.size()) s.wind.assign(m.keys.size(), 0);
                const int spring = springSteps(m, nPlaying);
                if (avail)
                    for (const MissionHit& h : hits) {
                        if (h.who < 0 || h.who >= kMaxInstancePlayers || !winds(h.power)) continue;
                        for (size_t key = 0; key < m.keys.size(); ++key)
                            if (h.area.intersects(m.keys[key])) {
                                s.wind[key] = spring;
                                s.helpers |= static_cast<uint8_t>(1u << h.who);
                            }
                    }
                bool all = !s.wind.empty(), any = false;
                for (int v : s.wind) {
                    all = all && v > 0;
                    any = any || v > 0;
                }
                if (avail && all) {
                    finished = true;
                    break;
                }
                waves(w, m, s, avail && any, 6, nPlaying);  // its reinforcements while a key is wound (its list, once)
                bool ranDown = false;
                for (int& v : s.wind)
                    if (v > 0 && --v == 0) ranDown = true;
                if (ranDown) {
                    // Said to the players near the keys only (each one's own hint).
                    for (int i = 0; i < n; ++i) {
                        if (!((playing >> i) & 1u)) continue;
                        bool near = false;
                        for (const Rect& r : m.keys) near = near || r.expanded(480.0f).intersects(w.playerAt(i).box);
                        if (near) w.hint("Une clé s'est déroulée : remontez-la !", 2.0f, i);
                    }
                }
                break;
            }
            case MissionKind::Hold: {
                if (!avail) break;
                const std::vector<int> needs = plateNeeds(m, nPlaying);
                bool held = true;
                int missing = 0;
                uint8_t on = 0;
                for (size_t q = 0; q < m.plates.size(); ++q) {
                    int k2 = 0;
                    for (int i = 0; i < n; ++i)
                        if (((playing >> i) & 1u) && m.plates[q].rect.intersects(w.playerAt(i).box)) {
                            ++k2;
                            on |= static_cast<uint8_t>(1u << i);
                        }
                    if (k2 < needs[q]) {
                        held = false;
                        missing += needs[q] - k2;
                    }
                }
                waves(w, m, s, on != 0, 6, nPlaying);  // its reinforcements while a player holds a plate (its list, once)
                for (int i = 0; i < n; ++i) {
                    if (!pressed(i) || !m.target.intersects(w.playerAt(i).box)) continue;
                    if (held) {
                        s.helpers |= static_cast<uint8_t>(on | (1u << i));
                        finished = true;
                        break;
                    }
                    w.hint("Le levier résiste : il manque " + std::to_string(missing) + " joueur(s) sur les plaques", 2.5f, i);
                }
                break;
            }
            case MissionKind::Defend: {
                const int total = std::max(1, static_cast<int>(std::lround(m.seconds * static_cast<float>(kSimHz))));
                const int full = m.hp * kSimHz;
                if (!s.started && avail)
                    for (int i = 0; i < n; ++i)
                        if (pressed(i) && m.target.expanded(16.0f).intersects(w.playerAt(i).box)) {
                            s.started = true;
                            s.progress = 0;
                            s.hp = full;
                            s.waveTimer = 0;
                            s.steps = 0;
                            s.helpers |= static_cast<uint8_t>(1u << i);
                            alerts.push_back("GROUPE · " + shortLabel(m) + " : la réparation commence, défendez-le !");
                            break;
                        }
                if (!s.started) break;
                ++s.steps;
                // Its foes (a wave every `every` seconds, the waves of its list once, never more than twelve at once), those
                // near it biting it.
                waves(w, m, s, true, 12, nPlaying);
                const Rect zone = m.target.expanded(m.radius);
                int near = 0;
                for (uint32_t uid : s.foes)
                    if (const Enemy* e = w.findEnemy(uid); e && !e->dormant() && e->box.intersects(zone)) ++near;
                // Bitten by its foes near it; none near: its health comes back (twice as fast as one foe takes it).
                s.hp = near > 0 ? s.hp - near * m.damage : std::min(full, s.hp + 2 * m.damage);
                if (s.hp <= 0) {
                    ++s.setbacks;
                    s.progress = std::max(0, s.progress - total / 4);
                    s.hp = full / 2;
                    alerts.push_back("GROUPE · " + shortLabel(m) + " : le mécanisme cède, la réparation recule !");
                } else if (static_cast<int64_t>(s.hp) * 100 < static_cast<int64_t>(full) * kDamagedPercent) {
                    if ((s.steps & 3) == 0) s.progress = std::max(0, s.progress - 1);  // too damaged: the repair goes back
                } else {
                    ++s.progress;
                }
                const Rect around = m.target.expanded(m.radius * 2.0f);
                for (int i = 0; i < n; ++i)
                    if (((playing >> i) & 1u) && around.intersects(w.playerAt(i).box)) s.helpers |= static_cast<uint8_t>(1u << i);
                finished = s.progress >= total;
                break;
            }
        }
        if (!finished) continue;
        s.done = true;
        clearFoes(w, s);
        for (MissionPiece& p : s.pieces)
            if (p.carrier >= 0) p.carrier = -1;
        done.push_back({static_cast<int>(k), s.helpers});
    }
    hits.clear();
}

Missions::View Missions::view(const MissionRules& m, size_t index, const GameWorld& w, uint32_t mask) const {
    View v;
    v.available = available(m, mask);
    v.done = Branch::done(mask, m.index) || (index < states_.size() && states_[index].done);
    if (index >= states_.size()) return v;
    const MissionState& s = states_[index];
    switch (m.kind) {
        case MissionKind::Carry:
            v.progress = m.need > 0 ? static_cast<float>(s.delivered) / static_cast<float>(m.need) : 1.0f;
            v.count = std::to_string(s.delivered) + " / " + std::to_string(m.need) + " pièces";
            break;
        case MissionKind::Wind: {
            int wound = 0;
            for (int x : s.wind) wound += x > 0 ? 1 : 0;
            v.progress = m.keys.empty() ? 1.0f : static_cast<float>(wound) / static_cast<float>(m.keys.size());
            v.count = std::to_string(wound) + " / " + std::to_string(m.keys.size()) + " clés remontées";
            break;
        }
        case MissionKind::Hold: {
            const uint8_t playing = inPlay(w);
            const std::vector<int> needs = plateNeeds(m, popcount(playing));
            int on = 0, need = 0;
            for (size_t q = 0; q < m.plates.size(); ++q) {
                int k = 0;
                for (int i = 0; i < w.teamSize() && i < kMaxInstancePlayers; ++i)
                    if (((playing >> i) & 1u) && m.plates[q].rect.intersects(w.playerAt(i).box)) ++k;
                on += std::min(k, needs[q]);
                need += needs[q];
            }
            v.progress = need > 0 ? static_cast<float>(on) / static_cast<float>(need) : 0.0f;
            v.count = need > 0 ? std::to_string(on) + " / " + std::to_string(need) + " sur les plaques" : std::string("aucune plaque à tenir : le levier suffit");
            break;
        }
        case MissionKind::Defend: {
            const int total = std::max(1, static_cast<int>(std::lround(m.seconds * static_cast<float>(kSimHz))));
            v.started = s.started;
            v.progress = std::clamp(static_cast<float>(s.progress) / static_cast<float>(total), 0.0f, 1.0f);
            v.hpPercent = s.started ? std::clamp(s.hp * 100 / std::max(1, m.hp * kSimHz), 0, 100) : 100;
            v.damaged = s.started && v.hpPercent < kDamagedPercent;
            v.count = s.started ? std::to_string(static_cast<int>(v.progress * 100.0f)) + " % réparé · santé " + std::to_string(v.hpPercent) + " %"
                                : std::string("à lancer : Interagir au mécanisme");
            break;
        }
    }
    if (v.done) v.progress = 1.0f;
    return v;
}

uint64_t Missions::hash() const {
    uint64_t h = 0x4D495353494F4E53ULL;  // "MISSIONS"
    for (const MissionState& s : states_) {
        h = mix(h, (s.done ? 1u : 0u) | (static_cast<uint64_t>(s.helpers) << 8) | (static_cast<uint64_t>(s.delivered) << 16));
        for (const MissionPiece& p : s.pieces) {
            h = mix(h, bits(p.at.x) | (bits(p.at.y) << 32));
            h = mix(h, static_cast<uint64_t>(p.carrier + 1) | (static_cast<uint64_t>(p.delivered) << 8) | (static_cast<uint64_t>(p.carried) << 16) |
                           (bits(p.vy) << 32));
        }
        for (int v : s.wind) h = mix(h, static_cast<uint32_t>(v));
        h = mix(h, static_cast<uint32_t>(s.waveTimer) | (static_cast<uint64_t>(s.wave) << 32));
        for (uint32_t uid : s.foes) h = mix(h, uid);
        if (s.started) {
            h = mix(h, static_cast<uint32_t>(s.progress) | (static_cast<uint64_t>(static_cast<uint32_t>(s.hp)) << 32));
            h = mix(h, static_cast<uint32_t>(s.setbacks) | (static_cast<uint64_t>(s.steps) << 32));
        }
    }
    return h;
}

}  // namespace cosmic::raid
