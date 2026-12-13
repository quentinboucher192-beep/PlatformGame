#include "game/online/EnemyChanges.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <format>
#include <set>

#include "game/content/ContentDatabase.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/planets/PlanetData.h"

namespace cosmic::enemychanges {

namespace {

constexpr const char* kAbsent = "—";

/// An attack's name as the modal writes it (its id when it has none).
std::string attackName(const AttackDef& a) { return a.name.empty() ? a.id : a.name; }

}  // namespace

std::string number(float v, int decimals) {
    if (!std::isfinite(v)) return kAbsent;
    char b[48];
    std::snprintf(b, sizeof b, "%.*f", std::clamp(decimals, 0, 4), static_cast<double>(v));
    std::string s = b;
    if (s.find('.') != std::string::npos) {
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
    }
    if (s == "-0") s = "0";
    std::replace(s.begin(), s.end(), '.', ',');
    return s;
}

std::string seconds(float v) { return number(v, 2) + " s"; }

int Comparison::changedCount() const {
    return static_cast<int>(std::count_if(lines.begin(), lines.end(), [](const Line& l) { return l.changed; }));
}

Comparison compare(const EnemyDefinition* before, const EnemyDefinition& after) {
    Comparison c;
    c.hasBefore = before != nullptr;
    auto add = [&](std::string label, std::string b, std::string a) {
        Line l;
        l.label = std::move(label);
        l.before = std::move(b);
        l.after = std::move(a);
        l.changed = c.hasBefore && l.before != l.after;
        c.lines.push_back(std::move(l));
    };
    add("Points de vie", before ? number(before->hp, 2) : kAbsent, number(after.hp, 2));
    add("Vitesse (px/s)", before ? number(before->speed, 1) : kAbsent, number(after.speed, 1));
    // The attacks matched by their id (the first one not taken yet: two attacks may share an id).
    std::vector<bool> taken(before ? before->attacks.size() : 0, false);
    std::vector<std::pair<const AttackDef*, const AttackDef*>> pairs;  // (before, after)
    for (const AttackDef& a : after.attacks) {
        const AttackDef* b = nullptr;
        if (before)
            for (size_t i = 0; i < before->attacks.size(); ++i)
                if (!taken[i] && before->attacks[i].id == a.id) {
                    taken[i] = true;
                    b = &before->attacks[i];
                    break;
                }
        pairs.push_back({b, &a});
    }
    if (before)
        for (size_t i = 0; i < before->attacks.size(); ++i)
            if (!taken[i]) pairs.push_back({&before->attacks[i], nullptr});
    for (const auto& [b, a] : pairs) {
        const std::string name = attackName(a ? *a : *b);
        add(std::format("{} : dégâts", name), b ? number(b->damage, 2) : kAbsent, a ? number(a->damage, 2) : kAbsent);
        add(std::format("{} : recharge", name), b ? seconds(b->cooldown) : kAbsent, a ? seconds(a->cooldown) : kAbsent);
    }
    if (before) {
        // Everything else: the two definitions with the values above made equal (and the attacks put aside, each pair
        // compared alone; an attack added or removed is a line already).
        EnemyDefinition x = *before, y = after;
        x.hp = y.hp;
        x.speed = y.speed;
        x.attacks.clear();
        y.attacks.clear();
        bool other = x.toJson() != y.toJson();
        for (const auto& [b, a] : pairs) {
            if (!a || !b || other) continue;
            AttackDef p = *b;
            p.damage = a->damage;
            p.cooldown = a->cooldown;
            other = p.toJson() != a->toJson();
        }
        c.otherChanges = other;
    }
    return c;
}

Records records(const std::vector<EnemyLevelRecords>& levels, bool known) {
    Records r;
    r.known = known;
    if (!known) return r;
    for (const EnemyLevelRecords& l : levels) ++(l.reset ? r.reset : r.keep);
    const int n = r.reset + r.keep;
    if (n == 0) {
        r.head = "Records des niveaux de la campagne :";
        r.value = "inchangés";
        r.tail = "(aucun niveau n'est republié avec cette version).";
        return r;
    }
    r.head = "Records des niveaux où il apparaît :";
    if (r.keep == 0) r.value = "remis à zéro";
    else if (r.reset == 0) r.value = "gardés";
    else if (r.reset == 1) r.value = std::format("remis à zéro dans 1 niveau sur {}", n);
    else r.value = std::format("remis à zéro dans {} niveaux sur {}", r.reset, n);
    // Whole sentences (the dictionary translates them whole).
    if (r.reset > 0 && r.keep > 0) r.tail = "(choix de l'administrateur), gardés dans les autres. Les anciens records restent archivés.";
    else if (r.reset > 0) r.tail = "(choix de l'administrateur). Les anciens records restent archivés.";
    else r.tail = "(choix de l'administrateur). Ton record et les classements restent valables.";
    return r;
}

void mergeLevels(std::vector<EnemyLevelRecords>& into, const std::vector<EnemyLevelRecords>& more) {
    for (const EnemyLevelRecords& l : more) {
        auto it = std::find_if(into.begin(), into.end(), [&](const EnemyLevelRecords& o) { return o.levelId == l.levelId; });
        if (it == into.end()) into.push_back(l);
        else it->reset = it->reset || l.reset;
    }
}

std::string category(bool boss, const std::vector<std::string>& planets) {
    std::string s = boss ? "Boss" : "Ennemis";
    if (planets.empty()) return s;
    if (planets.size() > 2) return s + " · " + std::format("{} planètes", planets.size());
    s += " · " + planets[0];
    if (planets.size() == 2) s += ", " + planets[1];
    return s;
}

std::vector<std::string> planetsOf(const ContentDatabase& content, const std::vector<EnemyLevelRecords>& levels) {
    std::set<std::string> ids;
    for (const EnemyLevelRecords& l : levels)
        if (std::string p = content.campaignPlanetOf(l.levelId); !p.empty()) ids.insert(p);
    std::vector<std::string> out;
    for (const PlanetData* p : content.campaignPlanets())
        if (p && ids.erase(p->id)) out.push_back(p->name);
    for (const std::string& id : ids)  // a planet outside the campaign's order (none today): after the others
        if (const PlanetData* p = content.planet(id)) out.push_back(p->name);
    return out;
}

}  // namespace cosmic::enemychanges
