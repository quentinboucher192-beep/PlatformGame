// 2.109: the enemy editor's fields of the opt-in mechanics (docs/ENEMY_FORMAT.md § 2.3 to § 2.17), at the end of
// the « IA » tab: each mechanic a toggle (on: its block in the definition with its defaults), its settings below
// it when it is on. Every label is measured by FieldRow (smaller, or on two lines: never under its field); the
// « <dev> » tab shows and edits the same fields as JSON.

#include <algorithm>

#include "editors/enemy_editor/EnemyEditorScene.h"
#include "editors/shared/PropertyEditor.h"
#include "game/GameServices.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

bool cycleOf(UIContext& ui, const std::string& id, const Rect& r, const std::string& label, std::string& value,
             const std::vector<std::string>& values, const std::vector<std::string>& shown) {
    int idx = 0;
    for (size_t i = 0; i < values.size(); ++i)
        if (values[i] == value) idx = static_cast<int>(i);
    if (ui.cycle(id, r, label, idx, shown)) {
        value = values[static_cast<size_t>(idx)];
        return true;
    }
    return false;
}

bool colorField(UIContext& ui, const std::string& id, float x, float& y, float w, const std::string& label, Color& c) {
    std::string hex = c.toHex();
    if (!PropertyEditor::colorPicker(ui, id, x, y, w, w * 0.45f, label, hex)) return false;
    c = hex.empty() ? c : Color::fromHex(hex, c);
    return true;
}

/// A section: its title and its toggle; `on` mirrors whether its block exists.
template <typename T>
bool section(UIContext& ui, const std::string& id, float x, float& y, float w, const std::string& title, std::optional<T>& block) {
    bool on = block.has_value();
    bool c = false;
    if (ui.toggle(id, {x, y, w, ui.s(44)}, title, on)) {
        if (on) block = T{};
        else block.reset();
        c = true;
    }
    y += ui.s(52);
    return c;
}

}  // namespace

bool EnemyEditorScene::mechanicsFields(float x, float& y, float w) {
    UIContext& ui = g_.ui;
    bool c = false;
    ui.label("Mécaniques", {x, y}, 21, ui.theme().accent, Align::Left, FontFace::Bold);
    y += ui.s(34);
    y += ui.labelWrapped("Chacune est facultative : cochée, elle s'ajoute à sa définition avec ses réglages par défaut.", {x, y}, w, 16,
                         ui.theme().textDim)
             .y +
         ui.s(10);
    const auto clips = clipNames();
    auto rows = [&]() { return FieldRow{ui, x, w, w * 0.45f, y}; };
    auto enemies = [&](bool withNone) {
        std::vector<std::string> ids;
        if (withNone) ids.push_back("");
        for (const std::string& id : PropertyEditor::enemyIds(g_)) {
            const EnemyDefinition* d = g_.content.enemy(id);
            if (id != work_.id && !(d && d->isBoss)) ids.push_back(id);
        }
        return ids;
    };
    auto enemyCycle = [&](const std::string& id, const std::string& label, std::string& value, bool withNone) {
        auto ids = enemies(withNone);
        std::vector<std::string> shown = ids;
        for (auto& s : shown)
            if (s.empty()) s = "(aucun)";
        bool ch = cycleOf(ui, id, {x, y, w, ui.s(46)}, label, value, ids, shown);
        y += ui.s(54);
        return ch;
    };
    auto clipCycle = [&](const std::string& id, const std::string& label, std::string& value) {
        bool ch = false;
        if (!clips.empty()) {
            ch = cycleOf(ui, id, {x, y, w, ui.s(46)}, label, value, clips, clips);
            y += ui.s(54);
        }
        return ch;
    };

    // 1. L'œuf (2.107)
    c |= eggFields(x, y, w);

    // 2. Rage au seuil de PV
    const bool enrageWas = work_.enrage.has_value();
    c |= section(ui, "m_enrage", x, y, w, "Rage au seuil de PV", work_.enrage);
    if (work_.enrage) {
        EnemyEnrage& e = *work_.enrage;
        if (!enrageWas) e.rage.tint = kEnrageTint;  // its default red, as the game reads a block without a tint
        FieldRow r = rows();
        c |= ui.numberField("m_enr_ratio", r.field("Seuil (part des PV)"), e.hpRatio, 0.05f, 0.01f, 0.99f, "%.2f");
        c |= ui.numberField("m_enr_spd", r.field("Vitesse x"), e.rage.speedMultiplier, 0.05f, 0.2f, 4, "%.2f");
        c |= ui.numberField("m_enr_dmg", r.field("Dégâts x"), e.rage.damageMultiplier, 0.05f, 0, 4, "%.2f");
        c |= ui.numberField("m_enr_cd", r.field("Recharge x"), e.rage.cooldownMultiplier, 0.05f, 0.1f, 4, "%.2f");
        c |= ui.numberField("m_enr_sc", r.field("Taille du dessin x"), e.rage.scaleMultiplier, 0.05f, 0.5f, 2, "%.2f");
        c |= colorField(ui, "m_enr_tint", x, y, w, "Teinte en rage", e.rage.tint);
        c |= clipCycle("m_enr_anim", "Clip de rage", e.rage.anim);
    }

    // 3. Compte à rebours
    c |= section(ui, "m_fuse", x, y, w, "Compte à rebours (explose à 0)", work_.fuse);
    if (work_.fuse) {
        EnemyFuse& f = *work_.fuse;
        c |= cycleOf(ui, "m_fuse_trig", {x, y, w, ui.s(46)}, "S'allume", f.trigger, {"spawn", "sight", "hit"},
                     {"Dès son apparition", "Quand il voit Nova", "Quand il est touché"});
        y += ui.s(54);
        FieldRow r = rows();
        c |= ui.numberField("m_fuse_s", r.field("Secondes"), f.seconds, 0.5f, 0.5f, 60, "%.1f");
        c |= ui.numberField("m_fuse_r", r.field("Rayon de l'explosion"), f.radius, 4, 8, 400, "%.0f");
        c |= ui.numberField("m_fuse_d", r.field("Dégâts de l'explosion"), f.damage, 1, 0, 50, "%.0f");
        c |= ui.numberField("m_fuse_k", r.field("Recul"), f.knockback, 20, 0, 3000, "%.0f");
        c |= ui.toggle("m_fuse_reset", {x, y, w, ui.s(42)}, "Un coup relance le compte", f.resetOnHit);
        y += ui.s(48);
        c |= ui.toggle("m_fuse_defuse", {x, y, w, ui.s(42)}, "Tué avant 0, il n'explose pas", f.defuseByKill);
        y += ui.s(48);
        c |= ui.toggle("m_fuse_chain", {x, y, w, ui.s(42)}, "Son explosion allume les autres", f.chain);
        y += ui.s(48);
    }

    // 4. Rebond
    {
        bool on = work_.movement == MovementType::Bounce;
        if (ui.toggle("m_bounce", {x, y, w, ui.s(44)}, "Rebond (se déplace comme une balle)", on)) {
            work_.movement = on ? MovementType::Bounce : MovementType::Patrol;
            if (on && !work_.bounce) work_.bounce = EnemyBounce{};
            if (!on) work_.bounce.reset();
            c = true;
        }
        y += ui.s(52);
        if (work_.movement == MovementType::Bounce && work_.bounce) {
            EnemyBounce& b = *work_.bounce;
            FieldRow r = rows();
            c |= ui.numberField("m_b_ang", r.field("Angle de départ (°)"), b.angle, 5, 5, 85, "%.0f");
            c |= ui.numberField("m_b_gain", r.field("Gain par rebond"), b.gain, 5, 0, 200, "%.0f");
            c |= ui.numberField("m_b_max", r.field("Vitesse maximale (0 = la sienne)"), b.maxSpeed, 10, 0, 1000, "%.0f");
            c |= ui.toggle("m_b_top", {x, y, w, ui.s(42)}, "Nova rebondit sur sa tête", b.bouncyTop);
            y += ui.s(48);
            if (b.bouncyTop) {
                FieldRow r2 = rows();
                c |= ui.numberField("m_b_boost", r2.field("Élan du rebond"), b.boost, 10, 100, 900, "%.0f");
            }
        }
    }

    // 5. Jumeaux liés
    c |= section(ui, "m_link", x, y, w, "Jumeaux liés (se relèvent l'un l'autre)", work_.link);
    if (work_.link) {
        EnemyLink& l = *work_.link;
        FieldRow r = rows();
        c |= ui.numberField("m_l_rev", r.field("Relevé après (s)"), l.reviveSeconds, 0.5f, 0.5f, 60, "%.1f");
        c |= ui.numberField("m_l_dmg", r.field("Dégâts du rayon (0 = aucun)"), l.beamDamage, 1, 0, 50, "%.0f");
        c |= ui.numberField("m_l_rng", r.field("Distance du lien"), l.range, 10, 32, 4000, "%.0f");
        c |= colorField(ui, "m_l_col", x, y, w, "Couleur du rayon", l.beamColor);
    }

    // 6. Garde de face
    c |= section(ui, "m_shield", x, y, w, "Garde de face (bloque devant)", work_.frontShield);
    if (work_.frontShield) {
        EnemyFrontShield& s = *work_.frontShield;
        FieldRow r = rows();
        c |= ui.numberField("m_s_ang", r.field("Angle gardé (°)"), s.angle, 5, 10, 300, "%.0f");
        c |= ui.numberField("m_s_turn", r.field("Vitesse de rotation"), s.turnSpeed, 0.1f, 0.1f, 30, "%.1f");
    }

    // 7. Mimique
    c |= section(ui, "m_mimic", x, y, w, "Mimique (déguisé en objet)", work_.disguise);
    if (work_.disguise) {
        EnemyDisguise& d = *work_.disguise;
        c |= cycleOf(ui, "m_mi_as", {x, y, w, ui.s(46)}, "Déguisé en", d.as, {"shard", "health_orb", "energy_orb"},
                     {"Éclat", "Orbe de vie", "Orbe d'énergie"});
        y += ui.s(54);
        FieldRow r = rows();
        c |= ui.numberField("m_mi_rng", r.field("Se révèle à (px)"), d.revealRange, 4, 4, 400, "%.0f");
        c |= clipCycle("m_mi_anim", "Clip de révélation", d.anim);
    }

    // 8. Totem
    c |= section(ui, "m_totem", x, y, w, "Totem (invulnérable tant qu'il tient)", work_.totem);
    if (work_.totem) {
        EnemyTotem& t = *work_.totem;
        c |= enemyCycle("m_t_id", "Entité du totem", t.id, false);
        FieldRow r = rows();
        c |= ui.numberField("m_t_ox", r.field("Décalage x"), t.offset.x, 4, -1000, 1000, "%.0f");
        c |= ui.numberField("m_t_oy", r.field("Décalage y"), t.offset.y, 4, -1000, 1000, "%.0f");
        c |= ui.numberField("m_t_stun", r.field("Étourdi (s)"), t.stun, 0.5f, 0, 30, "%.1f");
    }

    // 9. Écho de Nova
    c |= section(ui, "m_shadow", x, y, w, "Écho de Nova (suit son chemin)", work_.shadow);
    if (work_.shadow) {
        EnemyShadow& s = *work_.shadow;
        FieldRow r = rows();
        c |= ui.numberField("m_sh_delay", r.field("Retard (s)"), s.delay, 0.1f, 0.2f, 10, "%.1f");
        c |= ui.toggle("m_sh_destr", {x, y, w, ui.s(42)}, "Peut être détruit", s.destructible);
        y += ui.s(48);
    }

    // 10. Chef de meute (and its pack)
    c |= section(ui, "m_pack", x, y, w, "Chef de meute", work_.packLeader);
    if (work_.packLeader) {
        EnemyPackLeader& p = *work_.packLeader;
        FieldRow r = rows();
        c |= ui.textField("m_p_id", r.field("Meute (id)"), p.packId, "", 40);
        c |= cycleOf(ui, "m_p_eff", {x, y, w, ui.s(46)}, "À sa mort, la meute", p.effect, {"flee", "enrage", "stun"},
                     {"Fuient", "Enragent", "Étourdis"});
        y += ui.s(54);
        FieldRow r2 = rows();
        c |= ui.numberField("m_p_s", r2.field("Durée (s)"), p.seconds, 0.5f, 0.5f, 60, "%.1f");
    }
    {
        FieldRow r = rows();
        c |= ui.textField("m_pack_of", r.field("Membre de la meute (id)"), work_.packId, "", 40);
    }

    // 11. Voleur de pouvoir
    c |= section(ui, "m_steal", x, y, w, "Voleur de pouvoir", work_.stealPower);
    if (work_.stealPower) {
        FieldRow r = rows();
        c |= ui.numberField("m_st_s", r.field("Pouvoir pris (s)"), work_.stealPower->seconds, 0.5f, 0.5f, 60, "%.1f");
    }

    // 12. Absorbeur d'élément: the « Résist. » tab (a multiplier below 0 heals)
    y += ui.labelWrapped("Absorbeur d'élément : dans « Résist. », un multiplicateur sous 0 soigne l'entité.", {x, y}, w, 16, ui.theme().textDim).y +
         ui.s(12);

    // 13. Armure cassable
    c |= section(ui, "m_armor", x, y, w, "Armure cassable (plaques)", work_.armorPlates);
    if (work_.armorPlates) {
        EnemyArmor& a = *work_.armorPlates;
        float plates = static_cast<float>(a.plates);
        FieldRow r = rows();
        if (ui.numberField("m_a_n", r.field("Plaques"), plates, 1, 1, 12, "%.0f")) {
            a.plates = static_cast<int>(plates);
            c = true;
        }
        c |= ui.numberField("m_a_hp", r.field("Solidité d'une plaque"), a.plateHp, 0.5f, 0.1f, 1000, "%.1f");
        c |= ui.toggle("m_a_back", {x, y, w, ui.s(42)}, "Point faible dans le dos", a.weakBack);
        y += ui.s(48);
    }

    // 14. Phase
    c |= section(ui, "m_phase", x, y, w, "Phase (intangible par cycles)", work_.phase);
    if (work_.phase) {
        EnemyPhase& p = *work_.phase;
        FieldRow r = rows();
        c |= ui.numberField("m_ph_cyc", r.field("Cycle (s)"), p.cycleSeconds, 0.5f, 0.5f, 60, "%.1f");
        c |= ui.numberField("m_ph_len", r.field("Intangible (s)"), p.phaseSeconds, 0.1f, 0.1f, 60, "%.1f");
        c |= ui.numberField("m_ph_tel", r.field("Annoncé avant (s)"), p.telegraph, 0.1f, 0, 5, "%.1f");
        if (p.phaseSeconds >= p.cycleSeconds) p.phaseSeconds = p.cycleSeconds * 0.5f;
    }

    // 15. Aura d'aimant
    c |= section(ui, "m_aura", x, y, w, "Aura d'aimant (attire ou repousse)", work_.pullAura);
    if (work_.pullAura) {
        EnemyPullAura& a = *work_.pullAura;
        FieldRow r = rows();
        c |= ui.numberField("m_au_r", r.field("Rayon"), a.radius, 5, 8, 1000, "%.0f");
        c |= ui.numberField("m_au_s", r.field("Force (< 0 : repousse)"), a.strength, 5, -140, 140, "%.0f");
        c |= ui.numberField("m_au_cr", r.field("Rayon du cœur (0 = aucun)"), a.coreRadius, 2, 0, 400, "%.0f");
        c |= ui.numberField("m_au_cd", r.field("Dégâts du cœur"), a.coreDamage, 1, 0, 50, "%.0f");
    }
    return c;
}

}  // namespace cosmic
