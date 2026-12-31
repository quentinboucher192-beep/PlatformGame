// 2.109: the enemy editor's fields of the opt-in mechanics (docs/ENEMY_FORMAT.md § 2.3 to § 2.17), at the end of
// the « IA » tab: each mechanic a toggle (on: its block in the definition with its defaults), its settings below
// it when it is on. Every label is measured by FieldRow (smaller, or on two lines: never under its field); the
// « <dev> » tab shows and edits the same fields as JSON.

#include <algorithm>

#include "editors/enemy_editor/EnemyEditorScene.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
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

    // 16. Domptable (2.155): Nova tames it weakened and rides it; its attacks once tamed
    const bool mountWas = work_.mount.has_value();
    c |= section(ui, "m_mount", x, y, w, "Domptable (monture)", work_.mount);
    if (work_.mount) {
        EnemyMount& m = *work_.mount;
        if (!mountWas) m.attacks = {MountAttack{}};  // a new mount comes with a bite (a block without attacks has none)
        {
            std::vector<std::string> ids, shown;
            for (int i = 0; i < static_cast<int>(MountKind::Count); ++i) {
                ids.push_back(mountKindId(static_cast<MountKind>(i)));
                shown.push_back(mountKindLabel(static_cast<MountKind>(i)));
            }
            std::string kind = mountKindId(m.kind);
            if (cycleOf(ui, "m_mo_kind", {x, y, w, ui.s(46)}, "Catégorie", kind, ids, shown)) {
                m.kind = mountKindFromId(kind);
                c = true;
            }
            y += ui.s(54);
        }
        FieldRow r = rows();
        c |= ui.numberField("m_mo_tame", r.field("Domptable sous (part des PV)"), m.tameRatio, 0.05f, 0.05f, 1, "%.2f");
        c |= ui.numberField("m_mo_hp", r.field("PV de la monture"), m.hp, 1, 1, 1000, "%.0f");
        c |= ui.numberField("m_mo_spd", r.field("Vitesse x"), m.speed, 0.05f, 0.5f, 3, "%.2f");
        c |= ui.numberField("m_mo_jump", r.field("Saut x"), m.jump, 0.05f, 0.5f, 2, "%.2f");
        c |= ui.numberField("m_mo_st", r.field("Endurance"), m.stamina, 5, 10, 1000, "%.0f");
        c |= ui.numberField("m_mo_reg", r.field("Endurance rendue (/ s)"), m.staminaRegen, 1, 0, 1000, "%.0f");
        if (m.kind == MountKind::Flyer || m.kind == MountKind::Climber)
            c |= ui.numberField("m_mo_cost", r.field(m.kind == MountKind::Flyer ? "Vol : endurance / s" : "Escalade : endurance / s"), m.effortCost, 1, 0,
                                1000, "%.0f");
        if (m.kind != MountKind::Runner) {
            const char* speed = m.kind == MountKind::Flyer ? "Vol (px/s)" : (m.kind == MountKind::Climber ? "Escalade (px/s)" : "Nage (px/s)");
            c |= ui.numberField("m_mo_es", r.field(speed), m.effortSpeed, 5, 20, 600, "%.0f");
        }
        c |= ui.numberField("m_mo_seat", r.field("Selle (part de sa hauteur)"), m.seat, 0.05f, 0, 1, "%.2f");
        // 2.236: × its kind's feel (1: the reference creature's).
        c |= ui.numberField("m_mo_acc", r.field("Accélération x"), m.accel, 0.05f, 0.5f, 2, "%.2f");
        c |= ui.numberField("m_mo_wt", r.field("Poids x"), m.weight, 0.05f, 0.5f, 2, "%.2f");
        if (m.kind == MountKind::Flyer) c |= ui.numberField("m_mo_gl", r.field("Vol plané : descente x"), m.glide, 0.05f, 0.5f, 2, "%.2f");
        c |= ui.numberField("m_mo_cur", r.field("Part du courant subie"), m.current, 0.05f, 0, 1, "%.2f");  // 2.241
        // 2.242: it floats on lava (ridden, it sails a lava pool and surfs its waves; wild, the lava never kills it).
        c |= ui.toggle("m_mo_lava", {x, y, w, ui.s(42)}, "Flotte sur la lave", m.lava);
        y += ui.s(48);
        // 2.241: its share of a current's push; a swimmer that surfs the waves or dives and keeps its depth.
        if (m.kind == MountKind::Swimmer) {
            c |= ui.toggle("m_mo_surf", {x, y, w, ui.s(42)}, "Surfe les vagues (à la surface)", m.surf);
            y += ui.s(48);
            c |= ui.toggle("m_mo_dive", {x, y, w, ui.s(42)}, "Plonge (garde sa profondeur)", m.dive);
            y += ui.s(48);
        }
        y += ui.labelWrapped("Ses attaques une fois domptée : Attaque, puis les touches des pouvoirs 1 à 3.", {x, y}, w, 16, ui.theme().textDim).y +
             ui.s(10);
        static const std::vector<std::string> kKinds = {"bite", "breath", "charge", "stomp"};
        std::vector<std::string> kindShown;
        for (const auto& k : kKinds) kindShown.push_back(mountAttackKindLabel(k));
        int remove = -1;
        for (size_t i = 0; i < m.attacks.size(); ++i) {
            MountAttack& a = m.attacks[i];
            const std::string id = "m_mo_a" + std::to_string(i);
            static const char* kTitles[EnemyMount::kMaxAttacks] = {"Attaque 1", "Attaque 2", "Attaque 3", "Attaque 4"};
            ui.label(kTitles[i], {x, y}, 18, ui.theme().accent, Align::Left, FontFace::Bold);
            y += ui.s(30);
            FieldRow ar = rows();
            c |= ui.textField(id + "_name", ar.field("Nom"), a.name, "", 40);
            if (cycleOf(ui, id + "_kind", {x, y, w, ui.s(46)}, "Type", a.kind, kKinds, kindShown)) c = true;
            y += ui.s(54);
            FieldRow br = rows();
            c |= ui.numberField(id + "_dmg", br.field("Dégâts"), a.damage, 0.5f, 0, 50, "%.1f");
            c |= ui.numberField(id + "_st", br.field("Endurance"), a.stamina, 1, 0, 1000, "%.0f");
            c |= ui.numberField(id + "_cd", br.field("Recharge (s)"), a.cooldown, 0.05f, 0.05f, 30, "%.2f");
            c |= ui.numberField(id + "_rg", br.field(a.kind == "stomp" ? "Rayon" : (a.kind == "bite" ? "Portée" : "Distance")), a.range, 2, 4, 600, "%.0f");
            if (a.kind == "breath" || a.kind == "charge") c |= ui.numberField(id + "_sp", br.field("Vitesse (px/s)"), a.speed, 10, 20, 1200, "%.0f");
            if (a.kind == "breath") {
                float count = static_cast<float>(a.count);
                if (ui.numberField(id + "_n", br.field("Tirs"), count, 1, 1, 7, "%.0f")) {
                    a.count = static_cast<int>(count);
                    c = true;
                }
                c |= ui.numberField(id + "_spr", br.field("Écart (°)"), a.spread, 1, 0, 90, "%.0f");
                c |= ui.textField(id + "_proj", br.field("Tir (clip)"), a.projectile, "fireball", 40);
                c |= ui.toggle(id + "_fire", {x, y, w, ui.s(42)}, "Tir de feu (fond les cristaux)", a.fire);
                y += ui.s(50);
            }
            c |= ui.textField(id + "_fx", br.field("Effet à l'impact"), a.effect, "hit_spark", 40);
            if (ui.button(id + "_del", {x, y, w, ui.s(40)}, "Retirer cette attaque")) remove = static_cast<int>(i);
            y += ui.s(48);
        }
        if (remove >= 0) {
            m.attacks.erase(m.attacks.begin() + remove);
            c = true;
        }
        if (m.attacks.size() < EnemyMount::kMaxAttacks && ui.button("m_mo_add", {x, y, w, ui.s(40)}, "Ajouter une attaque")) {
            m.attacks.push_back(MountAttack{});
            c = true;
        }
        if (m.attacks.size() < EnemyMount::kMaxAttacks) y += ui.s(48);
    }
    return c;
}

}  // namespace cosmic
