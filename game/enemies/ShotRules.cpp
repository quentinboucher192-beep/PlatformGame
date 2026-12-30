#include "game/enemies/ShotRules.h"

#include <algorithm>

namespace cosmic {

namespace {
constexpr const char* kTrails[] = {"", "fire", "ice", "poison", "shock"};
}  // namespace

const char* shotTrailId(ShotTrail t) { return kTrails[static_cast<int>(t)]; }

ShotTrail shotTrailFromId(const std::string& id) {
    for (int i = 1; i < 5; ++i)
        if (id == kTrails[i]) return static_cast<ShotTrail>(i);
    return ShotTrail::None;
}

bool ShotRules::any() const {
    return fuse > 0.0f || bounceOnPlayerAttack || split > 0 || boomerang || mine || wave > 0.0f || accel != 0.0f ||
           trail != ShotTrail::None || pierce > 0 || pierceWalls || orbitFirst > 0.0f || shotHp > 0 ||
           sticky > 0.0f;
}

void ShotRules::write(Json& j) const {
    // Only what is set: the attacks of before keep their JSON (and the fingerprints of the levels).
    if (fuse > 0.0f) j["fuse"] = fuse;
    if (bounceSpeed != 1.0f) j["bounceSpeed"] = bounceSpeed;
    if (bounceDamping > 0.0f) j["bounceDamping"] = bounceDamping;
    if (bounceOnPlayerAttack) j["bounceOnPlayerAttack"] = true;
    if (stunShooter > 0.0f) j["stunShooter"] = stunShooter;
    if (split > 0) j["split"] = split;
    if (splitSpread > 0.0f) j["splitSpread"] = splitSpread;
    if (splitSpeed > 0.0f) j["splitSpeed"] = splitSpeed;
    if (!splitProjectile.empty()) j["splitProjectile"] = splitProjectile;
    if (splitDamage > 0.0f) j["splitDamage"] = splitDamage;
    if (boomerang) j["boomerang"] = true;
    if (mine) j["mine"] = true;
    if (armSeconds != 1.0f) j["armSeconds"] = armSeconds;
    if (triggerRadius != 32.0f) j["triggerRadius"] = triggerRadius;
    if (wave > 0.0f) j["wave"] = wave;
    if (waveFrequency > 0.0f) j["waveFrequency"] = waveFrequency;
    if (accel != 0.0f) j["accel"] = accel;
    if (maxSpeed > 0.0f) j["maxSpeed"] = maxSpeed;
    if (trail != ShotTrail::None) j["trail"] = shotTrailId(trail);
    if (trailDuration > 0.0f) j["trailDuration"] = trailDuration;
    if (trailSpacing > 0.0f) j["trailSpacing"] = trailSpacing;
    if (trailDamage != 1.0f) j["trailDamage"] = trailDamage;
    if (pierce > 0) j["pierce"] = pierce;
    if (pierceWalls) j["pierceWalls"] = true;
    if (orbitFirst > 0.0f) j["orbitFirst"] = orbitFirst;
    if (orbitRadius > 0.0f) j["orbitRadius"] = orbitRadius;
    if (shotHp > 0) j["shotHp"] = shotHp;
    if (sticky > 0.0f) j["sticky"] = sticky;
}

void ShotRules::read(const Json& j) {
    fuse = std::clamp(jget<float>(j, "fuse", 0.0f), 0.0f, 10.0f);
    bounceSpeed = std::clamp(jget<float>(j, "bounceSpeed", 1.0f), 0.1f, 1.5f);
    bounceDamping = std::clamp(jget<float>(j, "bounceDamping", 0.0f), 0.0f, 1.0f);
    bounceOnPlayerAttack = jget<bool>(j, "bounceOnPlayerAttack", false);
    stunShooter = std::clamp(jget<float>(j, "stunShooter", 0.0f), 0.0f, 10.0f);
    split = std::clamp(jget<int>(j, "split", 0), 0, 12);
    splitSpread = std::clamp(jget<float>(j, "splitSpread", 0.0f), 0.0f, 360.0f);
    splitSpeed = std::clamp(jget<float>(j, "splitSpeed", 0.0f), 0.0f, 3000.0f);
    splitProjectile = jstr(j, "splitProjectile", "");
    splitDamage = std::clamp(jget<float>(j, "splitDamage", 0.0f), 0.0f, 50.0f);
    boomerang = jget<bool>(j, "boomerang", false);
    mine = jget<bool>(j, "mine", false);
    armSeconds = std::clamp(jget<float>(j, "armSeconds", 1.0f), 0.0f, 10.0f);
    triggerRadius = std::clamp(jget<float>(j, "triggerRadius", 32.0f), 8.0f, 200.0f);
    wave = std::clamp(jget<float>(j, "wave", 0.0f), 0.0f, 200.0f);
    waveFrequency = std::clamp(jget<float>(j, "waveFrequency", 0.0f), 0.0f, 10.0f);
    accel = std::clamp(jget<float>(j, "accel", 0.0f), -3000.0f, 3000.0f);
    maxSpeed = std::clamp(jget<float>(j, "maxSpeed", 0.0f), 0.0f, 3000.0f);
    trail = shotTrailFromId(jstr(j, "trail", ""));
    trailDuration = std::clamp(jget<float>(j, "trailDuration", 0.0f), 0.0f, 10.0f);
    trailSpacing = std::clamp(jget<float>(j, "trailSpacing", 0.0f), 0.0f, 200.0f);
    trailDamage = std::clamp(jget<float>(j, "trailDamage", 1.0f), 0.0f, 50.0f);
    pierce = std::clamp(jget<int>(j, "pierce", 0), 0, 8);
    pierceWalls = jget<bool>(j, "pierceWalls", false);
    orbitFirst = std::clamp(jget<float>(j, "orbitFirst", 0.0f), 0.0f, 10.0f);
    orbitRadius = std::clamp(jget<float>(j, "orbitRadius", 0.0f), 0.0f, 300.0f);
    shotHp = std::clamp(jget<int>(j, "shotHp", 0), 0, 3);
    sticky = std::clamp(jget<float>(j, "sticky", 0.0f), 0.0f, 10.0f);
}

}  // namespace cosmic
