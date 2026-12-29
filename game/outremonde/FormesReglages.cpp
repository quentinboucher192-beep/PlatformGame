#include "game/outremonde/FormesReglages.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "game/outremonde/Formes.h"

namespace cosmic::outremonde {

namespace {

// The order of the enum. The same ids, origins and bounds as server/src/outremondeFormes.ts (tests/test_outremonde_
// reglages.cpp reads it there); the French names are the site's (server/site/config.js, FORME_REGLAGES).
// A factor (« ×Nova ») multiplies Nova's own value; a size in px; a speed in px/s; an acceleration in px/s²; a time in s.
const ReglageInfo kTable[kReglages] = {
    // Mini
    {"mini.largeur", 6.0f, 2.0f, 32.0f, false},
    {"mini.hauteur", 10.0f, 2.0f, 40.0f, false},
    {"mini.saut", 30.0f, 2.0f, 200.0f, false},
    {"mini.vitesse", 0.85f, 0.1f, 4.0f, false},
    {"mini.mur_x", 0.8f, 0.0f, 4.0f, false},
    {"mini.attaque_x", 14.0f, 1.0f, 64.0f, false},
    {"mini.attaque_y", 12.0f, 1.0f, 64.0f, false},
    {"mini.recul_x", 0.8f, 0.0f, 4.0f, false},
    {"mini.recul_y", 0.75f, 0.0f, 4.0f, false},
    {"mini.coups", 2.0f, 1.0f, 10.0f, true},
    // Foreuse
    {"foreuse.largeur", 14.0f, 2.0f, 32.0f, false},
    {"foreuse.hauteur", 12.0f, 2.0f, 40.0f, false},
    {"foreuse.vitesse", 52.0f, 5.0f, 600.0f, false},
    {"foreuse.marche", 36.0f, 5.0f, 600.0f, false},
    {"foreuse.air", 0.5f, 0.0f, 4.0f, false},
    {"foreuse.recul", 0.6f, 0.0f, 4.0f, false},
    {"foreuse.creuse", 150.0f, 10.0f, 800.0f, false},
    {"foreuse.creuse_elan", 1400.0f, 50.0f, 10000.0f, false},
    {"foreuse.coups", 1.0f, 1.0f, 10.0f, true},
    // Boule
    {"boule.largeur", 14.0f, 2.0f, 32.0f, false},
    {"boule.hauteur", 14.0f, 2.0f, 40.0f, false},
    {"boule.vitesse", 2.0f, 0.1f, 6.0f, false},
    {"boule.saut", 40.0f, 2.0f, 200.0f, false},
    {"boule.elan", kRollAccel, 10.0f, 4000.0f, false},
    {"boule.roule", kRollFriction, 0.0f, 4000.0f, false},
    {"boule.frein", kRollBrake, 10.0f, 8000.0f, false},
    {"boule.air_pousse", 0.6f, 0.0f, 4.0f, false},
    {"boule.air_libre", 0.25f, 0.0f, 4.0f, false},
    {"boule.rebond_min", kBounceMin, 0.0f, 800.0f, false},
    {"boule.rebond_garde", kBounceKeep, 0.0f, 1.5f, false},
    {"boule.gouttiere_poids", kRailGravity, 0.0f, 4.0f, false},
    {"boule.gouttiere_pousse", kRailPush, 0.0f, 2000.0f, false},
    {"boule.gouttiere_prise", kRailTouch, 0.1f, 8.0f, false},
    {"boule.gouttiere_max", 1.4f, 0.5f, 5.0f, false},
    {"boule.gouttiere_choc", 0.5f, 0.0f, 1.5f, false},
    {"boule.battant", kFlapSpeed, 0.0f, 1000.0f, false},
    {"boule.coups", 1.0f, 1.0f, 10.0f, true},
    // Géante
    {"geante.taille", 2.0f, 0.5f, 4.0f, false},
    {"geante.vitesse", 0.6f, 0.1f, 4.0f, false},
    {"geante.elan", 0.6f, 0.05f, 4.0f, false},
    {"geante.virage", 0.5f, 0.05f, 4.0f, false},
    {"geante.saut", kGeanteJump, 2.0f, 200.0f, false},
    {"geante.mur_x", 0.6f, 0.0f, 4.0f, false},
    {"geante.grimpe", 0.6f, 0.0f, 4.0f, false},
    {"geante.nage", 0.6f, 0.0f, 4.0f, false},
    {"geante.attaque", 1.8f, 0.1f, 6.0f, false},
    {"geante.degats", 2.0f, 0.0f, 10.0f, false},
    {"geante.recul", 0.4f, 0.0f, 4.0f, false},
    {"geante.ecrase", kGeanteCrush, 0.0f, 2.0f, false},
    {"geante.brise", kGeanteReach, 0.0f, 32.0f, false},
    {"geante.coups", 1.0f, 1.0f, 10.0f, true},
    // Poisson
    {"poisson.largeur", 14.0f, 2.0f, 32.0f, false},
    {"poisson.hauteur", 10.0f, 2.0f, 40.0f, false},
    {"poisson.bond", kPoissonHop, 1.0f, 200.0f, false},
    {"poisson.vitesse", 0.4f, 0.05f, 4.0f, false},
    {"poisson.mur_x", 0.4f, 0.0f, 4.0f, false},
    {"poisson.grimpe", 0.4f, 0.0f, 4.0f, false},
    {"poisson.nage", kPoissonSwim, 10.0f, 1000.0f, false},
    {"poisson.courant", kPoissonCurrent, 0.0f, 2.0f, false},
    {"poisson.brasse", 900.0f, 20.0f, 8000.0f, false},
    {"poisson.arret", 600.0f, 20.0f, 8000.0f, false},
    {"poisson.surface", 0.6f, 0.0f, 1.0f, false},
    {"poisson.coups", 1.0f, 1.0f, 10.0f, true},
    // Ressort
    {"ressort.largeur", 10.0f, 2.0f, 32.0f, false},
    {"ressort.hauteur", 18.0f, 2.0f, 40.0f, false},
    {"ressort.foulee", kRessortStride, 5.0f, 600.0f, false},
    {"ressort.grimpe", 0.5f, 0.0f, 4.0f, false},
    {"ressort.pas", kRessortHop, 1.0f, 200.0f, false},
    {"ressort.saut_court", kRessortLow, 1.0f, 400.0f, false},
    {"ressort.saut_charge", kRessortHigh, 1.0f, 600.0f, false},
    {"ressort.charge", kRessortCharge, 0.05f, 5.0f, false},
    {"ressort.mur", kRessortKick, 0.0f, 400.0f, false},
    {"ressort.mur_libre", kRessortFree, 0.0f, 2.0f, false},
    {"ressort.mur_vitesse", 60.0f, 0.0f, 800.0f, false},
    {"ressort.mega", kRessortMega, 1.0f, 800.0f, false},
    {"ressort.mega_avant", kRessortMegaAvant, 0.0f, 0.5f, false},
    {"ressort.mega_apres", kRessortMegaApres, 0.0f, 0.5f, false},
    {"ressort.coups", 1.0f, 1.0f, 10.0f, true},
    // Ombre
    {"ombre.discrete", kOmbreSneak, 0.0f, 600.0f, false},
    {"ombre.fond", kOmbreMelt, 0.01f, 30.0f, false},
    {"ombre.coups", 1.0f, 1.0f, 10.0f, true},
    // Hélico
    {"helico.largeur", 12.0f, 2.0f, 32.0f, false},  // 2.235: Nova herself under her rotor (her own box: 10 × 22)
    {"helico.hauteur", 22.0f, 2.0f, 40.0f, false},
    {"helico.vitesse", kHelicoSpeed, 5.0f, 600.0f, false},
    {"helico.montee", kHelicoLift, 5.0f, 600.0f, false},
    {"helico.montee_elan", 1.5f, 0.1f, 8.0f, false},
    {"helico.rotor", kHelicoRotor, 0.1f, 60.0f, false},
    {"helico.repos", kHelicoRest, 0.01f, 30.0f, false},
    {"helico.souffle", kHelicoBlow, 0.0f, 300.0f, false},
    {"helico.souffle_temps", kHelicoBlowTime, 0.01f, 10.0f, false},
    {"helico.coups", 1.0f, 1.0f, 10.0f, true},
};

}  // namespace

const ReglageInfo& reglageInfo(Reglage r) {
    const int i = static_cast<int>(r);
    return kTable[i >= 0 && i < kReglages ? i : 0];
}

Reglage reglageFromId(const char* id) {
    if (!id) return Reglage::Count;
    for (int i = 0; i < kReglages; ++i)
        if (std::strcmp(id, kTable[i].id) == 0) return static_cast<Reglage>(i);
    return Reglage::Count;
}

Reglages::Reglages() {
    for (int i = 0; i < kReglages; ++i) v[static_cast<size_t>(i)] = kTable[i].origine;
}

void Reglages::set(Reglage r, float x) {
    const int i = static_cast<int>(r);
    if (i < 0 || i >= kReglages) return;
    const ReglageInfo& info = kTable[i];
    if (!std::isfinite(x)) x = info.origine;
    x = std::clamp(x, info.min, info.max);
    if (info.entier) x = std::round(x);
    v[static_cast<size_t>(i)] = x;
}

bool Reglages::origine() const { return *this == reglagesOrigine(); }

const Reglages& reglagesOrigine() {
    static const Reglages r;
    return r;
}

}  // namespace cosmic::outremonde
