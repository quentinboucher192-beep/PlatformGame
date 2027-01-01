// L'Outremonde, « L'épreuve du pouvoir » : les leçons que le solveur ne sait pas jouer (Bouclier, Onde, Tir chargé).
// Chaque salle est bâtie pour de bon par le générateur (tools/levelgen/outremonde_lecons_essai.py : le type livré, dans
// un monde d'essai agrandi, hors du dépôt), puis le geste est joué dans la vraie boucle, entrée par entrée, comme le
// rejoue un replay (stepWorld + InputFrame). La leçon est prouvée quand Nova, partie de la bouche de la galerie, entre
// dans la zone de fin puis ramasse le trésor ; et la contre-épreuve : la même marche sans le geste n'y arrive pas.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/FileUtil.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
constexpr float kDt = 1.0f / 120.0f;
#ifdef _WIN32
#define COSMIC_OML_NULL "NUL"
#else
#define COSMIC_OML_NULL "/dev/null"
#endif

struct Salle {
    bool batie = false;
    LevelData niveau;
    Json reperes;
    Rect fin;                   // la zone qui réussit la salle
    std::vector<Rect> barrieres;  // les murs de pouvoir de la leçon
    std::vector<Rect> recepteurs;
    Vec2 tresor;                // le dernier éclat, le plus loin de la bouche
    float sens = 1.0f;          // de la bouche vers le fond
};

/// Les leçons de `lecons` (pouvoir, style), bâties par le générateur en un appel : un monde d'essai par leçon, générés en même
/// temps, une vingtaine de minutes en tout (2.249 : l'un après l'autre, trois fois, pesait sur le temps de la CI).
/// Rend le dossier des niveaux, vide sans python3 (le test est alors sauté, et le dit).
std::filesystem::path batirTout(const std::vector<std::pair<std::string, int>>& lecons) {
    if (std::system("python3 -c \"import json\" > " COSMIC_OML_NULL " 2>&1") != 0) {
        std::printf("  (python3 absent : leçons sautées)\n");
        return {};
    }
    std::error_code ec;
    const auto dossier = std::filesystem::temp_directory_path(ec) / "cosmic_lecons";
    std::filesystem::create_directories(dossier, ec);
    std::string commande = "python3 tools/levelgen/outremonde_lecons_essai.py";
    for (const auto& [pouvoir, style] : lecons)
        commande += " " + pouvoir + " " + std::to_string(style) + " \"" + (dossier / (pouvoir + "_" + std::to_string(style) + ".json")).string() + "\"";
    CHECK(std::system((commande + " > " COSMIC_OML_NULL " 2>&1").c_str()) == 0);
    return dossier;
}

/// La salle d'une leçon bâtie par batirTout (dans `dossier`). `batie` faux si le dossier est vide (pas de python3).
Salle batir(const std::filesystem::path& dossier, const std::string& pouvoir, int style) {
    Salle s;
    if (dossier.empty()) return s;
    const auto fichier = dossier / (pouvoir + "_" + std::to_string(style) + ".json");
    auto j = FileUtil::loadJson(fichier);
    auto r = FileUtil::loadJson(fichier.string() + ".reperes.json");
    CHECK(j.has_value());
    CHECK(r.has_value());
    if (!j || !r) return s;
    std::string err;
    auto l = LevelData::fromJson(*j, &err);
    CHECK(l.has_value());
    if (!l) return s;
    s.niveau = *l;
    s.niveau.intro.steps.clear();
    s.reperes = *r;
    Vec2 depart;
    std::vector<Vec2> eclats;
    // The lesson's own stretch, from its mouth to its treasure (the landmark « le trésor… »): the room's dressing
    // (2.240: an alcove of shards behind a power wall) lies outside it and is not the lesson.
    float x0 = -1e9f, x1 = 1e9f;
    for (const auto& [nom, trajet] : s.reperes.items())
        if (nom.rfind("le trésor", 0) == 0) {
            const float a = trajet["depart"][0].get<float>(), b = trajet["arrivee"][0].get<float>();
            x0 = std::min(a, b) - 32.0f;
            x1 = std::max(a, b) + 32.0f;
        }
    auto lecon = [&](const Rect& q) { return q.x + q.w > x0 && q.x < x1; };
    for (const auto& o : s.niveau.objects) {
        if (o.type == "trigger") s.fin = o.rect;
        if (o.type == "power_gate" && lecon(o.rect)) s.barrieres.push_back(o.rect);
        if (o.type == "receptor" && lecon(o.rect)) s.recepteurs.push_back(o.rect);
        if (o.type == "player_start") depart = o.rect.center();
        if (o.type == "shard" && lecon(o.rect)) eclats.push_back(o.rect.center());
    }
    CHECK(s.fin.w > 0.0f);
    CHECK(!eclats.empty());
    s.sens = s.fin.center().x > depart.x ? 1.0f : -1.0f;
    for (const Vec2& e : eclats)
        if (eclats.empty() || std::abs(e.x - depart.x) >= std::abs(s.tresor.x - depart.x) || s.tresor.x == 0.0f) s.tresor = e;
    s.batie = true;
    return s;
}

struct Monde {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    Monde() {
        content.reload();
        res.init(nullptr, &audio);
    }
    GameWorld& charger(const LevelData& niveau) {
        WorldServices s{res, audio, content, nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Play);
        w->silent = true;
        w->load(niveau);
        return *w;
    }
};

struct Geste {
    float marche = 0.0f;  // -1, 0, 1
    bool saut = false;    // tenu
    Action appui = Action::Count;   // pressé à ce pas
    Action tenu = Action::Count;    // tenu à ce pas
};

void pas(GameWorld& w, const Geste& g, bool sautAvant) {
    PlayerInput in;
    in.move.x = g.marche;
    if (g.marche > 0.0f) in.held[static_cast<int>(Action::MoveRight)] = true;
    if (g.marche < 0.0f) in.held[static_cast<int>(Action::MoveLeft)] = true;
    if (g.saut) {
        in.held[static_cast<int>(Action::Jump)] = true;
        in.pressed[static_cast<int>(Action::Jump)] = !sautAvant;
    }
    if (g.appui != Action::Count) in.pressed[static_cast<int>(g.appui)] = in.held[static_cast<int>(g.appui)] = true;
    if (g.tenu != Action::Count) in.held[static_cast<int>(g.tenu)] = true;
    stepWorld(w, InputFrame::fromPlayerInput(in), kDt);
}

struct Issue {
    bool fin = false;     // entrée dans la zone de fin
    int eclats = 0;       // éclats ramassés
    int pasJoues = 0;
    int degats = 0;       // cœurs perdus
};

/// Joue `joueur` (ce qu'il fait à chaque pas, d'après le monde) jusqu'à la zone de fin puis jusqu'au trésor, `limite` pas au plus.
Issue jouer(GameWorld& w, const Salle& s, int limite, const std::function<Geste(GameWorld&, int)>& joueur) {
    Issue r;
    const int vie = w.player().health;
    bool sautAvant = false;
    for (int k = 0; k < limite; ++k) {
        Geste g = joueur(w, k);
        pas(w, g, sautAvant);
        sautAvant = g.saut;
        r.pasJoues = k + 1;
        if (w.player().box.intersects(s.fin)) r.fin = true;
        if (r.fin && std::abs(w.player().center().x - s.tresor.x) < 6.0f) break;
    }
    r.eclats = w.stats().shards;
    r.degats = vie - w.player().health;
    return r;
}

/// La barrière encore fermée la plus proche devant Nova (à moins de `portee` px de son bord), ou nullptr.
const Rect* devant(const GameWorld& w, const Salle& s, float portee) {
    const Rect& b = w.player().box;
    const Rect* mieux = nullptr;
    float dMieux = portee;
    for (const Rect& g : s.barrieres) {
        const float d = s.sens > 0.0f ? g.x - (b.x + b.w) : b.x - (g.x + g.w);
        if (d >= -1.0f && d < dMieux) {
            dMieux = d;
            mieux = &g;
        }
    }
    return mieux;
}
}  // namespace

namespace {
/// The Shield's lesson — three plasma curtains crossed shield up, the treasure taken; without the shield nothing is crossed.
void leconDuBouclier(const Salle& s) {
    if (!s.batie) return;
    CHECK(s.barrieres.size() == 3);
    {
        Monde m;
        GameWorld& w = m.charger(s.niveau);
        CHECK(w.player().hasPower("shield"));
        // Marcher vers le fond ; devant un rideau, s'arrêter, lever le Bouclier dès qu'il est revenu, traverser d'une traite.
        Issue r = jouer(w, s, 120 * 60, [&](GameWorld& w2, int) {
            Geste g;
            g.marche = s.sens;
            if (!w2.player().shieldActive() && devant(w2, s, 6.0f)) {
                g.marche = 0.0f;
                g.appui = Action::Shield;
            }
            return g;
        });
        std::printf("  Bouclier : fin %d, éclats %d, %d pas, dégâts %d\n", r.fin, r.eclats, r.pasJoues, r.degats);
        CHECK(r.fin);
        CHECK(r.eclats > 0);
        CHECK(r.degats == 0);
    }
    {
        Monde m;
        GameWorld& w = m.charger(s.niveau);
        Issue r = jouer(w, s, 120 * 20, [&](GameWorld&, int) {
            Geste g;
            g.marche = s.sens;  // la même marche, sans le Bouclier
            return g;
        });
        CHECK(!r.fin);
        CHECK(r.eclats == 0);
        CHECK(r.degats > 0);  // le rideau brûle qui le touche
    }
}

/// La marche de la leçon de l'Onde : avancer ; bloquée au sol, tirer (`tir`), puis sauter ; en l'air, tirer à la hauteur d'une
/// barrière en fenêtre ; un récepteur devant, tirer avant de le dépasser. `tir` = Action::Count : la même marche sans tirer.
std::function<Geste(GameWorld&, int)> marcheDeLOnde(const Salle& s, Action tir) {
    struct Etat {
        float x = -1.0f;
        int bloque = 0, saut = 0, attente = 0;
    };
    auto e = std::make_shared<Etat>();
    return [&s, tir, e](GameWorld& w, int) {
        Geste g;
        const Player& p = w.player();
        g.marche = s.sens;
        e->bloque = std::abs(p.center().x - e->x) < 0.05f ? e->bloque + 1 : 0;
        e->x = p.center().x;
        if (e->attente > 0) --e->attente;
        if (e->saut > 0) {
            --e->saut;
            g.saut = true;
        }
        bool fenetre = false;  // une barrière en hauteur, à la hauteur de Nova en l'air
        for (const Rect& b : s.barrieres) {
            const float d = s.sens > 0.0f ? b.x - p.center().x : p.center().x - (b.x + b.w);
            if (d > 0.0f && d < 80.0f && p.center().y - 2.0f > b.y + 6.0f && p.center().y - 2.0f < b.y + b.h - 6.0f) fenetre = !p.grounded();
        }
        bool recepteur = false;  // un récepteur devant, au sol : on le vise avant de le dépasser
        for (const Rect& c : s.recepteurs) {
            const float d = (c.center().x - p.center().x) * s.sens;
            if (d > 32.0f && d < 110.0f && p.grounded()) recepteur = true;
        }
        if (tir != Action::Count && e->attente == 0 && (fenetre || recepteur || (p.grounded() && e->bloque == 12))) {
            g.appui = tir;
            e->attente = 70;  // l'Onde revient en 0,55 s
        } else if (p.grounded() && e->bloque == 40) {
            e->saut = 60;  // le tir n'a pas suffi : c'est un mur, on saute
            e->bloque = 0;
        }
        return g;
    };
}

/// The Wave's lesson — a barrier on the ground, one in a window shot while jumping, a receptor that opens the door; without the
/// wave nothing opens.
void leconDeLOnde(const Salle& s) {
    if (!s.batie) return;
    CHECK(s.barrieres.size() == 2);
    {
        Monde m;
        GameWorld& w = m.charger(s.niveau);
        CHECK(w.player().hasPower("wave"));
        Issue r = jouer(w, s, 120 * 90, marcheDeLOnde(s, Action::Wave));
        std::printf("  Onde : fin %d, éclats %d, %d pas, dégâts %d\n", r.fin, r.eclats, r.pasJoues, r.degats);
        CHECK(r.fin);
        CHECK(r.eclats > 0);
        CHECK(r.degats == 0);
    }
    {
        Monde m;
        GameWorld& w = m.charger(s.niveau);
        Issue r = jouer(w, s, 120 * 30, marcheDeLOnde(s, Action::Count));
        CHECK(!r.fin);
        CHECK(r.eclats == 0);
    }
}

/// La leçon du Tir chargé jouée du socle : `charge` pas d'Attaque tenue puis relâchée (ou un appui sur `autre`), l'attente
/// du tir, puis la marche vers la zone de fin. Nova part du socle, tournée vers le fond.
Issue duSocle(const Salle& s, const std::string& pouvoir, int charge, Action autre, float recul = 0.0f) {
    LevelData l = s.niveau;
    l.startPowers = {pouvoir};
    const Json& socle = s.reperes["monter sur le socle"]["arrivee"];
    for (auto& o : l.objects)
        if (o.type == "player_start")
            o.rect = Rect{socle[0].get<float>() - 5.0f - recul * s.sens, socle[1].get<float>() - 22.0f, 10.0f, 22.0f};
    Monde m;
    GameWorld& w = m.charger(l);
    CHECK(w.player().hasPower(pouvoir));
    const int tourne = 4, tir = tourne + 30 + charge;
    return jouer(w, s, 120 * 25, [&](GameWorld&, int k) {
        Geste g;
        if (k < tourne) g.marche = s.sens;                              // se tourner vers le fond
        else if (k < tourne + 30) {}                                    // s'arrêter
        else if (k < tir && autre == Action::Count) g.tenu = Action::Attack;  // charger
        else if (k == tir && autre != Action::Count) g.appui = autre;
        else if (k > tir + 240) g.marche = s.sens;                     // le tir est arrivé : descendre, passer la porte
        return g;
    });
}

/// The Charge shot's lesson — from the pedestal the charged shot reaches the receptor at the end of the duct and the door opens;
/// a short charge or the Wave do not.
void leconDuTirCharge(const Salle& s) {
    if (!s.batie) return;
    CHECK(s.reperes.contains("monter sur le socle"));
    if (!s.reperes.contains("monter sur le socle")) return;
    Issue r = duSocle(s, "charge_shot", 120, Action::Count);  // 1 s tenue : pleine charge (0,85 s)
    std::printf("  Tir chargé : fin %d, éclats %d, %d pas, dégâts %d\n", r.fin, r.eclats, r.pasJoues, r.degats);
    CHECK(r.fin);
    CHECK(r.eclats > 0);
    CHECK(r.degats == 0);
    Issue fond = duSocle(s, "charge_shot", 120, Action::Count, 12.0f);  // du bord arrière du socle : encore à portée
    CHECK(fond.fin);
    Issue court = duSocle(s, "charge_shot", 60, Action::Count);  // 0,5 s : pas de tir
    CHECK(!court.fin);
    CHECK(court.eclats == 0);
    Issue onde = duSocle(s, "wave", 0, Action::Wave);  // l'Onde, du même endroit : trop courte
    CHECK(!onde.fin);
    CHECK(onde.eclats == 0);
}
}  // namespace

TEST_CASE("outremonde lecons: the Shield's, the Wave's and the Charge shot's lessons, built by the room type in their trial worlds — each gesture played wins the treasure, nothing opens without it") {
    const auto dossier = batirTout({{"shield", 1}, {"wave", 1}, {"charge_shot", 1}});
    leconDuBouclier(batir(dossier, "shield", 1));
    leconDeLOnde(batir(dossier, "wave", 1));
    leconDuTirCharge(batir(dossier, "charge_shot", 1));
}
