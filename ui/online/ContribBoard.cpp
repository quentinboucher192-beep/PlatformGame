#include "ui/online/ContribBoard.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>

#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/levels/LevelTimer.h"
#include "game/online/Raids.h"
#include "game/raid/AsterionHeartRoutine.h"
#include "game/raid/Horloger.h"
#include "game/raid/RaidBranch.h"
#include "game/raid/RaidRun.h"
#include "game/raid/RaidSimulation.h"
#include "ui/online/ContribTable.h"
#include "ui/screens/CreatureArt.h"
#include "ui/screens/DomeArt.h"
#include "ui/widgets/UIContext.h"

namespace cosmic::contribboard {

namespace {

constexpr Color kCyan{94, 224, 255, 255};
constexpr Color kGold{255, 205, 110, 255};
constexpr Color kGreen{110, 225, 150, 255};
constexpr Color kAmber{255, 180, 74, 255};
constexpr Color kViolet{201, 168, 255, 255};
constexpr Color kInk{226, 236, 245, 255};
constexpr Color kDim{140, 160, 185, 255};
constexpr Color kMe{255, 210, 122, 255};
constexpr Color kFrame{58, 74, 114, 255};

std::vector<Rect> gTexts;

/// The palette of the seats (the same as the raid's names over the players): this computer's player wears gold.
Color seatColor(int seat, bool me) {
    static const Color kSeats[8] = {{62, 230, 214, 255},  {255, 122, 184, 255}, {124, 240, 168, 255}, {159, 216, 255, 255},
                                    {255, 176, 74, 255},  {201, 168, 255, 255}, {255, 236, 140, 255}, {255, 138, 138, 255}};
    return me ? kMe : kSeats[std::clamp(seat, 0, 7)];
}

/// A mission's name (its label without its « (…) »).
std::string missionName(const std::string& label) { return label.substr(0, label.find(" (")); }

/// The enemies of the raids' sheets: Asterion's part → its gigaboss, its heart; L'Horloger's world → its guardian.
const std::map<std::string, std::string>& sheetEnemies() {
    static std::map<std::string, std::string> out;
    static bool loaded = false;
    if (loaded) return out;
    loaded = true;
    if (auto j = FileUtil::loadJson(Paths::dataDir() / "raids" / "asterion_sheets.json")) {
        for (const Json& e : jfield(*j, "gigaboss", Json::array())) out[jstr(e, "part")] = jstr(e, "enemy");
        const Json heart = jfield(*j, "heart", Json());
        if (heart.is_object()) out[jstr(heart, "part", raid::kHeartPart)] = jstr(heart, "enemy");
    }
    if (auto j = FileUtil::loadJson(Paths::dataDir() / "raids" / "horloger_sheets.json"))
        for (const Json& e : jfield(*j, "gigaboss", Json::array())) out["horloger:" + jstr(e, "part")] = jstr(e, "enemy");
    return out;
}

Entry* entryAt(Model& m, const std::string& branch) {
    const int i = entryOf(m, branch);
    return i >= 0 ? &m.entries[static_cast<size_t>(i)] : nullptr;
}

/// A line put in an entry: merged with the same player of the same group.
void putLine(Entry& e, const Line& l) {
    for (Line& o : e.lines)
        if (o.group == l.group && o.name == l.name && o.verbatim == l.verbatim) {
            o.s.add(l.s);
            o.me = o.me || l.me;
            return;
        }
    e.lines.push_back(l);
}

void fromRecord(Stats& s, const raid::Contribution& c) {
    s.record = true;
    s.bossDamage += c.bossDamage;
    s.damage += c.damage;
    s.avoided += c.avoided;
    s.blocks += c.blocks;
    s.rescues += c.rescues;
    s.vents += c.vents;
    s.weakPoints += c.weakPoints;
    s.objectives += c.objectives;
    s.ticks += c.ticks;
    s.atFall = s.atFall || c.gigaboss;
}

void fromZones(Stats& s, const raid::ZoneContribution& z) {
    s.zonesV2 = (s.zones ? s.zonesV2 : true) && z.v2;
    s.zones = true;
    s.zoneBoss += z.bossDamage;
    s.zoneDamage += z.damage;
    s.miniDamage += z.miniDamage;
    s.support += z.support;
    s.mechanisms += z.mechanisms;
    s.zoneObjectives += z.objectives;
    s.deaths += z.deaths;
    s.revives += z.revives;
    s.revived += z.revived;
}

/// An instance's numbers in its branch's entry (L'Horloger: and in the Dôme's).
void addInstance(Model& m, int group, const raid::Branch& b, const std::vector<raid::Contribution>& records, const std::vector<raid::ZoneContribution>& rows,
                 const std::vector<raid::RaidRun::MissionLog>& logs, const SeatFn& who) {
    Entry* e = entryAt(m, b.id);
    if (!e) return;
    std::map<std::pair<int, uint32_t>, Stats> per;
    for (const raid::Contribution& c : records)
        if (c.seat >= 0) fromRecord(per[{c.seat, c.from}], c);
    for (const raid::ZoneContribution& z : rows)
        if (z.seat >= 0) fromZones(per[{z.seat, z.from}], z);
    for (const raid::RaidRun::MissionLog& l : logs) {
        if (l.index < 0 || l.index >= static_cast<int>(b.objectives.size())) continue;
        const std::string name = missionName(b.objectives[static_cast<size_t>(l.index)].label);
        for (int seat = 0; seat < 8; ++seat) {
            if (!((l.helpers >> seat) & 1u)) continue;
            // The holder of that seat at that step (the newest one before it).
            std::optional<std::pair<int, uint32_t>> key;
            for (const auto& [k, s] : per)
                if (k.first == seat && k.second <= l.tick && (!key || k.second > key->second)) key = k;
            if (!key) key = std::pair<int, uint32_t>{seat, 0u};
            per[*key].missions.push_back(name);
        }
    }
    Entry* dome = b.horloger() && !b.isFinal() ? entryAt(m, "dome") : nullptr;
    for (const auto& [k, s] : per) {
        bool later = false;
        for (const auto& [o, os] : per) later = later || (o.first == k.first && o.second > k.second);
        const Seat st = who(k.first, later);
        Line l;
        l.name = st.name;
        l.verbatim = st.verbatim;
        l.color = st.color;
        l.me = st.me && !later;
        l.group = group;
        l.s = s;
        putLine(*e, l);
        if (dome) putLine(*dome, l);
    }
}

/// The boss objective of a branch (role « gigaboss »), its index, -1 none.
int gigabossIndex(const raid::Branch& b) {
    for (const raid::ObjectiveInfo& o : b.objectives)
        if (o.role == "gigaboss") return o.index;
    return -1;
}

float readable(UIContext& ui, float ref) { return std::max(ref, 11.5f / ui.scale()); }
float lineH(UIContext& ui, FontFace f, float ref) { return ui.text().measure("0", f, ui.s(ref)).y; }
float width(UIContext& ui, const std::string& t, FontFace f, float ref) { return ui.text().measure(t, f, ui.s(ref)).x; }

/// A text drawn, its box kept (inside the scroll region drawn now: its visible part).
Vec2 label(UIContext& ui, const std::string& t, Vec2 pos, float size, Color c, Align a, FontFace f, const Rect* clip = nullptr) {
    const Vec2 sz = ui.label(t, pos, size, c, a, f, VAlign::Middle);
    Rect b{a == Align::Left ? pos.x : a == Align::Center ? pos.x - sz.x * 0.5f : pos.x - sz.x, pos.y - sz.y * 0.5f, sz.x, sz.y};
    if (clip) {
        if (!clip->intersects(b)) return sz;
        b = clip->intersection(b);
    }
    if (sz.x > 0.0f) gTexts.push_back(b);
    return sz;
}

/// `t` shortened to `room` (translated first), drawn; `verbatim`: a player's words.
Vec2 fitted(UIContext& ui, const std::string& t, Vec2 pos, float size, float room, Color c, Align a, FontFace f, bool verbatim = false,
            const Rect* clip = nullptr) {
    if (room < ui.s(8)) return {};
    std::optional<i18n::Verbatim> v;
    if (verbatim) v.emplace();
    const std::string shown = ui.elide(t, f, size, room);
    return label(ui, shown, pos, size, c, a, f, clip);
}

/// The words of `t` (translated, unless `translated`: already in the language shown) in at most `maxLines` lines of
/// `room` (the last one shortened).
std::vector<std::string> wrap(UIContext& ui, const std::string& t, FontFace f, float size, float room, int maxLines, bool translated = false) {
    const std::string text = translated ? t : i18n::tr(t);
    std::vector<std::string> words, lines;
    std::string w;
    for (char ch : text) {
        if (ch == ' ') {
            if (!w.empty()) words.push_back(w);
            w.clear();
        } else {
            w += ch;
        }
    }
    if (!w.empty()) words.push_back(w);
    std::string cur;
    size_t i = 0;
    for (; i < words.size(); ++i) {
        const std::string next = cur.empty() ? words[i] : cur + " " + words[i];
        if (cur.empty() || ui.text().measure(next, f, ui.s(size)).x <= room) {
            cur = next;
            continue;
        }
        lines.push_back(cur);
        cur = words[i];
        if (static_cast<int>(lines.size()) == maxLines - 1) {
            for (size_t k = i + 1; k < words.size(); ++k) cur += " " + words[k];
            i = words.size();
            break;
        }
    }
    if (!cur.empty()) lines.push_back(cur);
    for (std::string& l : lines) l = i18n::keep(ui.elide(i18n::keep(l), f, size, room));
    return lines;
}

Color lifeColor(const Entry& e) {
    switch (e.life) {
        case Life::Fallen: return kGreen;
        case Life::Fighting: return kAmber;
        case Life::Sealed: return kViolet;
        default: return kDim;
    }
}

/// A life bar: its health (green to red), fallen empty, a phase alone grey.
void lifeBar(UIContext& ui, const Rect& b, const Entry& e) {
    HudArt art(ui.r(), ui.app().resources());
    const float rad = std::min(b.h * 0.5f, ui.s(4));
    art.panel(b, rad, Color{8, 11, 26, 255});
    if (e.kind == Entry::Kind::Dome) {
        int known = 0, sum = 0;
        for (const World& w : e.worlds)
            if (w.repair >= 0) {
                ++known;
                sum += w.repair;
            }
        if (known > 0) art.panel({b.x, b.y, b.w * static_cast<float>(sum) / (100.0f * static_cast<float>(e.worlds.size())), b.h}, rad, kGold.withAlpha(200));
    } else if (e.life == Life::Fighting && e.health >= 0.0f) {
        const float h = std::clamp(e.health, 0.0f, 1.0f);
        auto mix = [](Color a, Color c, float k) {
            return Color{static_cast<uint8_t>(a.r + (c.r - a.r) * k), static_cast<uint8_t>(a.g + (c.g - a.g) * k), static_cast<uint8_t>(a.b + (c.b - a.b) * k), 255};
        };
        const Color red{214, 52, 60, 255}, amber{232, 170, 48, 255}, green{58, 196, 104, 255};
        const Color col = h >= 0.5f ? mix(amber, green, (h - 0.5f) * 2.0f) : mix(red, amber, h * 2.0f);
        if (b.w * h >= 1.0f) art.panel({b.x, b.y, b.w * h, b.h}, rad, col);
    } else if (e.life == Life::Fighting) {
        art.panel(b, rad, Color{70, 80, 104, 255});  // a phase alone: no length invented
    }
    art.rim(b, rad, kFrame, std::max(1.0f, ui.s(1)));
}

/// A choice (« GROUPE ‹ Raid entier › »): ← → on it, a click on an arrow, A / Entrée the next one.
void choice(UIContext& ui, const Nav& nav, const char* id, const Rect& r, const std::string& title, const std::string& value, bool verbatim, int& index,
            int count) {
                HudArt art(ui.r(), ui.app().resources());
    nav.stop(id, true);
    bool hov = false;
    const bool act = ui.hotspot(id, r, &hov);
    int step = nav.step(id);
    if (act) step = 1;
    const float aw = std::min(r.h, ui.s(30));
    const Rect left{r.x, r.y, aw, r.h}, right{r.right() - aw, r.y, aw, r.h};
    if (ui.mouseClick(std::string(id) + "/prev", left)) {
        step = -1;
        ui.setFocus(id);
    }
    if (ui.mouseClick(std::string(id) + "/next", right)) {
        step = 1;
        ui.setFocus(id);
    }
    if (step != 0 && count > 0) index = (index + step + count) % count;
    const bool focus = ui.focused(id);
    art.panel(r, ui.s(6), focus ? Color{30, 70, 104, 255} : Color{18, 28, 56, 255});
    art.rim(r, ui.s(6), focus || hov ? kCyan : kFrame, std::max(1.0f, ui.s(focus ? 2.0f : 1.2f)));
    const float afs = readable(ui, 20.0f), tfs = readable(ui, 13.5f), vfs = readable(ui, 16.5f);
    label(ui, "‹", left.center(), afs, focus ? kCyan : kDim, Align::Center, FontFace::Bold);
    label(ui, "›", right.center(), afs, focus ? kCyan : kDim, Align::Center, FontFace::Bold);
    const float x0 = left.right() + ui.s(4), x1 = right.x - ui.s(4);
    const std::string head = i18n::keep(i18n::tr(title));
    const float hw = std::min(width(ui, head, FontFace::Bold, tfs), (x1 - x0) * 0.4f);
    const Vec2 hs = fitted(ui, head, {x0, r.center().y}, tfs, hw, kDim, Align::Left, FontFace::Bold);
    const float vx = x0 + hs.x + ui.s(8);
    fitted(ui, value, {(vx + x1) * 0.5f, r.center().y}, vfs, x1 - vx, focus ? Color::white() : kInk, Align::Center, FontFace::Bold, verbatim);
}

}  // namespace

// ------------------------------------------------------------------------------------- the model

void Stats::add(const Stats& o) {
    record = record || o.record;
    bossDamage += o.bossDamage;
    damage += o.damage;
    avoided += o.avoided;
    blocks += o.blocks;
    rescues += o.rescues;
    vents += o.vents;
    weakPoints += o.weakPoints;
    objectives += o.objectives;
    ticks += o.ticks;
    atFall = atFall || o.atFall;
    if (o.zones) {
        zonesV2 = (zones ? zonesV2 : true) && o.zonesV2;
        zones = true;
    }
    zoneBoss += o.zoneBoss;
    zoneDamage += o.zoneDamage;
    miniDamage += o.miniDamage;
    support += o.support;
    mechanisms += o.mechanisms;
    zoneObjectives += o.zoneObjectives;
    deaths += o.deaths;
    revives += o.revives;
    revived += o.revived;
    missions.insert(missions.end(), o.missions.begin(), o.missions.end());
}

Model base(const std::string& raid) {
    Model m;
    m.raid = raid == "horloger" ? "horloger" : "asterion";
    const auto& enemies = sheetEnemies();
    if (m.raid == "horloger") {
        const raid::Horloger* h = raid::Horloger::builtin();
        Entry dome;
        dome.kind = Entry::Kind::Dome;
        dome.branch = dome.part = "dome";
        dome.name = "Le Dôme";
        dome.place = "Réparation des six mondes";
        dome.color = kGold;
        dome.life = Life::Unknown;
        if (h)
            for (const raid::HorlogerWorld& w : h->worlds) dome.worlds.push_back({w.name, w.color, -1});
        m.entries.push_back(std::move(dome));
        if (h) {
            for (const raid::HorlogerWorld& w : h->worlds) {
                Entry e;
                e.branch = e.part = w.part;
                e.name = w.boss;
                e.place = w.name;
                e.enemy = w.bossEnemy;
                if (e.enemy.empty())
                    if (auto it = enemies.find("horloger:" + w.dir); it != enemies.end()) e.enemy = it->second;
                e.color = w.color;
                e.shared = true;
                if (!w.open) {
                    e.life = Life::Sealed;
                    e.note = w.reason;
                }
                m.entries.push_back(std::move(e));
            }
            Entry f;
            f.kind = Entry::Kind::Final;
            f.branch = f.part = raid::kInnommePart;
            f.name = h->innommeName.empty() ? std::string("L'Innommé") : h->innommeName;
            f.place = h->finalName;
            if (auto it = enemies.find("horloger:innomme"); it != enemies.end()) f.enemy = it->second;
            f.color = kViolet;
            f.shared = true;
            m.entries.push_back(std::move(f));
        }
    } else {
        for (const raid::Branch* b : raid::Branch::all()) {
            Entry e;
            e.kind = b->part == raid::kHeartPart ? Entry::Kind::Final : Entry::Kind::Boss;
            e.branch = b->id;
            e.part = b->part;
            e.name = b->gigaboss.empty() ? b->name : b->gigaboss;
            e.place = b->name;
            if (auto it = enemies.find(b->part); it != enemies.end()) e.enemy = it->second;
            e.color = e.kind == Entry::Kind::Final ? kGold : kCyan;
            e.shared = e.kind == Entry::Kind::Final;
            m.entries.push_back(std::move(e));
        }
    }
    return m;
}

int entryOf(const Model& m, const std::string& branch) {
    for (size_t i = 0; i < m.entries.size(); ++i)
        if (m.entries[i].branch == branch || m.entries[i].part == branch) return static_cast<int>(i);
    return -1;
}

int addGroup(Model& m, const std::string& name, bool verbatim, bool mine) {
    int i = -1;
    for (size_t k = 0; k < m.groups.size(); ++k)
        if (m.groups[k].name == name) i = static_cast<int>(k);
    if (i < 0) {
        m.groups.push_back({name, verbatim, false});
        i = static_cast<int>(m.groups.size()) - 1;
    }
    if (mine) {
        m.groups[static_cast<size_t>(i)].mine = true;
        m.mine = i;
    }
    return i;
}

void addRun(Model& m, int group, const raid::RaidRun& run, const SeatFn& who) {
    addInstance(m, group, run.branch(), run.contributions().records(), run.contributions().raidTable(), run.missionLog(), who);
}

void lifeFromRun(Model& m, const raid::RaidRun& run, const std::string& fallenWhen) {
    const raid::Branch& b = run.branch();
    Entry* e = entryAt(m, b.id);
    if (!e) return;
    e->precision = 2;
    const int gi = gigabossIndex(b);
    const bool fallen = (gi >= 0 && raid::Branch::done(run.validated(), gi)) || (b.isFinal() && run.heartWon());
    if (fallen) {
        e->life = Life::Fallen;
        e->health = 0.0f;
        if (!fallenWhen.empty()) e->when = fallenWhen;  // else the server's, when it told it
        e->note.clear();
        return;
    }
    float h = -1.0f;
    int phase = 0;
    if (contrib::lairBoss(run, h, phase)) {
        e->life = Life::Fighting;
        e->health = h;
        e->phase = phase;
        // The Cœur: its health shared by every instance (the others' validated parts given to this one).
        if (b.part == raid::kHeartPart)
            if (const raid::AsterionHeartRoutine* hr = run.heartRoutine())
                e->health = std::clamp(static_cast<float>(hr->remaining()) / static_cast<float>(raid::kHeartUnits), 0.0f, 1.0f);
        e->note = e->shared ? "Une seule vie pour tous les groupes : celle que votre partie simule, avec la part des autres." : "Sa vie dans votre instance (chaque groupe combat le sien).";
        return;
    }
    if (b.horloger() && !b.isFinal() && raid::bossStateOf(b, run.validated()) == raid::BossState::Asleep) {
        e->life = Life::Asleep;
        e->repair = b.repair(run.validated());
        e->note = "Il dort tant que son monde n'est pas réparé.";
        return;
    }
    e->life = Life::Fighting;
    e->health = -1.0f;
    e->note = "Votre groupe est dans sa branche, pas encore dans son antre : sa vie se lit dans l'antre.";
}

void fromDome(Model& m, const raid::DomeState& d) {
    if (Entry* dome = entryAt(m, "dome")) {
        dome->precision = std::max(dome->precision, 1);
        for (size_t k = 0; k < d.worlds.size() && k < dome->worlds.size(); ++k) dome->worlds[k].repair = d.worlds[k].repair;
    }
    for (const raid::DomeWorld& w : d.worlds) {
        if (!w.world) continue;
        Entry* e = entryAt(m, w.world->part);
        if (!e || e->precision >= 2) continue;
        e->repair = w.repair;
        if (!w.open) {
            e->life = Life::Sealed;
            e->note = w.reason;
        } else if (w.boss == raid::BossState::Fallen) {
            e->life = Life::Fallen;
            e->health = 0.0f;
        } else if (w.boss == raid::BossState::Awake) {
            e->life = Life::Fighting;
            e->note = d.local ? "Test local : seule votre instance est simulée, sa vie partagée ne se lit que dans son arène." : std::string();
        } else {
            e->life = Life::Asleep;
            e->note = "Il dort tant que son monde n'est pas réparé.";
        }
        e->precision = std::max(e->precision, 1);
    }
    if (Entry* f = entryAt(m, raid::kInnommePart); f && f->precision < 2) {
        f->life = d.innomme == raid::InnommeState::Pushed ? Life::Fallen : d.innomme == raid::InnommeState::Open ? Life::Fighting : Life::Sealed;
        if (f->life == Life::Sealed) f->note = "Scellé tant que les six gardiens ne sont pas tombés (" + std::to_string(d.fallen) + " / 6).";
        f->precision = std::max(f->precision, 1);
    }
}

void fromSimulation(Model& m, const raid::RaidSimulation& sim, int mine, const std::function<Seat(int group, int seat)>& who,
                    const std::function<std::string(uint32_t tick)>& when) {
    const auto& groups = sim.groups();
    const auto& branches = sim.branches();
    for (size_t i = 0; i < groups.size(); ++i) addGroup(m, groups[i]->name, false, static_cast<int>(i) == mine);
    for (size_t i = 0; i < groups.size(); ++i) {
        const raid::RaidSimulation::Group& g = *groups[i];
        const int gi = static_cast<int>(i);
        const SeatFn seats = [&](int seat, bool later) {
            Seat s = who(gi, seat);
            if (later) {
                s.name = "Joueur parti (place " + std::to_string(seat + 1) + ")";
                s.verbatim = false;
                s.me = false;
            }
            return s;
        };
        for (const auto& st : g.past)
            if (st.branch >= 0 && st.branch < static_cast<int>(branches.size()))
                addInstance(m, gi, *branches[static_cast<size_t>(st.branch)], st.records, st.rows, st.missions, seats);
        // Titan 23 / Horloger 6: a wiped group's instance taken over by its relief is shown once, with the relief (who held
        // each seat, its own players first, is in the run's records).
        if (g.relievedBy == 0) addRun(m, gi, g.session->run(), seats);
    }
    // Each part's life, as the simulation knows it (exactly).
    int down = 0;
    for (int b = 0; b < static_cast<int>(branches.size()); ++b) down += b != sim.heartIndex() && sim.gigabossDown(b) ? 1 : 0;
    for (int b = 0; b < static_cast<int>(branches.size()); ++b) {
        const raid::Branch& br = *branches[static_cast<size_t>(b)];
        Entry* e = entryAt(m, br.id);
        if (!e) continue;
        e->precision = 2;
        int here = 0;
        for (const auto& g : groups) here += g->branch == b && !g->wiped ? 1 : 0;
        e->groupsHere = here;
        const bool heart = b == sim.heartIndex();
        const uint32_t fell = sim.fellAt(b);
        if (heart ? sim.heartFallen() : sim.gigabossDown(b)) {
            e->life = Life::Fallen;
            e->health = 0.0f;
            e->when = fell > 0 ? when(fell) : std::string();
            continue;
        }
        if (heart) {
            if (sim.heartOpen()) {
                e->life = Life::Fighting;
                e->health = static_cast<float>(raid::kHeartUnits - sim.heartTaken()) / static_cast<float>(raid::kHeartUnits);
                e->phase = std::clamp(sim.heartPhase(), 1, 4);
                e->note = "Une seule vie pour tous les groupes : chaque instance en ôte sa part.";
            } else {
                e->life = Life::Sealed;
                e->note = sim.moves() ? "Scellé tant que les six gardiens ne sont pas tombés (" + std::to_string(down) + " / " + std::to_string(sim.partCount()) + ")."
                                      : "Fermé tant que les sept Gigaboss ne sont pas tombés (" + std::to_string(down) + " / 7).";
            }
            continue;
        }
        if (sim.moves()) {
            const uint32_t mask = sim.mask(b);
            if (raid::bossStateOf(br, mask) == raid::BossState::Asleep) {
                e->life = Life::Asleep;
                e->repair = br.repair(mask);
                e->note = "Il dort tant que son monde n'est pas réparé.";
            } else {
                const int taken = sim.sharedTaken(b);
                e->life = Life::Fighting;
                e->health = taken >= 0 ? std::clamp(static_cast<float>(raid::kHeartUnits - taken) / static_cast<float>(raid::kHeartUnits), 0.0f, 1.0f) : -1.0f;
                e->note = "Une seule vie pour tous les groupes : chaque instance en ôte sa part.";
            }
            continue;
        }
        // Asterion: each group fights its own; the lowest health of the groups in its lair (the best progress).
        float best = -1.0f;
        int phase = 0;
        for (const auto& g : groups) {
            float h = 0.0f;
            int ph = 0;
            if (g->branch != b || g->wiped || !contrib::lairBoss(g->session->run(), h, ph)) continue;
            if (best < 0.0f || h < best) {
                best = h;
                phase = ph;
            }
        }
        if (best >= 0.0f) {
            e->life = Life::Fighting;
            e->health = best;
            e->phase = phase;
            e->note = "La vie la plus basse des groupes dans son antre (chacun combat le sien).";
        } else if (here > 0) {
            e->life = Life::Fighting;
            e->note = "Des groupes sont dans sa branche, pas encore dans son antre.";
        } else {
            e->life = Life::NotReached;
        }
    }
    // The Dôme (raid 2): each world's repair.
    if (Entry* dome = entryAt(m, "dome")) {
        dome->precision = 2;
        for (World& w : dome->worlds) {
            for (int b = 0; b < static_cast<int>(branches.size()); ++b) {
                const raid::Branch& br = *branches[static_cast<size_t>(b)];
                const raid::Horloger* h = raid::Horloger::builtin();
                const raid::HorlogerWorld* hw = h ? h->world(br.part) : nullptr;
                if (hw && hw->name == w.name) w.repair = br.repair(sim.mask(b));
            }
        }
    }
}

void addServer(Model& m, const raids::Board& b, int liveGroup, const std::string& liveBranch, const std::function<std::string(int ago)>& when) {
    if (!b.valid) return;
    for (const raids::BoardGroup& bg : b.groups) {
        const int gi = addGroup(m, bg.name, true, bg.mine || (liveGroup > 0 && bg.number == liveGroup));
        // The instance played here (my group's newest in its branch): its live numbers come from this computer, not twice.
        const raids::BoardInstance* live = nullptr;
        if (liveGroup > 0 && bg.number == liveGroup)
            for (const raids::BoardInstance& in : bg.instances)
                if (in.branch == liveBranch) live = &in;
        for (const raids::BoardInstance& in : bg.instances) {
            if (&in == live) continue;
            const raid::Branch* br = raid::Branch::byId(in.branch);
            Entry* e = entryAt(m, in.branch);
            if (!e) continue;
            Entry* dome = br && br->horloger() && !br->isFinal() ? entryAt(m, "dome") : nullptr;
            for (const raids::BoardRow& r : in.rows) {
                Line l;
                l.group = gi;
                l.me = r.me;
                l.color = seatColor(r.seat, r.me);
                if (r.name.empty()) {
                    l.name = "Joueur parti (place " + std::to_string(r.seat + 1) + ")";
                    l.verbatim = false;
                } else {
                    l.name = r.name;
                }
                Stats& s = l.s;
                if (r.record.known) {
                    s.record = true;
                    s.bossDamage = r.record.bossDamage;
                    s.damage = r.record.damage;
                    s.avoided = r.record.avoided;
                    s.blocks = r.record.blocks;
                    s.rescues = r.record.rescues;
                    s.vents = r.record.vents;
                    s.weakPoints = r.record.weakPoints;
                    s.objectives = r.record.objectives;
                    s.ticks = r.record.ticks;
                    s.atFall = r.record.gigaboss;
                }
                if (r.zones.known) {
                    s.zones = true;
                    s.zonesV2 = r.zones.v2;
                    s.zoneBoss = r.zones.bossDamage;
                    s.zoneDamage = r.zones.damage;
                    s.miniDamage = r.zones.miniDamage;
                    s.support = r.zones.support;
                    s.mechanisms = r.zones.mechanisms;
                    s.zoneObjectives = r.zones.objectives;
                    s.deaths = r.zones.deaths;
                    s.revives = r.zones.revives;
                    s.revived = r.zones.revived;
                }
                for (const std::string& id : r.missions) {
                    const size_t c = id.find(':');
                    const raid::Branch* wb = c == std::string::npos ? br : raid::Branch::byId(id.substr(0, c));
                    const std::string mid = c == std::string::npos ? id : id.substr(c + 1);
                    const raid::ObjectiveInfo* o = wb ? wb->objective(mid) : nullptr;
                    if (o) s.missions.push_back(missionName(o->label));
                }
                putLine(*e, l);
                if (dome) putLine(*dome, l);
            }
        }
    }
    // Every boss's life (a simulation here knows its own better).
    for (const raids::BoardBoss& bb : b.bosses) {
        Entry* e = entryAt(m, bb.branch);
        if (!e) continue;
        e->groupsHere = bb.groups;
        e->fights.clear();
        for (const raids::BoardFight& f : bb.fights)
            e->fights.push_back(f.group + " · " + (f.fallen || f.phase >= 4 ? std::string("vaincu") : "phase " + std::to_string(std::clamp(f.phase, 1, 3))));
        if (bb.repair >= 0) e->repair = bb.repair;
        if (Entry* dome = entryAt(m, "dome"))
            if (const raid::Horloger* h = raid::Horloger::builtin())
                if (const raid::HorlogerWorld* hw = h->world(bb.branch))
                    for (World& w : dome->worlds)
                        if (w.name == hw->name && bb.repair >= 0) {
                            w.repair = bb.repair;
                            dome->precision = std::max(dome->precision, 1);
                        }
        if (e->precision >= 2) continue;
        e->precision = 1;
        e->health = -1.0f;
        e->phase = 0;
        e->when.clear();
        if (bb.fallen) {
            e->life = Life::Fallen;
            e->health = 0.0f;
            e->when = bb.fallenAgo >= 0 ? when(bb.fallenAgo) : std::string();
            e->note.clear();
        } else if (!bb.open || bb.state == "scelle") {
            e->life = Life::Sealed;
            e->note = m.raid == "horloger" ? "Scellé tant que les six gardiens ne sont pas tombés." : "Fermé tant que les sept Gigaboss ne sont pas tombés.";
        } else if (bb.state == "endormi") {
            e->life = Life::Asleep;
            e->note = "Il dort tant que son monde n'est pas réparé.";
        } else if (bb.health >= 0) {
            e->life = Life::Fighting;
            e->health = static_cast<float>(bb.health) / static_cast<float>(raid::kHeartUnits);
            e->phase = bb.phase;
            e->note = "Une seule vie pour tous les groupes, validée par le serveur.";
        } else if (!bb.fights.empty() || bb.groups > 0) {
            e->life = Life::Fighting;
            e->phase = bb.phase;
            e->note = "Vie exacte inconnue : le serveur ne valide que les phases de chaque combat.";
        } else {
            e->life = Life::NotReached;
            e->note.clear();
        }
    }
}

// ------------------------------------------------------------------------------------- what is shown

std::vector<std::string> groupChoices(const Model& m) {
    std::vector<std::string> out = {"Raid entier"};
    for (const Group& g : m.groups) out.push_back(g.name);
    if (m.mine >= 0) out.push_back("Mon groupe");
    return out;
}

int groupOfChoice(const Model& m, int choice) {
    const int n = static_cast<int>(m.groups.size());
    if (choice >= 1 && choice <= n) return choice - 1;
    if (choice == n + 1 && m.mine >= 0) return m.mine;
    return -1;
}

std::vector<std::string> columns(const Entry& e) {
    if (e.kind == Entry::Kind::Dome) return {"Missions", "Objectifs", "Mécanismes", "Dégâts", "Morts", "Réanimations"};
    return {"Dégâts au boss", "Points faibles", "Mécanismes", "Soutien", "Morts", "Réanimations", "Objectifs"};
}

int64_t value(const Entry& e, const Line& l, int c) {
    const Stats& s = l.s;
    if (e.kind == Entry::Kind::Dome) {
        switch (c) {
            case 0: return static_cast<int64_t>(s.missions.size());
            case 1: return s.zones ? s.zoneObjectives : s.record ? s.objectives : -1;
            case 2: return s.zones ? s.mechanisms : -1;
            case 3: return s.zones ? s.zoneDamage : s.record ? s.damage : -1;
            case 4: return s.zones && s.zonesV2 ? s.deaths : -1;
            case 5: return s.zones && s.zonesV2 ? s.revives : -1;
            default: return -1;
        }
    }
    switch (c) {
        case 0: return s.record ? s.bossDamage : s.zones ? std::max<int64_t>(0, s.zoneBoss - (s.zonesV2 ? s.miniDamage : 0)) : -1;
        case 1: return s.record ? s.weakPoints : -1;
        case 2: return s.zones ? s.mechanisms : s.record ? s.vents : -1;
        case 3: return s.record ? s.blocks + s.rescues : s.zones ? s.support : -1;
        case 4: return s.zones && s.zonesV2 ? s.deaths : -1;
        case 5: return s.zones && s.zonesV2 ? s.revives : s.record ? s.rescues : -1;
        case 6: return s.record ? s.objectives : s.zones ? s.zoneObjectives : -1;
        default: return -1;
    }
}

std::vector<Line> shown(const Model& m, const Entry& e, const View& v) {
    const int g = groupOfChoice(m, v.choice);
    std::vector<Line> out;
    for (const Line& l : e.lines)
        if (g < 0 || l.group == g) out.push_back(l);
    const int c = std::clamp(v.sort, 0, static_cast<int>(columns(e).size()) - 1);
    std::stable_sort(out.begin(), out.end(), [&](const Line& a, const Line& b) {
        const int64_t va = value(e, a, c), vb = value(e, b, c);
        if (va != vb) return va > vb;
        return a.name < b.name;
    });
    return out;
}

std::string lifeText(const Entry& e, bool shortly) {
    if (e.kind == Entry::Kind::Dome) {
        int known = 0, whole = 0;
        for (const World& w : e.worlds)
            if (w.repair >= 0) {
                ++known;
                whole += w.repair >= 100 ? 1 : 0;
            }
        if (known == 0) return shortly ? "Inconnu" : "Réparation des mondes inconnue ici";
        return std::to_string(whole) + " / " + std::to_string(e.worlds.size()) + (shortly ? " réparés" : " mondes réparés");
    }
    const bool innomme = e.kind == Entry::Kind::Final && e.branch == raid::kInnommePart;
    switch (e.life) {
        case Life::Fallen: {
            const std::string w = innomme ? "Repoussé" : "Vaincu";
            return shortly || e.when.empty() ? w : w + " · " + e.when;
        }
        case Life::Fighting:
            if (e.health >= 0.0f) {
                const std::string pct = std::to_string(static_cast<int>(std::lround(std::clamp(e.health, 0.0f, 1.0f) * 100.0f))) + " %";
                return e.phase > 0 && !shortly ? pct + " · phase " + std::to_string(e.phase) : pct;
            }
            if (e.phase > 0) return shortly ? "Phase " + std::to_string(e.phase) : "Phase " + std::to_string(e.phase) + " · vie exacte inconnue";
            return shortly ? "En combat" : "En combat · vie inconnue";
        case Life::Asleep:
            return !shortly && e.repair >= 0 ? "Endormi · monde réparé à " + std::to_string(e.repair) + " %" : std::string("Endormi");
        case Life::Sealed: return innomme || e.kind != Entry::Kind::Final ? "Scellé" : "Fermé";
        case Life::NotReached: return shortly ? "Pas atteint" : "Pas encore atteint";
        default: return shortly ? "Inconnu" : "Inconnu sur cet ordinateur";
    }
}

std::string details(const Entry& e, const Line& l) {
    const Stats& s = l.s;
    std::vector<std::string> parts;  // French, each translated by itself at the end
    auto tenths = [](int64_t v) { return raids::groupDigits(std::max<int64_t>(0, v) / 10); };
    if (s.record) {
        parts.push_back("Dégâts totaux " + tenths(s.damage));
        if (e.kind != Entry::Kind::Dome) parts.push_back("au boss " + tenths(s.bossDamage));
        parts.push_back("évités " + tenths(s.avoided));
        parts.push_back("coups bloqués " + std::to_string(s.blocks));
        parts.push_back("alliés relevés " + std::to_string(s.rescues));
        if (e.kind != Entry::Kind::Dome) parts.push_back("évents fermés " + std::to_string(s.vents));
        parts.push_back("en jeu " + LevelTimer::format(static_cast<float>(s.ticks) / 120.0f, false));
        if (e.kind != Entry::Kind::Dome && e.life == Life::Fallen) parts.push_back(s.atFall ? "présent à sa chute" : "absent à sa chute");
    } else {
        parts.push_back("Bilan du combat (dégâts au boss, points faibles, temps) : pas encore validé");
    }
    if (s.zones) {
        if (s.zonesV2) {
            parts.push_back("mini-boss " + tenths(s.miniDamage));
            parts.push_back("réanimé " + std::to_string(s.revived) + " fois");
        } else {
            parts.push_back("morts et réanimations : non comptées dans ces anciens tableaux");
        }
    } else {
        parts.push_back("aucun tableau de zone encore");
    }
    std::string out;
    for (const std::string& p : parts) out += (out.empty() ? "" : " · ") + i18n::tr(p);
    if (!s.missions.empty()) {
        std::string list;
        for (const std::string& mname : s.missions) list += (list.empty() ? "" : ", ") + i18n::tr(mname);
        out += (out.empty() ? "" : " · ") + i18n::tr("Missions :") + " " + list;
    }
    return out;
}

// ------------------------------------------------------------------------------------- drawing

std::string rowId(int i) { return "contrib/row" + std::to_string(i); }

const std::vector<Rect>& drawnTexts() { return gTexts; }

void draw(GameServices& g, const Rect& area, const Model& m, View& v, const Nav& nav, float t) {
    UIContext& ui = g.ui;
    HudArt art(ui.r(), ui.app().resources());
    Renderer& r = ui.r();
    gTexts.clear();
    if (m.entries.empty() || area.w < ui.s(200) || area.h < ui.s(200)) return;
    const int n = static_cast<int>(m.entries.size());
    v.entry = std::clamp(v.entry, 0, n - 1);
    const float gap = ui.s(8);
    const float bodyFs = readable(ui, 16.5f), smallFs = readable(ui, 14.0f), titleFs = readable(ui, 21.0f);
    float y = area.y;

    // ------------------------------------------------ the choices: the group, the sort
    const std::vector<std::string> groups = groupChoices(m);
    v.choice = std::clamp(v.choice, 0, static_cast<int>(groups.size()) - 1);
    {
        const Entry& e0 = m.entries[static_cast<size_t>(v.entry)];
        const std::vector<std::string> cols0 = columns(e0);
        v.sort = std::clamp(v.sort, 0, static_cast<int>(cols0.size()) - 1);
        const float selH = std::max(ui.s(34), lineH(ui, FontFace::Bold, bodyFs) + ui.s(10));
        const Rect gr{area.x, y, (area.w - gap) * 0.58f, selH};
        const Rect sr{gr.right() + gap, y, area.right() - gr.right() - gap, selH};
        const int gidx = groupOfChoice(m, v.choice);
        const bool verbatim = gidx >= 0 && v.choice <= static_cast<int>(m.groups.size()) && m.groups[static_cast<size_t>(gidx)].verbatim;
        choice(ui, nav, kGroupId, gr, "Groupe", groups[static_cast<size_t>(v.choice)], verbatim, v.choice, static_cast<int>(groups.size()));
        const Entry& e1 = m.entries[static_cast<size_t>(v.entry)];
        const std::vector<std::string> cols1 = columns(e1);
        choice(ui, nav, kSortId, sr, "Tri", cols1[static_cast<size_t>(std::clamp(v.sort, 0, static_cast<int>(cols1.size()) - 1))], false, v.sort,
               static_cast<int>(cols1.size()));
        y += selH + gap;
    }

    // ------------------------------------------------ the bosses' strip
    {
        const float stripH = std::clamp(area.h * 0.25f, ui.s(92), ui.s(136));
        const Rect strip{area.x, y, area.w, stripH};
        nav.stop(kStripId, true);
        bool hov = false;
        ui.hotspot(kStripId, strip, &hov);
        const int step = nav.step(kStripId);
        if (step != 0) v.entry = (v.entry + step + n) % n;
        const bool focus = ui.focused(kStripId);
        const float tw = (area.w - gap * static_cast<float>(n - 1)) / static_cast<float>(n);
        const float nfs = readable(ui, 13.5f), sfs = readable(ui, 13.0f);
        const float nameH = lineH(ui, FontFace::Bold, nfs), statusH = lineH(ui, FontFace::Body, sfs), barH = std::max(3.0f, ui.s(5));
        const float pad = ui.s(5);
        for (int i = 0; i < n; ++i) {
            const Entry& e = m.entries[static_cast<size_t>(i)];
            const Rect tile{area.x + static_cast<float>(i) * (tw + gap), y, tw, stripH};
            if (ui.mouseClick(std::string(kStripId) + "/" + std::to_string(i), tile)) {
                v.entry = i;
                ui.setFocus(kStripId);
            }
            const bool sel = i == v.entry;
            art.panel(tile, ui.s(7), sel ? e.color.withAlphaF(0.16f) : Color{12, 18, 40, 255});
            art.rim(tile, ui.s(7), sel ? (focus ? Color::white() : e.color) : kFrame, std::max(1.0f, ui.s(sel ? 2.0f : 1.0f)));
            const float textBottom = tile.bottom() - pad;
            const Rect status{tile.x + pad, textBottom - statusH, tile.w - 2.0f * pad, statusH};
            const Rect bar{tile.x + pad * 1.5f, status.y - ui.s(3) - barH, tile.w - 3.0f * pad, barH};
            const Rect nameR{tile.x + pad, bar.y - ui.s(3) - nameH, tile.w - 2.0f * pad, nameH};
            const Rect art{tile.x + pad, tile.y + pad, tile.w - 2.0f * pad, nameR.y - tile.y - pad - ui.s(2)};
            if (art.h > ui.s(14)) {
                const Color tint = e.life == Life::Fallen   ? Color{120, 120, 140, 255}
                                   : e.life == Life::Sealed || e.life == Life::Asleep || e.life == Life::NotReached ? Color{170, 175, 195, 255}
                                                                                                                     : Color::white();
                r.pushClip(art);
                if (e.kind == Entry::Kind::Dome) {
                    domeart::drawEmblem(r, g.app.resources(), art, t, tint);
                } else if (!e.enemy.empty()) {
                    if (const EnemyDefinition* def = g.content.enemy(e.enemy)) drawCreature(g, *def, art, t, tint, "idle");
                }
                r.popClip();
            }
            fitted(ui, e.name, nameR.center(), nfs, nameR.w, sel ? Color::white() : kInk, Align::Center, FontFace::Bold);
            lifeBar(ui, bar, e);
            fitted(ui, lifeText(e, true), status.center(), sfs, status.w, lifeColor(e), Align::Center, FontFace::Body);
        }
        y += stripH + gap;
    }

    const Entry& e = m.entries[static_cast<size_t>(v.entry)];
    const std::vector<std::string> cols = columns(e);
    v.sort = std::clamp(v.sort, 0, static_cast<int>(cols.size()) - 1);

    // ------------------------------------------------ the boss chosen: its name, its bar (the Dôme: its worlds), its note
    {
        const float th = lineH(ui, FontFace::Bold, titleFs);
        const float right = area.right();
        std::string groupsLine;
        if (e.groupsHere >= 0 && e.kind != Entry::Kind::Dome)
            groupsLine = e.groupsHere == 0 ? std::string("Aucun groupe dans sa branche")
                         : e.groupsHere == 1 ? std::string("1 groupe dans sa branche")
                                             : std::to_string(e.groupsHere) + " groupes dans sa branche";
        float gw = 0.0f;
        if (!groupsLine.empty()) {
            gw = std::min(width(ui, groupsLine, FontFace::Body, smallFs), area.w * 0.32f);
            fitted(ui, groupsLine, {right, y + th * 0.5f}, smallFs, gw, kDim, Align::Right, FontFace::Body);
        }
        const float nameRoom = area.w - (gw > 0.0f ? gw + ui.s(16) : 0.0f);
        const Vec2 ns = fitted(ui, e.name, {area.x, y + th * 0.5f}, titleFs, nameRoom * 0.6f, e.color, Align::Left, FontFace::Bold);
        fitted(ui, e.place, {area.x + ns.x + ui.s(12), y + th * 0.5f}, bodyFs, nameRoom - ns.x - ui.s(12), kDim, Align::Left, FontFace::Body);
        y += th + ui.s(4);
        const float barH = lineH(ui, FontFace::Bold, bodyFs) + ui.s(8);
        if (e.kind == Entry::Kind::Dome && !e.worlds.empty()) {
            const int k = static_cast<int>(e.worlds.size());
            const float ww = (area.w - ui.s(6) * static_cast<float>(k - 1)) / static_cast<float>(k);
            const float wfs = readable(ui, 13.5f);
            for (int i = 0; i < k; ++i) {
                const World& w = e.worlds[static_cast<size_t>(i)];
                const Rect b{area.x + static_cast<float>(i) * (ww + ui.s(6)), y, ww, barH};
                art.panel(b, ui.s(4), Color{8, 11, 26, 255});
                if (w.repair > 0) art.panel({b.x, b.y, b.w * static_cast<float>(w.repair) / 100.0f, b.h}, ui.s(4), w.color.withAlpha(120));
                art.rim(b, ui.s(4), w.color.withAlpha(200), std::max(1.0f, ui.s(1)));
                const std::string pct = w.repair >= 0 ? std::to_string(w.repair) + " %" : std::string("?");
                const float pw = width(ui, pct, FontFace::Bold, wfs);
                label(ui, pct, {b.right() - ui.s(5), b.center().y}, wfs, Color::white(), Align::Right, FontFace::Bold);
                fitted(ui, w.name, {b.x + ui.s(5), b.center().y}, wfs, b.w - pw - ui.s(14), kInk, Align::Left, FontFace::Body);
            }
        } else {
            const Rect bar{area.x, y, area.w, barH};
            lifeBar(ui, bar, e);
            fitted(ui, lifeText(e), bar.center(), bodyFs, bar.w - ui.s(16), Color::white(), Align::Center, FontFace::Bold);
        }
        y += barH + ui.s(4);
        // Its note: what is known of its life, the groups' fights, what is missing here (each part translated by itself:
        // the groups' names stay as the server writes them).
        std::string note = e.kind == Entry::Kind::Dome ? i18n::tr("Les missions et les zones des six mondes : chaque joueur, tous ses mondes additionnés.")
                           : e.note.empty()            ? std::string()
                                                       : i18n::tr(e.note);
        if (!e.fights.empty() && e.life != Life::Fallen && e.kind != Entry::Kind::Dome) {
            std::string f;
            for (const std::string& x : e.fights) {
                const size_t k = x.rfind(" · ");  // « [AUBE]·1 · phase 2 »: its group, then its state
                f += (f.empty() ? "" : ", ") + (k == std::string::npos ? x : x.substr(0, k) + " · " + i18n::tr(x.substr(k + 3)));
            }
            note += (note.empty() ? "" : " · ") + i18n::tr("Combats :") + " " + f;
        }
        if (!m.missing.empty()) note += (note.empty() ? "" : " · ") + i18n::tr(m.missing);
        const float nh = lineH(ui, FontFace::Body, smallFs);
        if (!note.empty()) {
            const std::vector<std::string> lines = wrap(ui, note, FontFace::Body, smallFs, area.w, 1, true);
            if (!lines.empty()) label(ui, lines[0], {area.x, y + nh * 0.5f}, smallFs, kDim, Align::Left, FontFace::Body);
        }
        y += nh + gap;
    }

    // ------------------------------------------------ the players' table
    const float hfs = readable(ui, 13.5f);
    const float headH = lineH(ui, FontFace::Bold, hfs) + ui.s(6);
    const float dh = lineH(ui, FontFace::Body, smallFs);
    const float footH = dh * 2.0f + ui.s(4);
    const float rowH = lineH(ui, FontFace::Bold, bodyFs) + ui.s(10);
    const Rect head{area.x, y, area.w, headH};
    const Rect rows{area.x, head.bottom() + ui.s(2), area.w, std::max(0.0f, area.bottom() - footH - gap - head.bottom() - ui.s(2))};
    const Rect foot{area.x, area.bottom() - footH, area.w, footH};
    const float lane = ui.s(14);  // the scroll bar's lane, kept free
    const float nameW = std::max(area.w * 0.25f, ui.s(150));
    const int nc = static_cast<int>(cols.size());
    const float bossW = e.kind == Entry::Kind::Dome ? 0.0f : (area.w - nameW - lane) * 0.24f;
    const float colW = (area.w - nameW - lane - bossW) / static_cast<float>(e.kind == Entry::Kind::Dome ? nc : nc - 1);
    auto colRect = [&](int c, const Rect& line) {
        float x = line.x + nameW;
        if (e.kind != Entry::Kind::Dome) {
            if (c == 0) return Rect{x, line.y, bossW, line.h};
            x += bossW;
            return Rect{x + static_cast<float>(c - 1) * colW, line.y, colW, line.h};
        }
        return Rect{x + static_cast<float>(c) * colW, line.y, colW, line.h};
    };
    // Its headers (a click sorts by it).
    art.flat({head.x, head.bottom() - std::max(1.0f, ui.s(1)), head.w - lane, std::max(1.0f, ui.s(1))}, 0.0f, kCyan.withAlpha(44));
    fitted(ui, "Joueur", {head.x + ui.s(6), head.center().y}, hfs, nameW - ui.s(12), kDim, Align::Left, FontFace::Bold);
    for (int c = 0; c < nc; ++c) {
        const Rect cr = colRect(c, head);
        if (ui.mouseClick("contrib/col" + std::to_string(c), cr)) v.sort = c;
        const bool sorted = c == v.sort;
        fitted(ui, cols[static_cast<size_t>(c)], {cr.right() - ui.s(6), cr.center().y}, hfs, cr.w - ui.s(10), sorted ? kCyan : kDim, Align::Right, FontFace::Bold);
        if (sorted) art.flat({cr.x + ui.s(4), head.bottom() - ui.s(3), cr.w - ui.s(8), std::max(1.0f, ui.s(2))}, 0.0f, kCyan);
    }
    const std::vector<Line> lines = shown(m, e, v);
    int64_t bossSum = 0;
    for (const Line& l : lines) bossSum += std::max<int64_t>(0, value(e, l, 0));
    int detail = -1;
    if (lines.empty()) {
        const int gsel = groupOfChoice(m, v.choice);
        const std::string why = e.life == Life::NotReached || e.life == Life::Sealed || e.life == Life::Asleep
                                    ? std::string("Personne ne l'a encore combattu.")
                                : gsel >= 0 ? std::string("Ce groupe n'a pas encore de chiffres ici.")
                                            : std::string("Aucun joueur n'a encore de chiffres ici.");
        fitted(ui, why, {rows.x + ui.s(6), rows.y + rowH * 0.5f}, bodyFs, rows.w - ui.s(12), kDim, Align::Left, FontFace::Body);
    } else {
        const float step = rowH + ui.s(3);
        ui.beginScroll("contrib/rows", rows, step * static_cast<float>(lines.size()));
        const float off = ui.scrollOffset();
        const float vfs = bodyFs;
        for (size_t i = 0; i < lines.size(); ++i) {
            const Line& l = lines[i];
            const Rect rr{rows.x, rows.y + static_cast<float>(i) * step - off, rows.w - lane, rowH};
            const std::string id = rowId(static_cast<int>(i));
            nav.stop(id, false);
            bool rh = false;
            ui.hotspot(id, rr, &rh);
            const bool rf = ui.focused(id);
            if (rf || (rh && detail < 0)) detail = static_cast<int>(i);
            if (!rows.intersects(rr)) continue;
            if (l.me) art.panel(rr, ui.s(5), kMe.withAlphaF(0.10f));
            if (rf || rh) {
                art.panel(rr, ui.s(5), kCyan.withAlphaF(rf ? 0.14f : 0.07f));
                art.rim(rr, ui.s(5), kCyan.withAlphaF(rf ? 0.6f : 0.3f), std::max(1.0f, ui.s(1.5f)));
            }
            const float dot = ui.s(8);
            art.panel({rr.x + ui.s(6), rr.center().y - dot * 0.5f, dot, dot}, dot * 0.3f, l.color);
            // Its name, its group's under « Raid entier » (dim, at its right when it fits).
            const float nx = rr.x + ui.s(6) + dot + ui.s(6);
            const float nroom = nameW - (nx - rr.x) - ui.s(6);
            const bool every = groupOfChoice(m, v.choice) < 0 && l.group >= 0 && l.group < static_cast<int>(m.groups.size());
            float tagW = 0.0f;
            if (every) {
                const Group& gp = m.groups[static_cast<size_t>(l.group)];
                std::optional<i18n::Verbatim> vb;
                if (gp.verbatim) vb.emplace();
                tagW = std::min(width(ui, gp.name, FontFace::Body, smallFs), nroom * 0.4f);
                fitted(ui, gp.name, {rr.x + nameW - ui.s(6), rr.center().y}, smallFs, tagW, kDim, Align::Right, FontFace::Body, gp.verbatim, &rows);
            }
            fitted(ui, l.name, {nx, rr.center().y}, vfs, nroom - (tagW > 0.0f ? tagW + ui.s(8) : 0.0f), l.me ? kMe : kInk, Align::Left, FontFace::Bold, l.verbatim,
                   &rows);
            for (int c = 0; c < nc; ++c) {
                const Rect cr = colRect(c, rr);
                const int64_t val = value(e, l, c);
                const bool tenths = (e.kind != Entry::Kind::Dome && c == 0) || (e.kind == Entry::Kind::Dome && c == 3);
                std::string txt = val < 0 ? std::string("—") : tenths ? raids::groupDigits(val / 10) : std::to_string(val);
                if (val >= 0 && e.kind != Entry::Kind::Dome && c == 0 && bossSum > 0) {
                    const std::string withShare = txt + " · " + std::to_string(static_cast<int>(std::lround(100.0 * static_cast<double>(val) / static_cast<double>(bossSum)))) + " %";
                    if (width(ui, withShare, FontFace::Body, vfs) <= cr.w - ui.s(10)) txt = withShare;
                }
                {
                    i18n::Verbatim figures;  // numbers (and « — »): drawn as they are
                    fitted(ui, txt, {cr.right() - ui.s(6), cr.center().y}, vfs, cr.w - ui.s(10), val < 0 ? kDim : (c == v.sort ? Color::white() : kInk), Align::Right,
                           FontFace::Body, true, &rows);
                }
            }
        }
        ui.endScroll();
    }

    // ------------------------------------------------ the details of the focused (or hovered) player
    {
        if (detail < 0)
            for (size_t i = 0; i < lines.size() && detail < 0; ++i)
                if (lines[i].me) detail = static_cast<int>(i);
        if (detail < 0 && !lines.empty()) detail = 0;
        std::string text;
        if (detail >= 0) {
            const Line& l = lines[static_cast<size_t>(detail)];
            const std::string who = l.verbatim ? i18n::keep(l.name) : i18n::keep(i18n::tr(l.name));
            text = details(e, l);
            const std::vector<std::string> ls = wrap(ui, text, FontFace::Body, smallFs, area.w - ui.s(4) - width(ui, who, FontFace::Bold, smallFs) - ui.s(10), 2, true);
            const Vec2 ws = label(ui, who, {foot.x, foot.y + dh * 0.5f}, smallFs, l.me ? kMe : kInk, Align::Left, FontFace::Bold);
            for (size_t k = 0; k < ls.size(); ++k)
                label(ui, ls[k], {foot.x + ws.x + ui.s(10), foot.y + dh * (0.5f + static_cast<float>(k))}, smallFs, kDim, Align::Left, FontFace::Body);
        } else if (!m.source.empty()) {
            const std::vector<std::string> ls = wrap(ui, m.source, FontFace::Body, smallFs, area.w, 2);
            for (size_t k = 0; k < ls.size(); ++k) label(ui, ls[k], {foot.x, foot.y + dh * (0.5f + static_cast<float>(k))}, smallFs, kDim, Align::Left, FontFace::Body);
        }
    }
}

}  // namespace cosmic::contribboard
