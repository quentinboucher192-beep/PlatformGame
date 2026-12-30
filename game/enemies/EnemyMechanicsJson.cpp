// 2.109: the JSON of the opt-in mechanics of the entities (EnemyDefinition.h, docs/ENEMY_FORMAT.md § 2.4 to § 2.17):
// each block read with its values kept within their ranges (the import refuses what is out of them:
// EnemyPackage.cpp), and written only when present, all its fields, so that a definition without any keeps its
// bytes and the fingerprints of its levels.

#include <algorithm>

#include "game/enemies/EnemyDefinition.h"

namespace cosmic {

namespace {

float num(const Json& j, const char* k, float def, float lo, float hi) { return std::clamp(jget<float>(j, k, def), lo, hi); }

/// The overrides of a rage (an egg's « rage », « enrage »): `hp` only for the egg's.
EggRage readRage(const Json& r, Color tintDefault) {
    EggRage x;
    x.tint = tintDefault;
    if (!r.is_object()) return x;
    x.hp = num(r, "hp", 0.0f, 0.0f, 10000.0f);
    x.speedMultiplier = num(r, "speedMultiplier", 1.0f, 0.2f, 4.0f);
    x.damageMultiplier = num(r, "damageMultiplier", 1.0f, 0.0f, 4.0f);
    x.cooldownMultiplier = num(r, "cooldownMultiplier", 1.0f, 0.1f, 4.0f);
    x.scaleMultiplier = num(r, "scaleMultiplier", 1.0f, 0.5f, 2.0f);
    if (r.contains("tint")) x.tint = colorFromJson(r["tint"], tintDefault);
    if (r.contains("light") && r["light"].is_object()) {
        x.hasLight = true;
        x.lightColor = colorFromJson(r["light"].value("color", Json()), x.lightColor);
        x.lightRadius = num(r["light"], "radius", x.lightRadius, 0.0f, 1000.0f);
    }
    if (r.contains("score")) x.score = std::clamp(jget<int>(r, "score", 0), 0, 100000);
    x.anim = jstr(r, "anim", "rage");
    return x;
}

Json writeRage(const EggRage& r) {
    Json j = {{"speedMultiplier", r.speedMultiplier}, {"damageMultiplier", r.damageMultiplier}, {"cooldownMultiplier", r.cooldownMultiplier},
              {"scaleMultiplier", r.scaleMultiplier}, {"tint", r.tint.toHex()},                {"anim", r.anim}};
    if (r.hasLight) j["light"] = {{"color", r.lightColor.toHex()}, {"radius", r.lightRadius}};
    if (r.score >= 0) j["score"] = r.score;
    return j;
}

Json obj(const Json& j, const char* k) {
    auto it = j.find(k);
    return it != j.end() && it->is_object() ? *it : Json();
}

}  // namespace

const char* mountKindId(MountKind k) {
    switch (k) {
        case MountKind::Flyer: return "flyer";
        case MountKind::Climber: return "climber";
        case MountKind::Swimmer: return "swimmer";
        default: return "runner";
    }
}

const char* mountKindLabel(MountKind k) {
    switch (k) {
        case MountKind::Flyer: return "Volant";
        case MountKind::Climber: return "Grimpeur";
        case MountKind::Swimmer: return "Nageur";
        default: return "Coureur";
    }
}

MountKind mountKindFromId(const std::string& id) {
    for (int i = 0; i < static_cast<int>(MountKind::Count); ++i)
        if (id == mountKindId(static_cast<MountKind>(i))) return static_cast<MountKind>(i);
    return MountKind::Runner;
}

const char* mountAttackKindLabel(const std::string& kind) {
    if (kind == "breath") return "Souffle";
    if (kind == "charge") return "Charge";
    if (kind == "stomp") return "Piétinement";
    return "Morsure";
}

void EnemyDefinition::readMechanics(const Json& j) {
    if (const Json o = obj(j, "enrage"); !o.is_null()) {
        EnemyEnrage e;
        e.hpRatio = num(o, "hpRatio", 0.3f, 0.01f, 0.99f);
        e.rage = readRage(o, kEnrageTint);
        e.rage.hp = 0.0f;  // the rage at a threshold keeps its health
        enrage = e;
    }
    if (const Json o = obj(j, "fuse"); !o.is_null()) {
        EnemyFuse f;
        f.seconds = num(o, "seconds", 3.0f, 0.5f, 60.0f);
        f.trigger = jstr(o, "trigger", "sight");
        if (f.trigger != "spawn" && f.trigger != "hit") f.trigger = "sight";
        f.radius = num(o, "radius", 48.0f, 8.0f, 400.0f);
        f.damage = num(o, "damage", 2.0f, 0.0f, 50.0f);
        f.knockback = num(o, "knockback", 280.0f, 0.0f, 3000.0f);
        f.effect = jstr(o, "effect", "explosion");
        f.sound = jstr(o, "sound", "sounds/bomb_explode.wav");
        f.beep = jstr(o, "beep", "sounds/timer_tick.wav");
        f.resetOnHit = jget<bool>(o, "resetOnHit", false);
        f.defuseByKill = jget<bool>(o, "defuseByKill", false);
        f.chain = jget<bool>(o, "chain", false);
        fuse = f;
    }
    if (const Json o = obj(j, "bounce"); !o.is_null()) {
        EnemyBounce b;
        b.angle = num(o, "angle", 45.0f, 5.0f, 85.0f);
        b.gain = num(o, "gain", 0.0f, 0.0f, 200.0f);
        b.maxSpeed = num(o, "maxSpeed", 0.0f, 0.0f, 1000.0f);
        b.bouncyTop = jget<bool>(o, "bouncyTop", false);
        b.boost = num(o, "boost", 360.0f, 100.0f, 900.0f);
        bounce = b;
    }
    if (const Json o = obj(j, "link"); !o.is_null()) {
        EnemyLink l;
        l.reviveSeconds = num(o, "reviveSeconds", 4.0f, 0.5f, 60.0f);
        l.beamDamage = num(o, "beamDamage", 0.0f, 0.0f, 50.0f);
        l.beamColor = colorFromJson(o.value("beamColor", Json()), l.beamColor);
        l.range = num(o, "range", 480.0f, 32.0f, 4000.0f);
        link = l;
    }
    if (const Json o = obj(j, "frontShield"); !o.is_null()) {
        EnemyFrontShield s;
        s.angle = num(o, "angle", 120.0f, 10.0f, 300.0f);
        s.turnSpeed = num(o, "turnSpeed", 2.5f, 0.1f, 30.0f);
        s.sound = jstr(o, "sound", "sounds/shield_block.wav");
        frontShield = s;
    }
    if (const Json o = obj(j, "disguise"); !o.is_null()) {
        EnemyDisguise d;
        d.as = jstr(o, "as", "shard");
        if (d.as != "health_orb" && d.as != "energy_orb") d.as = "shard";
        d.revealRange = num(o, "revealRange", 40.0f, 4.0f, 400.0f);
        d.anim = jstr(o, "anim", "reveal");
        disguise = d;
    }
    if (const Json o = obj(j, "totem"); !o.is_null()) {
        EnemyTotem t;
        t.id = jstr(o, "id", "");
        t.offset = vec2FromJson(o.value("offset", Json()), t.offset);
        t.offset.x = std::clamp(t.offset.x, -1000.0f, 1000.0f);
        t.offset.y = std::clamp(t.offset.y, -1000.0f, 1000.0f);
        t.stun = num(o, "stun", 2.0f, 0.0f, 30.0f);
        t.beamColor = colorFromJson(o.value("beamColor", Json()), t.beamColor);
        totem = t;
    }
    if (const Json o = obj(j, "shadow"); !o.is_null()) {
        EnemyShadow s;
        s.delay = num(o, "delay", 1.5f, 0.2f, 10.0f);
        s.destructible = jget<bool>(o, "destructible", true);
        shadow = s;
    }
    if (const Json o = obj(j, "packLeader"); !o.is_null()) {
        EnemyPackLeader p;
        p.packId = jstr(o, "packId", "");
        p.effect = jstr(o, "effect", "flee");
        if (p.effect != "enrage" && p.effect != "stun") p.effect = "flee";
        p.seconds = num(o, "seconds", 5.0f, 0.5f, 60.0f);
        packLeader = p;
    }
    packId = jstr(j, "packId", "");
    if (const Json o = obj(j, "stealPower"); !o.is_null()) {
        EnemyStealPower s;
        s.seconds = num(o, "seconds", 6.0f, 0.5f, 60.0f);
        stealPower = s;
    }
    if (const Json o = obj(j, "armorPlates"); !o.is_null()) {
        EnemyArmor a;
        a.plates = std::clamp(jget<int>(o, "plates", 3), 1, 12);
        a.plateHp = num(o, "plateHp", 2.0f, 0.1f, 1000.0f);
        a.weakBack = jget<bool>(o, "weakBack", false);
        armorPlates = a;
    }
    if (const Json o = obj(j, "phase"); !o.is_null()) {
        EnemyPhase p;
        p.cycleSeconds = num(o, "cycleSeconds", 5.0f, 0.5f, 60.0f);
        p.phaseSeconds = std::min(num(o, "phaseSeconds", 1.5f, 0.1f, 60.0f), p.cycleSeconds * 0.9f);
        p.telegraph = num(o, "telegraph", 0.5f, 0.0f, 5.0f);
        phase = p;
    }
    if (const Json o = obj(j, "pullAura"); !o.is_null()) {
        EnemyPullAura a;
        a.radius = num(o, "radius", 120.0f, 8.0f, 1000.0f);
        a.strength = num(o, "strength", 50.0f, -140.0f, 140.0f);
        a.coreRadius = num(o, "coreRadius", 0.0f, 0.0f, 400.0f);
        a.coreDamage = num(o, "coreDamage", 1.0f, 0.0f, 50.0f);
        pullAura = a;
    }
    if (const Json o = obj(j, "mount"); !o.is_null()) {
        EnemyMount m;
        m.kind = mountKindFromId(jstr(o, "kind", "runner"));
        m.tameRatio = num(o, "tameRatio", 0.35f, 0.05f, 1.0f);
        m.hp = num(o, "hp", 6.0f, 1.0f, 1000.0f);
        m.speed = num(o, "speed", 1.3f, 0.5f, 3.0f);
        m.jump = num(o, "jump", 1.15f, 0.5f, 2.0f);
        m.stamina = num(o, "stamina", 100.0f, 10.0f, 1000.0f);
        m.staminaRegen = num(o, "staminaRegen", 35.0f, 0.0f, 1000.0f);
        m.effortCost = num(o, "effortCost", 30.0f, 0.0f, 1000.0f);
        m.effortSpeed = num(o, "effortSpeed", 170.0f, 20.0f, 600.0f);
        m.seat = num(o, "seat", 0.45f, 0.0f, 1.0f);
        m.accel = num(o, "accel", 1.0f, 0.5f, 2.0f);  // 2.236
        m.weight = num(o, "weight", 1.0f, 0.5f, 2.0f);
        m.glide = num(o, "glide", 1.0f, 0.5f, 2.0f);
        m.lava = jget<bool>(o, "lava", false);  // 2.242
        m.current = num(o, "current", 1.0f, 0.0f, 1.0f);  // 2.241
        m.surf = jget<bool>(o, "surf", false);
        m.dive = jget<bool>(o, "dive", false);
        if (const auto it = o.find("attacks"); it != o.end() && it->is_array())
            for (const Json& a : *it) {
                if (!a.is_object() || m.attacks.size() >= EnemyMount::kMaxAttacks) continue;
                MountAttack x;
                x.name = jstr(a, "name", x.name);
                x.kind = jstr(a, "kind", x.kind);
                if (x.kind != "bite" && x.kind != "breath" && x.kind != "charge" && x.kind != "stomp") x.kind = "bite";
                x.damage = num(a, "damage", 2.0f, 0.0f, 50.0f);
                x.stamina = num(a, "stamina", 10.0f, 0.0f, 1000.0f);
                x.cooldown = num(a, "cooldown", 0.5f, 0.05f, 30.0f);
                x.range = num(a, "range", 28.0f, 4.0f, 600.0f);
                x.speed = num(a, "speed", 260.0f, 20.0f, 1200.0f);
                x.count = std::clamp(jget<int>(a, "count", 1), 1, 7);
                x.spread = num(a, "spread", 12.0f, 0.0f, 90.0f);
                x.projectile = jstr(a, "projectile", x.projectile);
                x.effect = jstr(a, "effect", x.effect);
                x.sound = jstr(a, "sound", x.sound);
                x.fire = jget<bool>(a, "fire", false);  // simulation 52
                m.attacks.push_back(x);
            }
        mount = m;
    }
}

void EnemyDefinition::writeMechanics(Json& j) const {
    if (enrage) {
        Json e = writeRage(enrage->rage);
        e["hpRatio"] = enrage->hpRatio;
        j["enrage"] = e;
    }
    if (fuse)
        j["fuse"] = {{"seconds", fuse->seconds},         {"trigger", fuse->trigger},   {"radius", fuse->radius},
                     {"damage", fuse->damage},           {"knockback", fuse->knockback}, {"effect", fuse->effect},
                     {"sound", fuse->sound},             {"beep", fuse->beep},          {"resetOnHit", fuse->resetOnHit},
                     {"defuseByKill", fuse->defuseByKill}, {"chain", fuse->chain}};
    if (bounce && movement == MovementType::Bounce)  // its settings only with its movement (the format's rule)
        j["bounce"] = {{"angle", bounce->angle},
                       {"gain", bounce->gain},
                       {"maxSpeed", bounce->maxSpeed},
                       {"bouncyTop", bounce->bouncyTop},
                       {"boost", bounce->boost}};
    if (link)
        j["link"] = {{"reviveSeconds", link->reviveSeconds}, {"beamDamage", link->beamDamage}, {"beamColor", link->beamColor.toHex()}, {"range", link->range}};
    if (frontShield) j["frontShield"] = {{"angle", frontShield->angle}, {"turnSpeed", frontShield->turnSpeed}, {"sound", frontShield->sound}};
    if (disguise) j["disguise"] = {{"as", disguise->as}, {"revealRange", disguise->revealRange}, {"anim", disguise->anim}};
    if (totem)
        j["totem"] = {{"id", totem->id}, {"offset", cosmic::toJson(totem->offset)}, {"stun", totem->stun}, {"beamColor", totem->beamColor.toHex()}};
    if (shadow) j["shadow"] = {{"delay", shadow->delay}, {"destructible", shadow->destructible}};
    if (packLeader) j["packLeader"] = {{"packId", packLeader->packId}, {"effect", packLeader->effect}, {"seconds", packLeader->seconds}};
    if (!packId.empty()) j["packId"] = packId;
    if (stealPower) j["stealPower"] = {{"seconds", stealPower->seconds}};
    if (armorPlates) j["armorPlates"] = {{"plates", armorPlates->plates}, {"plateHp", armorPlates->plateHp}, {"weakBack", armorPlates->weakBack}};
    if (phase) j["phase"] = {{"phaseSeconds", phase->phaseSeconds}, {"cycleSeconds", phase->cycleSeconds}, {"telegraph", phase->telegraph}};
    if (pullAura)
        j["pullAura"] = {{"radius", pullAura->radius}, {"strength", pullAura->strength}, {"coreRadius", pullAura->coreRadius}, {"coreDamage", pullAura->coreDamage}};
    if (mount) {
        Json attacks = Json::array();
        for (const MountAttack& a : mount->attacks) {
            attacks.push_back({{"name", a.name},     {"kind", a.kind},         {"damage", a.damage},   {"stamina", a.stamina},
                               {"cooldown", a.cooldown}, {"range", a.range},   {"speed", a.speed},     {"count", a.count},
                               {"spread", a.spread}, {"projectile", a.projectile}, {"effect", a.effect}, {"sound", a.sound}});
            if (a.fire) attacks.back()["fire"] = true;  // simulation 52: written only when set (a mount of before keeps its bytes)
        }
        j["mount"] = {{"kind", mountKindId(mount->kind)}, {"tameRatio", mount->tameRatio},     {"hp", mount->hp},
                      {"speed", mount->speed},            {"jump", mount->jump},               {"stamina", mount->stamina},
                      {"staminaRegen", mount->staminaRegen}, {"effortCost", mount->effortCost}, {"effortSpeed", mount->effortSpeed},
                      {"seat", mount->seat},              {"attacks", attacks}};
        // 2.236: written only when set (a mount of before keeps its definition, and its fingerprint, to the byte).
        if (mount->accel != 1.0f) j["mount"]["accel"] = mount->accel;
        if (mount->weight != 1.0f) j["mount"]["weight"] = mount->weight;
        if (mount->glide != 1.0f) j["mount"]["glide"] = mount->glide;
        if (mount->lava) j["mount"]["lava"] = true;  // 2.242
        if (mount->current != 1.0f) j["mount"]["current"] = mount->current;  // 2.241
        if (mount->surf) j["mount"]["surf"] = true;
        if (mount->dive) j["mount"]["dive"] = true;
    }
}

}  // namespace cosmic
