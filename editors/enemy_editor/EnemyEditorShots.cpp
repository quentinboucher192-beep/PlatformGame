// The enemy editor's « Projectiles à comportement » section (EnemyEditorShots.h): the ShotRules of an attack that
// fires projectiles, each field with the range the game plays it in (ShotRules::read, docs/ENEMY_FORMAT.md § 3.2).

#include "editors/enemy_editor/EnemyEditorShots.h"

#include <algorithm>
#include <string>
#include <vector>

#include "editors/shared/PropertyEditor.h"
#include "engine/resources/ResourceManager.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/gameplay/Projectile.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {
/// The projectiles a fragment may be (animations/projectiles.json, and those the game draws), "" first (shard_small).
std::vector<std::string> fragmentNames(ResourceManager& res) {
    std::vector<std::string> v;
    if (auto pa = res.animation("animations/projectiles.json"))
        for (const auto& [k, _] : pa->clips) v.push_back(k);
    if (auto more = res.animationIfExists(kMoreProjectiles))  // the second sheet, when the game has one
        for (const auto& [k, _] : more->clips) v.push_back(k);
    for (const char* drawn : {"feather", "soul", "bone"}) v.push_back(drawn);
    std::sort(v.begin(), v.end());
    v.insert(v.begin(), std::string());
    return v;
}
}  // namespace

bool editShotRules(UIContext& ui, FieldRow& row, float x, float& y, float w, AttackDef& a, ResourceManager& res) {
    ShotRules& s = a.shot;
    bool c = false;
    auto num = [&](const char* id, const char* label, float& v, float step, float lo, float hi, const char* fmt) {
        c |= ui.numberField(id, row.field(label), v, step, lo, hi, fmt);
    };
    auto whole = [&](const char* id, const char* label, int& v, int lo, int hi) {
        float f = static_cast<float>(v);
        if (ui.numberField(id, row.field(label), f, 1, static_cast<float>(lo), static_cast<float>(hi), "%.0f")) {
            v = static_cast<int>(f);
            c = true;
        }
    };
    auto flag = [&](const char* id, const char* label, bool& v) {
        c |= ui.toggle(id, {x, y, w, ui.s(44)}, label, v);
        y += ui.s(52);
    };
    ui.separator({x, y}, w);
    y += ui.s(12);
    const std::string title = "Projectiles à comportement";
    ui.label(title, {x, y}, ui.fitFont(title, FontFace::Bold, 21, w), ui.theme().accent, Align::Left, FontFace::Bold);
    y += ui.s(34);

    // À retardement: it lands and stays, counts down, blows (the explosion radius above, 0 = 40).
    num("sh_fuse", "Compte à rebours (s, 0 = non)", s.fuse, 0.25f, 0, 10, "%.2f");
    // Rebond avancé: off the walls, the floors and the platforms' tops; parried by Nova's blow.
    whole("sh_bnc", "Rebonds (murs, sols)", a.bounces, 0, 6);
    if (a.bounces > 0) {
        num("sh_bspd", "Vitesse gardée par rebond", s.bounceSpeed, 0.05f, 0.1f, 1.5f, "%.2f");
        num("sh_bdmp", "Amorti au sol (0 = aucun)", s.bounceDamping, 0.05f, 0, 1, "%.2f");
    }
    flag("sh_parry", "Renvoyé par un coup (parade)", s.bounceOnPlayerAttack);
    // Fragmentation: at its end it bursts into plain shots.
    whole("sh_split", "Éclats à la fin (0 = non)", s.split, 0, 12);
    if (s.split > 0) {
        num("sh_sspr", "Écart des éclats (°, 0 = autour)", s.splitSpread, 5, 0, 360, "%.0f");
        num("sh_sspd", "Vitesse des éclats (0 = auto)", s.splitSpeed, 10, 0, 1000, "%.0f");
        num("sh_sdmg", "Dégâts d'un éclat (0 = du tir)", s.splitDamage, 0.5f, 0, 50, "%.1f");
        const std::vector<std::string> names = fragmentNames(res);
        int idx = 0;
        for (size_t k = 0; k < names.size(); ++k)
            if (names[k] == s.splitProjectile) idx = static_cast<int>(k);
        std::vector<std::string> shown = names;
        shown[0] = "Par défaut (shard_small)";
        if (ui.cycle("sh_sproj", {x, y, w, ui.s(46)}, "Projectile des éclats", idx, shown)) {
            s.splitProjectile = names[static_cast<size_t>(idx)];
            c = true;
        }
        y += ui.s(54);
    }
    // Boomerang: out to the attack's range (« Portée max »), then back to its shooter.
    flag("sh_boom", "Boomerang (revient au tireur)", s.boomerang);
    // Mine de proximité: it lies on the ground, arms, Nova in its ring sets it off.
    flag("sh_mine", "Mine de proximité", s.mine);
    if (s.mine) {
        num("sh_marm", "Armée après (s)", s.armSeconds, 0.1f, 0, 10, "%.1f");
        num("sh_mrad", "Rayon de détection", s.triggerRadius, 2, 8, 200, "%.0f");
    }
    // Trajectoire ondulée: a swing across its flight.
    num("sh_wave", "Ondulation (px, 0 = non)", s.wave, 1, 0, 200, "%.0f");
    if (s.wave > 0.0f) num("sh_wfrq", "Fréquence (Hz, 0 = 2)", s.waveFrequency, 0.1f, 0, 10, "%.1f");
    // Accélération: from a slow start up to its top speed, or slowed down until it hangs in the air.
    num("sh_accel", "Accélération (px/s², < 0 : freine)", s.accel, 20, -3000, 3000, "%.0f");
    if (s.accel > 0.0f) num("sh_vmax", "Vitesse max (0 = 3 × la sienne)", s.maxSpeed, 10, 0, 3000, "%.0f");
    // Traînée dangereuse: patches of fire, ice or poison along its path.
    {
        static const std::vector<std::string> kinds = {"Aucune", "Feu", "Glace (ralentit)", "Poison (sauts alourdis)"};
        int k = static_cast<int>(s.trail);
        if (ui.cycle("sh_trail", {x, y, w, ui.s(46)}, "Traînée", k, kinds)) {
            s.trail = static_cast<ShotTrail>(k);
            c = true;
        }
        y += ui.s(54);
    }
    if (s.trail != ShotTrail::None) {
        num("sh_tdur", "Durée d'une flaque (s, 0 = 2)", s.trailDuration, 0.1f, 0, 10, "%.1f");
        num("sh_tgap", "Espacement (px, 0 = 18)", s.trailSpacing, 2, 0, 200, "%.0f");
        num("sh_tdmg", "Dégâts par 0,5 s (0 = effet seul)", s.trailDamage, 0.5f, 0, 50, "%.1f");
    }
    // Traversant: through N players hit, and through the scenery.
    whole("sh_pierce", "Traverse N joueurs touchés", s.pierce, 0, 8);
    flag("sh_pwall", "Traverse le décor", s.pierceWalls);
    // Orbitaux avant tir: they circle their shooter first, then fly at Nova.
    num("sh_orb", "Orbite avant le tir (s, 0 = non)", s.orbitFirst, 0.1f, 0, 10, "%.1f");
    if (s.orbitFirst > 0.0f) num("sh_orbr", "Rayon de l'orbite (0 = auto)", s.orbitRadius, 2, 0, 300, "%.0f");
    // Destructible: Nova shoots it down (her blows, her shots).
    whole("sh_hp", "Coups pour le détruire (0 = non)", s.shotHp, 0, 3);
    // Collant: it sticks where it hits, then drops (with a countdown: it stays until it blows).
    num("sh_stick", "Colle au décor (s, 0 = non)", s.sticky, 0.1f, 0, 10, "%.1f");
    return c;
}

}  // namespace cosmic
