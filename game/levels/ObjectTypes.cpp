#include "game/levels/ObjectTypes.h"

#include "engine/core/ArenaHeap.h"

namespace cosmic {

const char* categoryLabel(ObjCategory c) {
    switch (c) {
        case ObjCategory::Terrain: return "Terrain";
        case ObjCategory::Platforms: return "Plateformes";
        case ObjCategory::Hazards: return "Pièges & dangers";
        case ObjCategory::Gameplay: return "Gameplay";
        case ObjCategory::Interactive: return "Interactifs";
        case ObjCategory::Enemies: return "Ennemis";
        case ObjCategory::Zones: return "Zones & événements";
        case ObjCategory::Decor: return "Décors";
        case ObjCategory::Lights: return "Lumières & effets";
        case ObjCategory::Clockwork: return "Horlogerie";
    }
    return "";
}

Json ObjectTypeInfo::defaultProps() const {
    Json j = Json::object();
    for (const auto& p : props) j[p.key] = p.def;
    return j;
}

const PropDef* ObjectTypeInfo::prop(const std::string& key) const {
    for (const auto& p : props)
        if (p.key == key) return &p;
    return nullptr;
}

namespace {

PropDef pBool(const char* key, const char* label, bool def, const char* help = "") {
    PropDef p;
    p.key = key;
    p.label = label;
    p.type = PropType::Bool;
    p.def = def;
    p.help = help;
    return p;
}
PropDef pFloat(const char* key, const char* label, float def, float mn, float mx, float step, const char* help = "") {
    PropDef p;
    p.key = key;
    p.label = label;
    p.type = PropType::Float;
    p.def = def;
    p.min = mn;
    p.max = mx;
    p.step = step;
    p.help = help;
    return p;
}
PropDef pInt(const char* key, const char* label, int def, int mn, int mx, const char* help = "") {
    PropDef p;
    p.key = key;
    p.label = label;
    p.type = PropType::Int;
    p.def = def;
    p.min = static_cast<float>(mn);
    p.max = static_cast<float>(mx);
    p.help = help;
    return p;
}
PropDef pStr(const char* key, const char* label, const char* def, PropType t = PropType::String, const char* help = "") {
    PropDef p;
    p.key = key;
    p.label = label;
    p.type = t;
    p.def = def;
    p.help = help;
    return p;
}
PropDef pEnum(const char* key, const char* label, const char* def, std::vector<std::string> opts,
              std::vector<std::string> labels) {
    PropDef p;
    p.key = key;
    p.label = label;
    p.type = PropType::Enum;
    p.def = def;
    p.options = std::move(opts);
    p.optionLabels = std::move(labels);
    return p;
}

const std::vector<std::string> kMaterials = {"ruin_stone", "ancient_metal", "crystal",     "root",
                                             "basalt",     "obsidian",      "forge_metal", "glacier_ice",
                                             "snow_rock",  "frost_metal", "sanctum_stone", "nebula_rock",
                                             "conduit_iron", "hollow_sandstone", "drowned_slag", "cloud_bank",
                                             "pale_limestone", "heart_stone",
                                             "wreck_plank", "crystal_rock", "brass_cobble", "hanging_loam", "moon_regolith", "packed_dust"};
const std::vector<std::string> kMaterialLabels = {"Pierre des ruines", "Métal ancien", "Cristal",
                                                  "Racines",           "Basalte",      "Obsidienne",
                                                  "Métal de forge",    "Glace (glissante)", "Roche enneigée",
                                                  "Métal givré",       "Pierre du sanctuaire", "Roche de nébuleuse",
                                                  "Fer des Conduits",  "Grès creux",   "Briques de la Forge noyée", "Banc de nuage",
                                                  "Calcaire des Lacs", "Pierre chair",
                                                  "Planches d'épave", "Roche des cavernes", "Pavés de la Cité", "Terre suspendue", "Régolithe lunaire", "Poussière tassée"};
const std::vector<std::string> kPowers = {"dash",         "wave",        "shield",  "impulse", "teleport",
                                          "glide",        "ground_pound", "charge_shot", "grapple", "triple_jump",
                                          "time_slow",    "magnet",      "air_dash", "plasma_bomb",
                                          "boomerang",    "frost_nova",  "decoy",    "recall",
                                          "boomerang_charge"};
const std::vector<std::string> kPowerLabels = {"Dash",    "Onde énergétique", "Bouclier",   "Impulsion",
                                               "Téléportation", "Planeur",    "Frappe sismique", "Tir chargé",
                                               "Grappin", "Triple saut", "Ralenti temporel", "Aimant",
                                               "Ruée aérienne", "Bombe plasma", "Lame boomerang", "Nova de givre",
                                               "Leurre holographique", "Balise de rappel", "Boomerang chargé"};
// Obstacles that a power opens (power_gate).
const std::vector<std::string> kGatePowers = {"dash", "wave", "shield", "impulse", "teleport", "ground_pound", "time_slow"};
const std::vector<std::string> kGatePowerLabels = {"Dash (mur de cristal)",        "Onde (barrière d'énergie)",
                                                   "Bouclier (rideau de plasma)",  "Impulsion (rocher fissuré)",
                                                   "Téléportation (barrière de phase)", "Frappe sismique (sol fissuré)",
                                                   "Ralenti temporel (herse d'horloge)"};

// ------------------------------------------------------------ Horlogerie (simulation 23)
// The eighteen mechanisms of the Échappement (raid 2, docs/RAIDS.md §34): game/gameplay/entities/ClockworkEntities.h.
// Each one is drawn from its sheet (sprites/objects/clockwork/<type>.png, a row per world, tools/assetgen/characters/
// clockwork.py) and shown in the library by its icon (<type>_icon.png).
const std::vector<std::string> kClockWorldIds = {"serre", "glacier", "forge", "ruines", "archives", "cadran"};
const std::vector<std::string> kClockWorldLabels = {"Serre d'Avant", "Glacier de Demain", "Forge en Boucle",
                                                    "Ruines d'Aethra", "Archives Figées", "Cadran Central"};

void addClockwork(std::vector<ObjectTypeInfo>& v) {
    auto make = [&](const char* id, const char* name, Vec2 size, Color color, const char* world, std::vector<PropDef> props,
                    const char* help, bool resizable = true) {
        ObjectTypeInfo t;
        t.id = id;
        t.name = name;
        t.category = ObjCategory::Clockwork;
        t.defaultSize = size;
        t.resizable = resizable;
        t.editorColor = color;
        props.push_back(pEnum("world", "Monde (couleurs)", world, kClockWorldIds, kClockWorldLabels));
        t.props = std::move(props);
        t.assets = {std::string("sprites/objects/clockwork/") + id + "_icon.png", std::string("sprites/objects/clockwork/") + id + ".png"};
        t.help = help;
        v.push_back(std::move(t));
    };
    const Color brass{226, 178, 74, 255};
    make("gear", "Engrenage", {96, 96}, brass, "cadran",
         {pInt("teeth", "Nombre de dents", 12, 6, 48), pFloat("speed", "Vitesse (degrés/s, négatif = sens inverse)", 40, -360, 360, 5),
          pFloat("phase", "Angle de départ (0-1 tour)", 0, 0, 1, 0.05f),
          pStr("master", "Menée par l'engrenage (id)", "", PropType::ObjectRef, "Tourne en sens inverse de cette roue, au rapport de leurs dents"),
          pBool("active", "En marche au départ", true, "Sinon, un événement ou un remontoir la lance"),
          pBool("solid", "Moyeu solide", true, "Le centre de la roue arrête Nova")},
         "Roue dentée qui tourne : on se tient sur son sommet et elle emporte Nova dans son sens. Une roue menée par une autre "
         "tourne en sens inverse, au rapport de leurs dents.");
    make("pendulum", "Balancier", {32, 128}, brass, "cadran",
         {pFloat("amplitude", "Amplitude (degrés)", 40, 5, 80, 1), pFloat("period", "Période (s)", 3, 0.8f, 12, 0.1f),
          pFloat("phase", "Décalage (0-1)", 0, 0, 1, 0.05f), pBool("grip", "On peut s'accrocher à sa tige", true),
          pBool("active", "En marche au départ", true)},
         "Pendule : son axe est en haut du rectangle, sa longueur est la hauteur, sa masse la largeur. On se tient sur sa masse "
         "ou on s'accroche à sa tige (Haut) ; sauter au bon moment garde son élan.");
    make("escapement", "Échappement", {48, 16}, {200, 150, 70, 255}, "cadran",
         {pFloat("dx", "Pas X (px)", 0, -512, 512, 8), pFloat("dy", "Pas Y (px)", -16, -512, 512, 8), pInt("steps", "Nombre de crans", 4, 1, 64),
          pFloat("interval", "Durée d'un cran (s)", 1, 0.2f, 10, 0.1f), pFloat("move", "Durée du déplacement (s)", 0.12f, 0.02f, 2, 0.02f),
          pEnum("back", "Retour", "pingpong", {"pingpong", "rewind", "loop"},
                {"Aller-retour cran par cran", "Retour d'un trait", "Recommence au départ"}),
          pFloat("phase", "Décalage (s)", 0, 0, 60, 0.1f), pBool("solid", "Mur solide (sinon plateforme traversable)", false),
          pBool("active", "En marche au départ", true)},
         "Plateforme ou mur qui avance par crans (tic, arrêt, tac) au lieu de glisser : par exemple un escalier qui monte d'une "
         "marche par seconde.");
    make("winding_key", "Remontoir", {16, 24}, {255, 200, 90, 255}, "cadran",
         {pStr("targets", "Mécanismes remontés (ids)", "", PropType::ObjectRef, "Porte, plateforme, engrenage…"),
          pFloat("duration", "Ressort (s)", 6, 0.5f, 60, 0.5f), pFloat("ramp", "Ralentissement final (s)", 1.5f, 0, 10, 0.1f)},
         "Clé à frapper (attaque ou pouvoir qui touche) : elle remonte les mécanismes liés pendant la durée du ressort ; ils "
         "ralentissent puis s'arrêtent quand il est à plat. Une porte liée reste ouverte tant qu'il tourne.",
         false);
    make("time_field", "Champ temporel", {128, 96}, {140, 220, 255, 255}, "cadran",
         {pFloat("factor", "Vitesse du temps (x)", 0.5f, 0.2f, 3, 0.05f), pBool("active", "Actif au départ", true)},
         "Bulle où tout va plus vite ou plus lentement : Nova, ennemis, projectiles, plateformes. À la sortie, Nova garde sa "
         "vitesse ; le Ralenti temporel s'y ajoute.");
    make("flash_vine", "Liane éclair", {16, 96}, {80, 200, 110, 255}, "serre",
         {pEnum("form", "Forme", "ladder", {"ladder", "bridge"}, {"Échelle (on y grimpe)", "Pont (on y marche)"}),
          pFloat("grow", "Pousse (s)", 0.8f, 0.1f, 10, 0.1f), pFloat("hold", "Tient (s)", 1.6f, 0.1f, 30, 0.1f),
          pFloat("wither", "Fane (s)", 0.6f, 0.1f, 10, 0.1f), pFloat("rest", "Repousse après (s)", 1.2f, 0, 30, 0.1f),
          pFloat("phase", "Décalage (s)", 0, 0, 60, 0.1f)},
         "Liane qui pousse puis fane en boucle : un instant, elle forme une échelle (Haut pour grimper) ou un pont.");
    make("bud", "Bourgeon", {48, 16}, {120, 220, 130, 255}, "serre",
         {pFloat("radius", "Distance d'ouverture (px)", 64, 16, 400, 4), pFloat("stay", "Reste ouverte (s)", 2.5f, 0.3f, 30, 0.1f),
          pFloat("regrow", "Repousse (s)", 2, 0.2f, 30, 0.1f)},
         "Fleur fermée qui s'ouvre en plateforme quand Nova approche, fane après quelques secondes puis repousse.");
    make("thorn_wall", "Ronces envahissantes", {32, 128}, {90, 170, 70, 255}, "serre",
         {pFloat("dx", "Course X (px)", 640, -8000, 8000, 16), pFloat("dy", "Course Y (px)", 0, -8000, 8000, 16),
          pFloat("speed", "Vitesse (px/s)", 70, 5, 600, 5), pInt("damage", "Dégâts", 1, 1, 10),
          pBool("active", "Avance dès le départ", false, "Sinon, l'action « Activer » d'un événement la lance"),
          pBool("resetOnRespawn", "Revient au départ quand Nova réapparaît", true),
          pBool("hidden", "Caché au repos", false, "Invisible et sans danger tant qu'il n'est pas lancé ; il disparaît au bout de sa course")},
         "Mur d'épines qui avance quand un événement le lance (déclencheur, plaque…) et s'arrête au bout de sa course. Il "
         "blesse au contact.");
    make("snowflake", "Flocon porteur", {32, 16}, {200, 235, 255, 255}, "glacier",
         {pFloat("fall", "Descente (px)", 192, 16, 4000, 8), pFloat("speed", "Vitesse (px/s)", 28, 4, 300, 2),
          pFloat("respawn", "Reformation en haut (s)", 0.8f, 0, 10, 0.1f), pFloat("sway", "Balancement (px)", 6, 0, 64, 1),
          pFloat("phase", "Décalage (0-1)", 0, 0, 1, 0.05f)},
         "Gros flocon qui descend lentement : on s'y tient. En bas il fond, puis se reforme en haut.");
    make("frozen_hourglass", "Sablier gelé", {24, 32}, {170, 220, 255, 255}, "glacier",
         {pFloat("radius", "Rayon (px)", 120, 16, 800, 8), pFloat("duration", "Durée (s)", 4, 0.5f, 30, 0.5f),
          pFloat("cooldown", "Recharge (s)", 1, 0, 30, 0.5f)},
         "Frappé, il fige tout dans son rayon pendant quelques secondes : ennemis, projectiles, plateformes. Un projectile figé "
         "ne blesse plus et sert de marche ; seuls les joueurs bougent.",
         false);
    make("time_loop", "Boucle", {320, 192}, {255, 140, 60, 255}, "forge",
         {pFloat("period", "Durée d'un tour (s)", 8, 1, 120, 0.5f),
          pStr("targets", "Objets liés remis à zéro (ids)", "", PropType::ObjectRef, "En plus de ce que la zone contient"),
          pFloat("phase", "Décalage (s)", 0, 0, 120, 0.5f)},
         "Zone : toutes les N secondes, ce qu'elle contient (pièges, ennemis, plateformes, objets liés) revient à son état de "
         "départ, sauf les joueurs. Son cadran annonce le retour.");
    make("nova_echo", "Écho de Nova", {24, 24}, {120, 240, 255, 255}, "forge",
         {pStr("loop", "Boucle (id)", "", PropType::ObjectRef, "La boucle dont il rejoue les tours"),
          pBool("levers", "Actionne les leviers", true)},
         "Lié à une Boucle : à chaque tour, un fantôme rejoue les gestes du joueur pendant le tour précédent (un par joueur en "
         "coopération). Il tient les plaques et actionne les leviers ; il ne blesse pas Nova, ne meurt pas et ne compte pas "
         "pour la sortie.",
         false);
    make("pressure_plate", "Plaque de pression", {32, 8}, {255, 170, 80, 255}, "forge",
         {pStr("targets", "Cibles (ids)", "", PropType::ObjectRef, "Ouvertes tant que la plaque est enfoncée"),
          pBool("invert", "Inversée (agit quand on la quitte)", false)},
         "Enfoncée tant que Nova, un coéquipier ou un écho se tient dessus : elle ouvre ses cibles comme un levier maintenu "
         "et les referme quand on la quitte.");
    make("rewind_stone", "Pierre à rebours", {32, 16}, {170, 120, 220, 255}, "ruines",
         {pEnum("mode", "Remontée", "approach", {"approach", "cycle"}, {"À l'approche", "Sur un cycle"}),
          pFloat("drop", "Chute (px)", 96, 8, 800, 8), pFloat("rise", "Remontée (s)", 0.5f, 0.05f, 5, 0.05f),
          pFloat("stay", "Reste en place (s, 0 = toujours)", 0, 0, 60, 0.5f), pFloat("radius", "Distance d'approche (px)", 48, 8, 400, 4),
          pFloat("period", "Cycle (s)", 4, 0.5f, 60, 0.5f), pFloat("phase", "Décalage (s)", 0, 0, 60, 0.1f)},
         "L'inverse de la plateforme fragile : un bloc tombé remonte à sa place à l'approche (le pont se reconstruit sous les "
         "pieds) ou sur un cycle.");
    make("rising_rubble", "Gravats montants", {32, 192}, {190, 150, 230, 255}, "ruines",
         {pInt("count", "Pierres", 3, 1, 12), pFloat("speed", "Vitesse de montée (px/s)", 40, 5, 400, 5),
          pInt("damage", "Dégâts par-dessous", 1, 0, 10), pFloat("phase", "Décalage (0-1)", 0, 0, 1, 0.05f)},
         "Pierres qui montent en colonne comme un ascenseur : on s'y tient, elles blessent qui les heurte par-dessous et "
         "réapparaissent en bas.");
    make("suspended_second", "Seconde suspendue", {320, 192}, {200, 205, 220, 255}, "archives",
         {pFloat("frozen", "Figé (s)", 2, 0.2f, 30, 0.1f), pFloat("running", "En marche (s)", 2, 0.2f, 30, 0.1f),
          pFloat("phase", "Décalage (s)", 0, 0, 60, 0.1f)},
         "Zone et métronome qui alternent figé et en marche : pendant le figé, ennemis, projectiles et plateformes de la zone "
         "s'arrêtent et les pages suspendues deviennent des plateformes ; seuls les joueurs bougent.");
    make("suspended_page", "Page suspendue", {32, 8}, {235, 238, 245, 255}, "archives",
         {pStr("second", "Seconde suspendue (id, vide = celle qui la contient)", "", PropType::ObjectRef),
          pEnum("drift", "Au retour du temps", "fall", {"fall", "fly"}, {"Tombe", "S'envole"}),
          pFloat("distance", "Distance (px)", 160, 16, 2000, 8)},
         "Plateforme pendant le temps figé de sa seconde suspendue ; au retour du temps elle tombe ou s'envole, puis revient "
         "à sa place.");
    make("clock_hand", "Aiguille", {16, 16}, {255, 230, 160, 255}, "cadran",
         {pFloat("length", "Longueur (px)", 160, 32, 1200, 8), pFloat("back", "Queue derrière l'axe (px)", 32, 0, 600, 8),
          pFloat("speed", "Vitesse (degrés/s, négatif = sens inverse)", 20, -360, 360, 1),
          pFloat("angle", "Angle de départ (degrés, 0 = midi)", 90, 0, 360, 5), pInt("ticks", "Crans par tour (0 = continu)", 0, 0, 360),
          pFloat("maxSlope", "Pente avant de glisser (degrés)", 40, 10, 70, 1), pBool("active", "En marche au départ", true)},
         "Longue barre qui tourne autour de son axe (le centre de l'objet) : on court dessus et on y saute. Trop penchée, Nova "
         "glisse puis tombe, jamais à travers.",
         false);
    make("hour_clock", "Horloge des heures", {48, 48}, {255, 220, 130, 255}, "cadran",
         {pFloat("hour", "Durée d'une heure (s)", 2, 0.25f, 60, 0.25f), pInt("start", "Heure de départ", 12, 1, 12),
          pStr("targets", "Liés (id ou id@heures)", "", PropType::ObjectRef, "« porte@3-5 » : ses heures à elle"),
          pStr("hours", "Heures par défaut (ex. 3-5, 9)", "3-5"),
          pEnum("mode", "Aux heures choisies", "open", {"open", "active"}, {"Ouvrir (portes, passages)", "Activer (pièges, plateformes)"})},
         "Horloge visible : ses objets liés ne s'ouvrent (ou ne s'activent) qu'à certaines heures. « porte@3-5 » donne ses "
         "heures à une cible, les autres suivent les heures par défaut.");
}

std::vector<ObjectTypeInfo> build() {
    std::vector<ObjectTypeInfo> v;
    auto add = [&](ObjectTypeInfo t) { v.push_back(std::move(t)); };

    // ------------------------------------------------------------ terrain
    {
        ObjectTypeInfo t;
        t.id = "solid";
        t.name = "Bloc de terrain";
        t.category = ObjCategory::Terrain;
        t.defaultSize = {64, 32};
        t.editorColor = {90, 130, 150, 255};
        t.defaultLayer = "terrain";
        t.props = {pEnum("material", "Matériau", "ruin_stone", kMaterials, kMaterialLabels),
                   pBool("decorTop", "Végétation au sommet", true),
                   pBool("collision", "Collision", true, "Décocher pour un bloc purement décoratif"),
                   pBool("grip", "Accrochable sur les côtés", true,
                         "Décocher : Nova ne glisse plus le long de ses côtés et ne peut pas sauter dessus (elle tombe)"),
                   pBool("secret", "Mur secret", false,
                         "Se raccorde au terrain voisin, se dessine devant Nova et s'efface quand elle passe derrière "
                         "(décochez aussi « Collision » pour un passage secret)")};
        t.help = "Terrain solide auto-raccordé (tuiles 16 px).";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "oneway";
        t.name = "Plateforme traversable";
        t.category = ObjCategory::Platforms;
        t.defaultSize = {64, 16};
        t.editorColor = {150, 120, 80, 255};
        t.defaultLayer = "terrain";
        t.props = {pEnum("style", "Style", "ruin_bridge",
                         {"ruin_bridge", "tech_ledge", "root_branch", "basalt_ledge", "chain_grate", "ice_ledge",
                          "snow_bridge", "conduit_pipe", "sand_shelf", "forge_grate", "cloud_puff", "calcite_ledge", "braid_ledge",
                          "wreck_spar", "crystal_ledge", "gear_catwalk", "garden_trellis", "moon_shard", "silk_beam"},
                         {"Pont en ruine", "Corniche technologique", "Branche", "Corniche de basalte",
                          "Grille suspendue", "Corniche de glace", "Pont enneigé", "Tuyau des Conduits", "Corniche de sable",
                          "Grille de foyer", "Petit nuage", "Corniche de calcite", "Tresse tendue", "Vergue d'épave", "Corniche de cristal", "Passerelle de laiton",
                          "Poutre de treillage", "Éclat de lune", "Poutre de soie"})};
        t.assets = {"textures/tiles/platforms.json", "textures/tiles/platforms.png"};
        t.help = "On peut sauter au travers par dessous et descendre avec Bas + Saut.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "moving_platform";
        t.name = "Plateforme mobile";
        t.category = ObjCategory::Platforms;
        t.defaultSize = {48, 16};
        t.editorColor = {255, 179, 71, 255};
        t.props = {pFloat("dx", "Déplacement X", 128, -4000, 4000, 8),
                   pFloat("dy", "Déplacement Y", 0, -4000, 4000, 8),
                   pFloat("speed", "Vitesse (px/s)", 60, 5, 400, 5),
                   pFloat("wait", "Pause aux extrémités (s)", 0.6f, 0, 10, 0.1f),
                   pFloat("phase", "Décalage de départ (0-1)", 0, 0, 1, 0.05f),
                   pBool("active", "Actif au départ", true, "Peut être activé par un événement"),
                   pBool("oneway", "Traversable par dessous", false),
                   pBool("triggered", "Démarre quand on monte dessus", false),
                   pBool("orbit", "En orbite (dx, dy = rayons)", false, "Tourne autour de sa place ; Décalage = angle de départ"),
                   pStr("path", "Points suivants (x,y; x,y)", "", PropType::String,
                        "Après Déplacement X/Y, elle passe par ces points, en px depuis sa place"),
                   pBool("loop", "Circuit fermé", false, "Revient à sa place et repart sans pause, toujours dans le même sens"),
                   pBool("weighted", "Bouge sous le poids", false,
                         "Suit son déplacement tant qu'on est dessus, puis revient doucement à sa place"),
                   pFloat("back", "Vitesse du retour (px/s)", 30, 5, 400, 5),
                   pEnum("style", "Apparence", "engine", {"engine", "cloud_puff"}, {"Plateforme à moteurs", "Nuage"})};
        t.assets = {"sprites/objects/moving_platform.png", "textures/tiles/platforms.json", "textures/tiles/platforms.png"};
        add(t);
    }
    {
        // 2.64: a carrying bubble (the tutorial's stream): Nova stands on it, it carries her
        // along its route, pops at the end and comes back where it was born.
        ObjectTypeInfo t;
        t.id = "bubble";
        t.name = "Bulle porteuse";
        t.category = ObjCategory::Platforms;
        t.defaultSize = {40, 16};
        t.editorColor = {150, 220, 255, 255};
        t.props = {pFloat("dx", "Déplacement X", 192, -4000, 4000, 8),
                   pFloat("dy", "Déplacement Y", 0, -4000, 4000, 8),
                   pFloat("speed", "Vitesse (px/s)", 55, 5, 400, 5),
                   pFloat("respawn", "Retour après l'éclatement (s)", 1.2f, 0.2f, 20, 0.1f)};
        t.help = "Part quand Nova se pose dessus, la porte jusqu'au bout de sa route, puis éclate et renaît à sa place.";
        add(t);
    }
    {
        // 2.57: the altars of the Liche's crypt: the Liche floats over them and teleports from one
        // to another; one of them holds its phylactery. Their top can be stood on (as a ledge).
        ObjectTypeInfo t;
        t.id = "altar";
        t.name = "Autel de la Liche";
        t.category = ObjCategory::Platforms;
        t.defaultSize = {48, 40};
        t.editorColor = {150, 120, 210, 255};
        t.defaultLayer = "terrain";
        t.props = {};
        t.assets = {};  // drawn by the game
        t.help = "Autel de pierre des catacombes : on peut se tenir sur son dessus. Dans l'arène d'un boss qui en a besoin "
                 "(la Liche), le boss flotte au-dessus des autels et se téléporte de l'un à l'autre.";
        add(t);
    }
    {
        // 2.58: the machinery of the Titan's foundry, driven by the Titan Mécanique (its belts, its
        // presses, its valves); elsewhere only scenery.
        ObjectTypeInfo t;
        t.id = "conveyor";
        t.name = "Tapis roulant du Titan";
        t.category = ObjCategory::Platforms;
        t.defaultSize = {128, 8};
        t.editorColor = {240, 190, 40, 255};
        t.defaultLayer = "terrain";
        t.props = {pFloat("speed", "Vitesse (px/s)", 0, -400, 400, 10,
                          "Négative : vers la gauche. 0 : seulement quand le Titan le met en marche (son arène)")};
        t.assets = {};  // drawn by the game
        t.help = "Tapis roulant posé sur le sol (le haut du rectangle sur la surface). Avec une vitesse, il emporte Nova "
                 "en continu ; à 0, dans l'arène du Titan Mécanique, il tourne quand le Titan le met en marche.";
        add(t);
        ObjectTypeInfo p;
        p.id = "press";
        p.name = "Presse du Titan";
        p.category = ObjCategory::Platforms;
        p.defaultSize = {128, 32};
        p.editorColor = {150, 160, 176, 255};
        p.defaultLayer = "terrain";
        p.props = {};
        p.assets = {};
        p.help = "Bâti d'une presse hydraulique, sous la voûte. Dans l'arène du Titan Mécanique, sa tête s'abat sur la "
                 "surface située dessous quand le Titan la déclenche (des bandes jaunes et noires l'annoncent).";
        add(p);
        ObjectTypeInfo v;
        v.id = "valve_spot";
        v.name = "Vanne de pression du Titan";
        v.category = ObjCategory::Platforms;
        v.defaultSize = {32, 32};
        v.editorColor = {200, 120, 60, 255};
        v.defaultLayer = "terrain";
        v.props = {};
        v.assets = {};
        v.help = "Conduite de vapeur (le bas du rectangle sur une surface). Quand le Titan Mécanique cale, une vanne "
                 "apparaît ici : la tourner (la frapper) avant qu'il redémarre fait exploser sa chaudière.";
        add(v);
    }
    {
        ObjectTypeInfo t;
        t.id = "crumble_platform";
        t.name = "Plateforme fragile";
        t.category = ObjCategory::Platforms;
        t.defaultSize = {48, 16};
        t.editorColor = {170, 150, 110, 255};
        t.props = {pFloat("delay", "Délai avant chute (s)", 0.45f, 0.05f, 5, 0.05f),
                   pFloat("respawn", "Réapparition (s, 0 = jamais)", 3.0f, 0, 60, 0.5f),
                   pBool("onEvent", "Ne cède qu'à un événement", false, "Action « Activer » : elle s'effondre"),
                   pEnum("style", "Apparence", "ruins", {"ruins", "basalt", "ice", "star", "ember"},
                         {"Pierre des ruines", "Basalte", "Glace", "Croûte d'étoile", "Perchoir de braise"})};
        t.assets = {};  // texture per style, collected by the exporter
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "power_gate";
        t.name = "Obstacle à pouvoir";
        t.category = ObjCategory::Terrain;
        t.defaultSize = {32, 64};
        t.editorColor = {176, 76, 255, 255};
        t.props = {pEnum("power", "Pouvoir requis", "dash", kGatePowers, kGatePowerLabels),
                   pBool("respawn", "Se reforme au checkpoint", false)};
        t.assets = {"animations/breakable_wall.json", "sprites/objects/breakable_wall.png", "animations/phase_wall.json",
                    "sprites/objects/phase_wall.png", "sprites/objects/laser_beam.png",
                    "animations/cracked_floor.json", "sprites/objects/cracked_floor.png",
                    "animations/clock_portcullis.json", "sprites/objects/clock_portcullis.png"};
        t.help = "Dash : mur de cristal à briser. Téléportation : barrière de phase à traverser. "
                 "Onde / Impulsion : barrière détruite par le pouvoir (le Tir chargé dissout aussi les "
                 "barrières d'énergie). Bouclier : rideau de plasma franchissable seulement bouclier actif. "
                 "Frappe sismique : sol fissuré brisé en plongeant dessus. Ralenti temporel : herse d'horloge levée "
                 "le temps d'un ralenti lancé près d'elle (12 cases), retombée ensuite.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "bounce_pad";
        t.name = "Champignon rebond";
        t.category = ObjCategory::Platforms;
        t.defaultSize = {32, 16};
        t.resizable = false;
        t.editorColor = {224, 138, 255, 255};
        t.props = {pFloat("power", "Force du rebond", 430, 100, 1200, 10)};
        t.assets = {"animations/bounce_pad.json", "sprites/objects/bounce_pad.png"};
        add(t);
    }
    {
        // Les parcours: a bounce surface laid at an angle (game/gameplay/entities/Parcours.h).
        ObjectTypeInfo t;
        t.id = "bounce_slope";
        t.name = "Surface rebondissante";
        t.category = ObjCategory::Platforms;
        t.defaultSize = {64, 16};
        t.snap = 8.0f;
        t.editorColor = {224, 138, 255, 255};
        t.props = {pFloat("angle", "Inclinaison (°)", 0, -90, 90, 1, "0 : à plat ; positive : le bord droit plus haut ; négative : plus bas"),
                   pFloat("restitution", "Élan rendu", 0.9f, 0.3f, 1.2f, 0.05f,
                          "Part de la vitesse d'arrivée (à travers la surface) rendue au rebond : 1 = toute"),
                   pFloat("min", "Rebond minimal", 260, 60, 900, 10, "Vitesse de rebond même en arrivant lentement (px/s)"),
                   pFloat("max", "Rebond maximal", 900, 200, 1400, 10, "Plafond de la vitesse en repartant (px/s)")};
        t.assets = {"sprites/objects/parcours.json", "sprites/objects/parcours.png"};
        t.help = "Une surface inclinée aussi longue que le rectangle est large, passant par son centre. On y rebondit "
                 "des deux côtés en gardant l'élan : plus on arrive vite, plus on repart vite, dans le sens que donne "
                 "l'inclinaison. La Boule rend tout son élan ; Nova fait un rebond simple ; la Géante, lourde, moins ; "
                 "la Mini et le Ressort, plus.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "ladder";
        t.name = "Lianes grimpables";
        t.category = ObjCategory::Platforms;
        t.defaultSize = {16, 96};
        t.editorColor = {53, 181, 131, 255};
        t.help = "Zone d'escalade (Haut/Bas pour grimper).";
        add(t);
    }

    // ------------------------------------------------------------ hazards
    {
        ObjectTypeInfo t;
        t.id = "spikes";
        t.name = "Pics de cristal";
        t.category = ObjCategory::Hazards;
        t.defaultSize = {48, 16};
        t.rotatable = true;
        t.editorColor = {255, 77, 109, 255};
        t.props = {pInt("damage", "Dégâts", 1, 1, 10), pBool("instantKill", "Mort instantanée", false)};
        t.assets = {"sprites/objects/spikes.png"};
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "liquid";
        t.name = "Liquide";
        t.category = ObjCategory::Hazards;
        t.defaultSize = {128, 48};
        t.editorColor = {157, 255, 58, 255};
        t.props = {pEnum("kind", "Type", "acid", {"acid", "water", "lava", "icewater"},
                         {"Acide de l'abîme", "Eau", "Lave", "Eau glacée"}),
                   pFloat("waveHeight", "Clapotis de la surface", 1, 0, 4, 0.5f,
                          "Un léger frémissement dessiné (pixels), sans effet sur le jeu ; les vraies vagues : « Vagues : hauteur »"),
                   // Simulation 48: the waves of a pool (game/gameplay/LiquidJets.h): what hurts follows them.
                   pFloat("swell", "Vagues : hauteur (cases)", 0, 0, 8, 0.25f,
                          "Hauteur des crêtes au-dessus du niveau au repos (0 : surface calme). Les rives doivent dépasser la plus haute crête"),
                   pFloat("swellLength", "Vagues : longueur (cases)", 12, 2, 200, 1, "Distance d'une crête à la suivante"),
                   pFloat("swellFrequency", "Vagues : fréquence (par seconde)", 0.5f, 0.05f, 4, 0.05f,
                          "Crêtes qui passent en un point chaque seconde (sur place : gonflements par seconde)"),
                   pEnum("swellMotion", "Vagues : mouvement", "right", {"right", "left", "standing"},
                         {"Vers la droite", "Vers la gauche", "Sur place"}),
                   // Lot E (2.236): a bubble floating in the air, crossed from every side (game/gameplay/LiquidShape.h).
                   [] {
                       PropDef p = pEnum("forme", "Forme", "bassin", {"bassin", "bulle", "ovale", "capsule", "coussin"},
                                         {"Bassin (posé, entre ses rives)", "Bulle ronde", "Ovale", "Capsule", "Coussin arrondi"});
                       p.help = "Bassin : posé sur le sol, contenu par des rives. Les autres formes flottent dans les airs, "
                                "inscrites dans le cadre : on y entre et on en sort par tous les côtés";
                       return p;
                   }()};
        // Texture per kind, collected by the exporter (sprites/objects/liquid_<kind>.png; a bubble: liquid_bubbles.png).
        t.help = "Acide et lave sont mortels ; l'eau ralentit et permet de nager. Un bassin doit être contenu (rives "
                 "solides) ; une bulle flotte où l'on veut.";
        add(t);
    }
    {
        // Simulation 48: a geyser (game/gameplay/entities/GeyserEntity.h, LiquidJets.h).
        ObjectTypeInfo t;
        t.id = "geyser";
        t.name = "Geyser";
        t.category = ObjCategory::Hazards;
        t.defaultSize = {32, 16};
        t.resizable = false;  // its mouth: the column's size is in its props
        t.editorColor = {255, 150, 70, 255};
        t.props = {pEnum("kind", "Liquide", "water", {"water", "lava", "acid", "icewater", "sand"},
                         {"Eau", "Lave", "Acide de l'abîme", "Eau glacée", "Sable"}),
                   pFloat("columnWidth", "Largeur de la colonne (cases)", 2, 1, 16, 1),
                   pFloat("columnHeight", "Hauteur de la colonne (cases)", 8, 1, 60, 1, "Jusqu'où le jet monte au-dessus de la bouche"),
                   pFloat("period", "Période (s)", 4, 0.5f, 60, 0.1f, "Le temps d'un jet au suivant"),
                   pFloat("jetTime", "Durée du jet (s)", 1.8f, 0.2f, 60, 0.1f,
                          "De sa sortie à son retour dans la bouche (montée et retombée comprises) ; aussi longue que la période : il ne retombe jamais"),
                   pFloat("warnTime", "Alerte avant le jet (s)", 0.8f, 0, 10, 0.1f, "La bouche bouillonne avant le jet"),
                   pFloat("phase", "Décalage (s)", 0, 0, 60, 0.1f, "Avance son cycle d'autant (pour décaler plusieurs geysers)")};
        t.assets = {"animations/liquid_geysers.json"};
        t.help = "Une colonne de liquide jaillit de sa bouche (au milieu du bas du cadre), posée dans un bassin ou sur le sol. "
                 "Lave et acide sont mortels ; l'eau soulève Nova, qui peut se poser sur le haut de la colonne ; "
                 "le sable forme un pilier inoffensif sur lequel on marche, qui la porte en montant et en descendant. Il sort d'une surface plane : un sol plat sous toute sa bouche, ou un bassin sans vagues ; sinon son cadre passe au rouge dans l'éditeur.";
        add(t);
    }
    {
        // Simulation 50: a crusher block (game/gameplay/entities/CrusherEntity.h).
        ObjectTypeInfo t;
        t.id = "crusher";
        t.name = "Bloc écraseur";
        t.category = ObjCategory::Hazards;
        t.defaultSize = {64, 64};
        t.editorColor = {210, 110, 70, 255};
        t.props = {pEnum("mode", "Mouvement", "slam", {"slam", "route", "watch"},
                         {"Au rythme (repos, alerte, il frappe, il remonte)", "Trajet (aller-retour régulier)",
                          "Au guet (frappe quand Nova passe sur son chemin)"}),
                   pFloat("dx", "Course X (px)", 0, -4000, 4000, 16, "Jusqu'où il va, depuis sa place"),
                   pFloat("dy", "Course Y (px)", 128, -4000, 4000, 16, "Positif : vers le bas"),
                   pFloat("slamSpeed", "Vitesse de frappe (px/s)", 640, 16, 4000, 16, "Au bout de sa course : il accélère en frappant"),
                   pFloat("backSpeed", "Vitesse de retour (px/s)", 70, 4, 2000, 2),
                   pFloat("speed", "Vitesse du trajet (px/s)", 80, 4, 2000, 2, "Mouvement « Trajet » seulement"),
                   pFloat("rest", "Repos (s)", 1.5f, 0, 60, 0.1f, "À sa place, avant de frapper (au guet : le repos minimal)"),
                   pFloat("warn", "Alerte (s)", 0.5f, 0, 10, 0.1f, "Il tremble et rougit avant de frapper"),
                   pFloat("hold", "Tient au bout (s)", 0.6f, 0, 60, 0.1f),
                   pFloat("wait", "Attente à chaque bout (s)", 0.6f, 0, 60, 0.1f, "Mouvement « Trajet » seulement"),
                   pFloat("phase", "Décalage (s)", 0, 0, 60, 0.1f, "Avance son cycle d'autant (pour décaler plusieurs blocs)"),
                   pBool("active", "En marche au départ", true, "Sinon, l'action « Activer » d'un événement le lance"),
                   pEnum("style", "Apparence", "forge", {"forge", "basalt", "steel"}, {"Fonte de la Forge", "Basalte", "Acier"})};
        t.assets = {"sprites/objects/crusher.png"};
        t.help = "Bloc solide qui va de sa place au bout de sa course et revient. Nova peut s'y tenir ; prise entre lui et un "
                 "solide (sol, mur, plafond, autre bloc), elle est écrasée : elle perd une vie. Il marche aussi sous la lave.";
        add(t);
    }
    {
        // Simulation 52: a crystal that takes several blows (game/gameplay/entities/CrystalEntities.h).
        ObjectTypeInfo t;
        t.id = "crystal_block";
        t.name = "Cristal résistant";
        t.category = ObjCategory::Terrain;
        t.defaultSize = {32, 64};
        t.editorColor = {120, 210, 235, 255};
        t.props = {pInt("hits", "Coups pour le briser", 3, 1, 9, "Épée, Dash, charge ou morsure d'une monture, Impulsion, Frappe sismique, tir chargé")};
        t.assets = {"sprites/objects/cristaux_cavernes.png"};
        t.help = "Un cristal solide qui se fend à chaque coup et éclate au dernier, pour de bon. Deux coups d'une même "
                 "attaque ne comptent qu'une fois.";
        add(t);
    }
    {
        // Simulation 52: a crystal that only fire melts (game/gameplay/entities/CrystalEntities.h).
        ObjectTypeInfo t;
        t.id = "crystal_melt";
        t.name = "Cristal fondant";
        t.category = ObjCategory::Terrain;
        t.defaultSize = {32, 64};
        t.editorColor = {240, 160, 110, 255};
        t.props = {pInt("heat", "Tirs de feu pour le fondre", 3, 1, 9, "Le crachat d'une monture qui crache du feu (la Scorielle, la Wyverne)")};
        t.assets = {"sprites/objects/cristaux_cavernes.png"};
        t.help = "Un cristal solide qu'aucun coup n'entame : seul le feu d'une monture le fait fondre, pour de bon.";
        add(t);
    }
    {
        // Simulation 55: a crystal that grows back (game/gameplay/entities/CrystalEntities.h).
        ObjectTypeInfo t;
        t.id = "crystal_regrow";
        t.name = "Cristal repoussant";
        t.category = ObjCategory::Terrain;
        t.defaultSize = {32, 64};
        t.editorColor = {120, 235, 190, 255};
        t.props = {pFloat("regrow", "Repousse après (s)", 4, 1, 20, 0.5f, "Il clignote sa dernière seconde ; jamais sur quelqu'un")};
        t.assets = {"sprites/objects/cristaux_cavernes.png"};
        t.help = "Un cristal solide qu'un seul coup brise, mais qui repousse peu après : il faut passer avant.";
        add(t);
    }
    {
        // Simulation 55: the chiming crystals struck in order (game/gameplay/entities/CrystalEntities.h).
        ObjectTypeInfo t;
        t.id = "crystal_chime";
        t.name = "Cristal chantant";
        t.category = ObjCategory::Interactive;
        t.defaultSize = {24, 40};
        t.editorColor = {170, 160, 250, 255};
        t.props = {pStr("group", "Groupe", "a", PropType::String, "Les cristaux d'un même groupe se frappent ensemble"),
                   pInt("order", "Rang (encoches)", 1, 1, 9, "Frappés dans l'ordre 1, 2, 3… ; un coup hors de son tour les éteint tous"),
                   pStr("targets", "Cibles (ids)", "", PropType::ObjectRef, "Ouvertes pour de bon quand tout le groupe chante")};
        t.assets = {"sprites/objects/cristaux_cavernes.png"};
        t.help = "Un cristal suspendu, qu'on traverse, qui sonne quand on le frappe (épée, Dash, Onde, boomerang…). Frappés "
                 "dans l'ordre de leurs encoches, les cristaux de son groupe ouvrent leurs cibles.";
        add(t);
    }
    {
        // Simulation 50: the lava suit lying in a level (game/gameplay/entities/LavaSuitEntity.h, game/player/LavaSuit.h).
        ObjectTypeInfo t;
        t.id = "lava_suit";
        t.name = "Combinaison de lave";
        t.category = ObjCategory::Gameplay;
        t.defaultSize = {24, 24};
        t.resizable = false;
        t.editorColor = {255, 150, 70, 255};
        t.assets = {"animations/outremonde_objets.json", "ui/outremonde_objets.png"};
        t.help = "Touchée, Nova la porte jusqu'à la fin du niveau : elle nage sous la lave comme sous l'eau, le temps de sa "
                 "réserve (8 s, qui se remplit hors de la lave). Les jets des geysers de lave restent mortels.";
        add(t);
    }
    {
        // La Mer de nuages (simulation 47, BlackHoleEntity): the black hole under a room without ground.
        ObjectTypeInfo t;
        t.id = "black_hole";
        t.name = "Trou noir";
        t.category = ObjCategory::Hazards;
        t.defaultSize = {320, 32};
        t.editorColor = {150, 90, 255, 255};
        t.defaultLayer = "gameplay";
        t.assets = {"sprites/objects/black_hole.png"};
        t.props = {pFloat("pull", "Attraction (cases)", 4, 0, 40, 1,
                          "Hauteur au-dessus de la bande où Nova est attirée vers le bas, assez doucement pour qu'un saut, le "
                          "Dash ou l'Hélicoptère l'en sortent"),
                   pInt("damage", "Cœurs perdus", 1, 0, 20)};
        t.help = "Une bande au bas d'une salle sans sol : qui la touche est avalé, perd ses cœurs et réapparaît sur le dernier "
                 "appui sûr de la salle. Les créatures, les tirs et les caisses qui y tombent disparaissent.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "damage_zone";
        t.name = "Zone de dégâts";
        t.category = ObjCategory::Hazards;
        t.defaultSize = {64, 64};
        t.editorColor = {255, 60, 60, 255};
        t.defaultLayer = "gameplay";
        t.props = {pInt("damage", "Dégâts", 1, 1, 10), pFloat("interval", "Intervalle (s)", 0.8f, 0.1f, 10, 0.1f),
                   pBool("visible", "Visible (brume toxique)", true),
                   pBool("shieldProtects", "Le bouclier protège", true),
                   pBool("active", "Active au départ", true, "Sinon, un événement l'active"),
                   pEnum("style", "Apparence", "toxic", {"toxic", "plasma", "abyss", "embers", "souls", "rising", "snow"},
                         {"Brume toxique", "Plasma d'étoile", "Eaux abyssales", "Braises sous la cendre", "Âmes de l'ossuaire",
                          "Lave montante (tour)"}),
                   pBool("bounce", "Projette vers le haut", false),
                   // 2.171: a tower's rising lava (style « rising », docs/LEVEL_FORMAT.md « Lave montante »).
                   pStr("speeds", "Lave montante : vitesses", "0:1", PropType::String,
                        "Hauteur atteinte (cases au-dessus du bas de la zone) : vitesse (cases par seconde), séparées par des "
                        "virgules. Ex. 0:1.1,40:1.3"),
                   pFloat("margin", "Lave montante : marge (cases)", 10, 0, 40, 1,
                          "À la réapparition, la lave revient où le checkpoint l'a vue, jamais plus près du joueur que cette marge"),
                   pFloat("grace", "Lave montante : pause (s)", 2, 0, 10, 0.5f, "Le temps où elle reste figée après une réapparition"),
                   pFloat("level", "Lave montante : niveau de départ", 0, 0, 1, 0.05f, "Part de la zone déjà sous la lave au départ"),
                   pFloat("maxGap", "Lave montante : retard maximal (cases)", 0, 0, 200, 1,
                          "Plus loin que ces cases sous le joueur, la lave rattrape son retard (0 : jamais)"),
                   pFloat("catchUp", "Lave montante : vitesse de rattrapage", 8, 1, 40, 0.5f, "Cases par seconde quand elle rattrape son retard"),
                   // 2.176: the horizontal death wall (the same lava, running sideways).
                   pEnum("dir", "Lave montante : sens", "up", {"up", "right", "left"}, {"Vers le haut", "Vers la droite", "Vers la gauche"})};
        t.help = "Lave montante : elle monte du bas de la zone et s'arrête en haut ; la toucher est mortel. Placez une zone "
                 "désactivée au départ et allumez-la par un événement (un déclencheur).";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "slow_zone";
        t.name = "Zone de ralentissement";
        t.category = ObjCategory::Hazards;
        t.defaultSize = {96, 64};
        t.editorColor = {120, 120, 255, 255};
        t.props = {pFloat("factor", "Facteur de vitesse", 0.5f, 0.1f, 1.0f, 0.05f),
                   pBool("visible", "Visible (nuage)", true),
                   pEnum("style", "Nuage", "spores", {"spores", "frost", "ash"},
                         {"Spores (Sylvanox)", "Brume glacée (Glacior)", "Cendres (Pyralis)"})};
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "updraft";
        t.name = "Courant ascendant";
        t.category = ObjCategory::Zones;
        t.defaultSize = {48, 192};
        t.editorColor = {143, 255, 240, 255};
        t.props = {pFloat("strength", "Vitesse de montée", 230.0f, 40.0f, 600.0f, 10.0f),
                   pBool("vent", "Grille au sol", true, "Dessine une bouche d'aération en bas de la zone")};
        t.assets = {"animations/updraft_vent.json", "sprites/objects/updraft_vent.png"};
        t.help = "Soulève le joueur qui plane (Planeur) et ralentit sa chute sinon.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "laser";
        t.name = "Laser ancien";
        t.category = ObjCategory::Hazards;
        t.defaultSize = {160, 16};
        t.rotatable = true;
        t.editorColor = {255, 77, 109, 255};
        t.props = {pFloat("onTime", "Durée active (s)", 1.5f, 0.1f, 20, 0.1f),
                   pFloat("offTime", "Durée inactive (s)", 1.5f, 0, 20, 0.1f),
                   pFloat("warnTime", "Avertissement (s)", 0.6f, 0, 5, 0.1f),
                   pFloat("phase", "Décalage (s)", 0, 0, 20, 0.1f), pInt("damage", "Dégâts", 1, 1, 10),
                   pBool("active", "Actif au départ", true)};
        t.assets = {"animations/laser_emitter.json", "sprites/objects/laser_emitter.png",
                    "sprites/objects/laser_beam.png"};
        add(t);
    }

    // ----------------------------------------------------------- gameplay
    {
        ObjectTypeInfo t;
        t.id = "player_start";
        t.name = "Départ du joueur";
        t.category = ObjCategory::Gameplay;
        t.defaultSize = {10, 22};
        t.resizable = false;
        t.unique = true;
        t.editorColor = {57, 240, 216, 255};
        t.props = {pBool("faceLeft", "Regarde à gauche", false)};
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "checkpoint";
        t.name = "Point de sauvegarde";
        t.category = ObjCategory::Gameplay;
        t.defaultSize = {24, 48};
        t.resizable = false;
        t.editorColor = {57, 240, 216, 255};
        t.props = {pStr("label", "Nom (affiché)", "")};
        t.assets = {"animations/checkpoint.json", "sprites/objects/checkpoint.png"};
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "exit";
        t.name = "Portail de sortie";
        t.category = ObjCategory::Gameplay;
        t.defaultSize = {40, 64};
        t.resizable = false;
        t.unique = true;
        t.editorColor = {255, 217, 138, 255};
        t.props = {pBool("locked", "Verrouillé (ouvert par événement)", false)};
        t.assets = {"animations/exit_portal.json", "sprites/objects/exit_portal.png"};
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "shard";
        t.name = "Éclat d'énergie";
        t.category = ObjCategory::Gameplay;
        t.defaultSize = {12, 12};
        t.resizable = false;
        t.snap = 8;
        t.editorColor = {143, 255, 240, 255};
        t.props = {pInt("value", "Points", 50, 0, 10000)};
        t.assets = {"animations/shard.json", "sprites/objects/shard.png"};
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "relic";
        t.name = "Relique secrète";
        t.category = ObjCategory::Gameplay;
        t.defaultSize = {16, 16};
        t.resizable = false;
        t.snap = 8;
        t.editorColor = {255, 217, 138, 255};
        t.props = {pInt("value", "Points", 1000, 0, 100000), pStr("name", "Nom", "Relique ancienne")};
        t.assets = {"animations/relic.json", "sprites/objects/relic.png", "animations/star_relic.json", "sprites/objects/star_relic.png"};
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "health_orb";
        t.name = "Orbe de vie";
        t.category = ObjCategory::Gameplay;
        t.defaultSize = {12, 12};
        t.resizable = false;
        t.snap = 8;
        t.editorColor = {255, 77, 109, 255};
        t.props = {pInt("amount", "Soin", 2, 1, 10), pBool("hidden", "Cachée jusqu'à un événement", false, "Action « Faire apparaître »")};
        t.assets = {"animations/health_orb.json", "sprites/objects/health_orb.png"};
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "energy_orb";
        t.name = "Orbe d'énergie";
        t.category = ObjCategory::Gameplay;
        t.defaultSize = {12, 12};
        t.resizable = false;
        t.snap = 8;
        t.editorColor = {57, 240, 216, 255};
        t.props = {pFloat("amount", "Énergie", 40, 1, 100, 1)};
        t.assets = {"animations/energy_orb.json", "sprites/objects/energy_orb.png"};
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "power_unlock";
        t.name = "Tablette de pouvoir";
        t.category = ObjCategory::Gameplay;
        t.defaultSize = {24, 24};
        t.resizable = false;
        t.snap = 8;
        t.editorColor = {176, 76, 255, 255};
        t.props = {pEnum("power", "Pouvoir", "dash", kPowers, kPowerLabels),
                   pStr("message", "Message", "", PropType::Text)};
        t.assets = {"animations/power_unlock.json", "sprites/objects/power_unlock.png"};
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "heart_container";
        t.name = "Cœur de cristal";
        t.category = ObjCategory::Gameplay;
        t.defaultSize = {16, 16};
        t.resizable = false;
        t.snap = 8;
        t.editorColor = {255, 120, 150, 255};
        t.props = {pInt("hearts", "Cœurs maximum en plus", 1, 1, 5)};
        t.assets = {"animations/heart_container.json", "sprites/objects/heart_container.png"};
        t.help = "Augmente la vie maximale pour le reste du niveau et soigne entièrement.";
        add(t);
    }

    // -------------------------------------------------------- interactive
    {
        ObjectTypeInfo t;
        t.id = "grapple_point";
        t.name = "Point d'ancrage";
        t.category = ObjCategory::Interactive;
        t.defaultSize = {24, 24};
        t.resizable = false;
        t.snap = 8;
        t.editorColor = {57, 240, 216, 255};
        t.assets = {"animations/grapple_point.json", "sprites/objects/grapple_point.png"};
        t.help = "Avec le Grappin, Interagir à portée (environ 170 px) propulse le joueur jusqu'ici.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "door";
        t.name = "Porte d'énergie";
        t.category = ObjCategory::Interactive;
        t.defaultSize = {16, 64};
        t.rotatable = true;
        t.editorColor = {255, 179, 71, 255};
        t.props = {pBool("open", "Ouverte au départ", false)};
        t.assets = {"animations/door.json", "sprites/objects/door.png"};
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "lever";
        t.name = "Levier";
        t.category = ObjCategory::Interactive;
        t.defaultSize = {16, 16};
        t.resizable = false;
        t.editorColor = {255, 179, 71, 255};
        t.props = {pStr("targets", "Cibles (ids)", "", PropType::ObjectRef, "Objets basculés (porte, plateforme, laser...)"),
                   pBool("oneShot", "Usage unique", true),
                   // 2.176: the doors on a timer.
                   pFloat("duration", "Chrono (s)", 0, 0, 120, 0.5f,
                          "0 : un levier ordinaire. Sinon il ouvre ses cibles pendant ce temps (compte à rebours au-dessus), "
                          "puis les referme ; on peut le tirer à nouveau ensuite")};
        t.assets = {"animations/lever.json", "sprites/objects/lever.png"};
        t.help = "Lier des cibles : leur id dans « Cibles ». Avec un chrono, la porte se referme quand le temps est écoulé.";
        add(t);
    }
    // 2.176, the mechanics of the editor (docs/LEVEL_FORMAT.md « Mécaniques 2.176 »).
    {
        ObjectTypeInfo t;
        t.id = "color_block";
        t.name = "Bloc de couleur";
        t.category = ObjCategory::Platforms;
        t.defaultSize = {64, 16};
        t.editorColor = {255, 84, 104, 255};
        t.props = {pEnum("color", "Couleur", "red", {"red", "blue", "green"}, {"Rouge (solide au départ)", "Bleu", "Vert (passage)"}),
                   pStr("group", "Groupe", "", PropType::String, "Vide : tout le niveau ; sinon seuls l'interrupteur et les blocs du même groupe")};
        t.help = "Une seule couleur est solide à la fois : un interrupteur de couleur les inverse toutes. Placez des blocs "
                 "rouges et bleus, puis un interrupteur. Un bloc vert est un passage : là tant qu'un levier (à minuterie : "
                 "quelques secondes), une plaque ou un événement l'ouvre.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "color_switch";
        t.name = "Interrupteur de couleur";
        t.category = ObjCategory::Interactive;
        t.defaultSize = {16, 16};
        t.resizable = false;
        t.editorColor = {80, 150, 255, 255};
        t.props = {pStr("group", "Groupe", "", PropType::String, "Vide : tout le niveau ; sinon seuls les blocs du même groupe")};
        t.help = "Nova le touche : les blocs rouges et bleus du niveau (ou de son groupe) s'inversent. Une mort les remet comme au départ.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "beat_platform";
        t.name = "Plateforme au rythme";
        t.category = ObjCategory::Platforms;
        t.defaultSize = {48, 16};
        t.editorColor = {255, 200, 90, 255};
        t.props = {pFloat("period", "Cycle (s)", 3, 0.4f, 20, 0.1f, "Durée d'un cycle complet"),
                   pFloat("on", "Présente (s)", 1.5f, 0.1f, 20, 0.1f, "Combien de temps elle reste solide à chaque cycle"),
                   pFloat("offset", "Décalage (s)", 0, 0, 20, 0.1f, "Décale le cycle : des plateformes en escalier se suivent"),
                   pFloat("warn", "Clignote avant (s)", 0.6f, 0, 5, 0.1f, "Elle clignote ce temps avant de disparaître")};
        t.help = "Apparaît et disparaît au rythme, avec un tic. Décalez-les (0, 0.5, 1…) pour un chemin qui avance.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "boost_pad";
        t.name = "Accélérateur";
        t.category = ObjCategory::Platforms;
        t.defaultSize = {48, 8};
        t.editorColor = {57, 240, 216, 255};
        t.props = {pEnum("dir", "Sens", "right", {"right", "left"}, {"Vers la droite", "Vers la gauche"}),
                   pFloat("speed", "Vitesse", 520, 200, 1200, 10, "Vitesse donnée à Nova (sa course normale : environ 200)"),
                   pFloat("angle", "Élévation (°)", 0, -90, 90, 5,
                          "0 : posé sur le sol comme un tapis ; sinon un turbo orienté (90 : vers le haut), au sol comme en l'air")};
        t.help = "Le haut du rectangle sur le sol (comme un tapis roulant) : Nova y est lancée dans son sens et garde l'élan "
                 "en sautant (sauts longs). Avec une élévation, c'est un turbo : quiconque le traverse, au sol ou en l'air, "
                 "est propulsé dans cette direction (la Boule garde tout l'élan, la Géante, lourde, moins).";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "push_block";
        t.name = "Bloc à pousser";
        t.category = ObjCategory::Platforms;
        t.defaultSize = {48, 48};
        t.editorColor = {150, 104, 62, 255};
        t.props = {pFloat("speed", "Vitesse de poussée", 110, 30, 300, 10, "Plus lente que la course de Nova (environ 200)")};
        t.help = "Nova le pousse en marchant contre lui au sol ; il tombe, porte qui monte dessus, sert de marche ou de "
                 "poids. Une mort le remet à sa place.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "melt_ice";
        t.name = "Glace qui fond";
        t.category = ObjCategory::Platforms;
        t.defaultSize = {64, 16};
        t.editorColor = {150, 215, 245, 255};
        t.props = {pFloat("melt", "Fond en (s)", 1.2f, 0.2f, 10, 0.1f, "Temps passé dessus avant qu'elle ne fonde"),
                   pFloat("refreeze", "Regèle après (s)", 3, 0.2f, 30, 0.1f, "Temps avant qu'elle ne revienne")};
        t.help = "Fond peu à peu sous les pieds de Nova et se reforme quand elle la quitte : ne restez pas dessus.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "vanish_floor";
        t.name = "Sol qui s'efface";
        t.category = ObjCategory::Platforms;
        t.defaultSize = {128, 16};
        t.editorColor = {180, 120, 255, 255};
        t.props = {pFloat("delay", "Disparaît après (s)", 0.3f, 0, 5, 0.1f, "Après que Nova a quitté la case"),
                   pFloat("respawn", "Revient après (s)", 0, 0, 60, 0.5f, "0 : seulement quand Nova meurt")};
        t.help = "Chaque case où Nova a marché s'efface derrière elle : impossible de revenir en arrière.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "current";
        t.name = "Courant";
        t.category = ObjCategory::Zones;
        t.defaultSize = {256, 128};
        t.editorColor = {150, 220, 255, 255};
        // 2.241 (simulation 54): the whirlpools (cw, ccw: round its middle, « pull » towards it) and the jets (« on », « off »).
        t.props = {pEnum("dir", "Sens", "right", {"right", "left", "up", "down", "cw", "ccw"},
                         {"Vers la droite", "Vers la gauche", "Vers le haut", "Vers le bas", "Tourbillon (sens horaire)",
                          "Tourbillon (sens inverse)"}),
                   pFloat("speed", "Force (px/s)", 120, 10, 600, 10, "Ajoutée au mouvement de Nova : on peut lutter contre"),
                   pFloat("pull", "Tourbillon : aspiration", 0.35f, 0, 1, 0.05f, "0 : il fait tourner ; 1 : il tire droit vers son centre"),
                   pFloat("on", "Jet : durée du jet (s)", 0, 0, 20, 0.1f, "0 : le courant ne s'arrête jamais"),
                   pFloat("off", "Jet : pause (s)", 0, 0, 20, 0.1f, "Entre deux jets"),
                   pFloat("warn", "Jet : bulles avant le jet (s)", 0.6f, 0, 5, 0.1f, "Des bulles l'annoncent"),
                   pFloat("phase", "Jet : décalage (part du cycle)", 0, 0, 1, 0.05f, "Pour décaler plusieurs jets"),
                   pBool("active", "Actif", true)};
        // 2.241: its textures (tools/assetgen/environment/whirlpools.py, current_flow.py).
        t.assets = {"animations/whirlpool.json", "animations/current_flow.json"};
        t.help = "Vent ou courant d'eau : emporte Nova dans son sens tant qu'elle est dedans, et aussi les créatures, les caisses et "
                 "les montures (chacune selon sa part). Un tourbillon tourne autour de son centre ; un jet souffle par à-coups. "
                 "Actions : Activer, Désactiver, Basculer.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "color_key";
        t.name = "Clé de couleur";
        t.category = ObjCategory::Gameplay;
        t.defaultSize = {24, 24};
        t.editorColor = {255, 214, 70, 255};
        t.props = {pEnum("color", "Couleur", "red", {"red", "blue", "green", "yellow"}, {"Rouge", "Bleu", "Vert", "Jaune"})};
        t.help = "Nova la ramasse en la touchant ; elle ouvre la porte à clé de la même couleur.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "key_door";
        t.name = "Porte à clé";
        t.category = ObjCategory::Interactive;
        t.defaultSize = {16, 64};
        t.editorColor = {255, 214, 70, 255};
        t.props = {pEnum("color", "Couleur", "red", {"red", "blue", "green", "yellow"}, {"Rouge", "Bleu", "Vert", "Jaune"})};
        t.help = "S'ouvre pour de bon quand Nova la touche avec une clé de sa couleur.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "portal";
        t.name = "Portail";
        t.category = ObjCategory::Interactive;
        t.defaultSize = {32, 48};
        t.editorColor = {190, 110, 255, 255};
        t.props = {pStr("link", "Portail relié (id)", "", PropType::ObjectRef, "L'id de l'autre portail ; reliez-les dans les deux sens"),
                   pEnum("color", "Couleur", "violet", {"violet", "orange", "cyan"}, {"Violet", "Orange", "Cyan"})};
        t.help = "Nova y entre et ressort par le portail relié, avec son élan. Posez-en deux : le second se relie tout seul au premier.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "cannon";
        t.name = "Canon";
        t.category = ObjCategory::Interactive;
        t.defaultSize = {32, 32};
        t.editorColor = {255, 170, 70, 255};
        t.props = {pEnum("dir", "Tire vers", "up", {"up", "up_right", "up_left", "right", "left"},
                         {"Le haut", "Le haut à droite", "Le haut à gauche", "La droite", "La gauche"}),
                   pFloat("speed", "Vitesse du tir (px/s)", 700, 200, 1400, 50),
                   pFloat("range", "Portée (px)", 240, 32, 1200, 16, "Distance parcourue tout droit avant de retomber"),
                   pFloat("delay", "Attente avant le tir (s)", 0.35f, 0, 2, 0.05f)};
        t.help = "Nova y entre, il la garde un instant puis la tire tout droit dans sa direction.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "zipline";
        t.name = "Tyrolienne";
        t.category = ObjCategory::Interactive;
        t.defaultSize = {256, 64};
        t.editorColor = {170, 180, 210, 255};
        t.props = {pEnum("dir", "Descend vers", "right", {"right", "left"}, {"La droite", "La gauche"}),
                   pFloat("speed", "Vitesse (px/s)", 260, 60, 800, 10)};
        t.help = "Câble d'un coin de la boîte à l'autre : attrapé en l'air, Nova glisse jusqu'au bout ; un saut la fait lâcher.";
        add(t);
    }
    {
        ObjectTypeInfo t;  // 2.186
        t.id = "pipe";
        t.name = "Tuyau";
        t.category = ObjCategory::Interactive;
        t.defaultSize = {32, 48};
        t.snap = 16.0f;
        t.editorColor = {120, 200, 130, 255};
        t.props = {pStr("link", "Tuyau relié (id)", "", PropType::ObjectRef, "Le tuyau par où Nova ressort ; vide : une sortie seulement"),
                   pEnum("dir", "Ouverture", "up", {"up", "down"}, {"En haut", "En bas (plafond : sortie seulement)"})};
        t.help = "Solide. Debout sur son ouverture, Bas fait entrer Nova : elle ressort par le tuyau relié. Posez-en deux : le second se relie tout seul au premier.";
        add(t);
    }
    {
        ObjectTypeInfo t;  // 2.186
        t.id = "hit_block";
        t.name = "Bloc à frapper";
        t.category = ObjCategory::Interactive;
        t.defaultSize = {16, 16};
        t.snap = 16.0f;
        t.editorColor = {255, 190, 90, 255};
        t.props = {pEnum("contents", "Contenu", "brick", {"brick", "shards", "heart", "health", "vine"},
                         {"Brique (elle casse)", "Fragments", "Cœur de cristal", "Soin", "Liane"}),
                   pInt("count", "Nombre", 1, 1, 30, "Fragments : un par coup. Liane : sa hauteur en cases de 16 px"),
                   pBool("invisible", "Invisible", false, "Invisible et traversable tant qu'une tête ne l'a pas frappé par-dessous")};
        t.help = "Solide. Un saut par-dessous (la tête) ou une frappe sismique par-dessus le frappe : une brique casse, un bloc donne son contenu puis reste vide.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "tide";
        t.name = "Marée pilotée";
        t.category = ObjCategory::Interactive;
        t.defaultSize = {32, 32};
        t.editorColor = {90, 170, 255, 255};
        t.props = {pStr("liquid", "Liquide piloté (id)", "", PropType::ObjectRef, "Le liquide dont elle monte et descend la surface"),
                   pFloat("rise", "Montée (px)", 96, 8, 1600, 8, "De combien la surface monte quand on l'ouvre (le fond ne bouge pas)"),
                   pFloat("speed", "Vitesse (px/s)", 40, 5, 400, 5),
                   pBool("up", "Haute au départ", false)};
        t.help = "Ciblée par un levier, une plaque ou un récepteur : ouvrir fait monter le liquide relié, fermer le fait redescendre.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "balance";
        t.name = "Balance";
        t.category = ObjCategory::Platforms;
        t.defaultSize = {256, 112};
        t.editorColor = {200, 160, 110, 255};
        t.props = {pFloat("pan", "Largeur d'un plateau (px)", 64, 16, 256, 8),
                   pFloat("speed", "Vitesse (px/s)", 80, 10, 400, 10)};
        t.help = "Deux plateaux aux bouts de la boîte : le côté le plus chargé (joueurs, caisses) descend et soulève l'autre.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "cracked_wall";
        t.name = "Mur fissuré";
        t.category = ObjCategory::Terrain;
        t.defaultSize = {32, 96};
        t.editorColor = {150, 140, 160, 255};
        t.help = "Un mur que seule l'explosion d'une bombe brise, pour de bon.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "bomb";
        t.name = "Bombe";
        t.category = ObjCategory::Hazards;
        t.defaultSize = {24, 24};
        t.editorColor = {255, 110, 70, 255};
        t.props = {pFloat("fuse", "Mèche (s)", 2, 0.2f, 10, 0.1f, "Temps entre le contact et l'explosion"),
                   pFloat("radius", "Rayon (px)", 64, 16, 320, 8),
                   pInt("damage", "Dégâts", 1, 0, 5),
                   pFloat("respawn", "Revient après (s)", 4, 0.5f, 60, 0.5f)};
        t.help = "Touchée, sa mèche brûle puis elle explose : elle blesse les joueurs trop près et brise les murs fissurés.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "dark_zone";
        t.name = "Zone d'obscurité";
        t.category = ObjCategory::Zones;
        t.defaultSize = {512, 256};
        t.editorColor = {120, 100, 200, 255};
        t.props = {pFloat("darkness", "Obscurité", 0.85f, 0.1f, 1, 0.05f, "1 : seules les lumières restent")};
        t.help = "Dedans, le monde s'assombrit : seules la lumière de Nova, les lampes et ce qui brille éclairent.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "gravity_zone";
        t.name = "Zone de gravité inversée";
        t.category = ObjCategory::Zones;
        t.defaultSize = {384, 256};
        t.editorColor = {190, 140, 255, 255};
        t.props = {pBool("active", "Active", true)};
        t.help = "Dedans, Nova tombe vers le haut : le plafond devient son sol. Un levier, une plaque ou un récepteur "
                 "l'allume ou l'éteint (open, close, toggle).";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "mini_planet";
        t.name = "Mini-planète";
        t.category = ObjCategory::Platforms;
        t.defaultSize = {320, 320};
        t.editorColor = {150, 200, 255, 255};
        t.props = {pFloat("core", "Rayon de la planète (px)", 64, 8, 400, 4, "Son champ d'attraction est le cercle de la zone"),
                   pFloat("spin", "Rotation (°/s)", 6, -90, 90, 1, "Affichage seulement")};
        t.help = "Dans le cercle de la zone, Nova est attirée vers la planète et en fait le tour ; un saut assez fort "
                 "la ramène à la gravité du niveau. Laissez son champ libre de murs.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "circuit";
        t.name = "Circuit logique";
        t.category = ObjCategory::Interactive;
        t.defaultSize = {64, 24};
        t.editorColor = {120, 255, 170, 255};
        t.props = {pInt("need", "Entrées nécessaires", 2, 1, 16, "1 : une seule suffit (OU) ; autant que d'entrées : toutes (ET)"),
                   pStr("targets", "Cibles (ids)", "", PropType::ObjectRef, "Ce qu'il ouvre quand assez d'entrées sont actives"),
                   pBool("invert", "Inversé", false, "Ferme ses cibles au lieu de les ouvrir")};
        t.help = "Leviers, plaques et récepteurs le ciblent : dès qu'assez d'entre eux sont actifs, il ouvre ses cibles, et les referme quand ils retombent.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "carry_block";
        t.name = "Caisse à porter";
        t.category = ObjCategory::Interactive;
        t.defaultSize = {32, 32};
        t.editorColor = {196, 150, 92, 255};
        t.props = {pFloat("throw", "Lancer (px/s)", 320, 60, 800, 10),
                   pBool("float", "Flottable", true, "Flotte dans l'eau, le haut hors de l'eau (2.230) ; la lave et l'acide la font couler")};
        t.help = "Interagir la soulève au-dessus de la tête de Nova, Interagir encore la lance devant elle (Bas + Interagir : la pose devant elle) ; posée, on peut monter dessus.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "receptor";
        t.name = "Récepteur d'énergie";
        t.category = ObjCategory::Interactive;
        t.defaultSize = {16, 32};
        t.resizable = false;
        t.rotatable = true;
        t.editorColor = {57, 240, 216, 255};
        t.props = {pStr("targets", "Cibles (ids)", "", PropType::ObjectRef, "Activé par l'onde énergétique"),
                   pFloat("duration", "Durée d'activation (s, 0 = permanent)", 0, 0, 60, 0.5f)};
        t.assets = {"animations/receptor.json", "sprites/objects/receptor.png"};
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "sign";
        t.name = "Tablette ancienne";
        t.category = ObjCategory::Interactive;
        t.defaultSize = {24, 24};
        t.resizable = false;
        t.editorColor = {200, 200, 255, 255};
        t.props = {pStr("text", "Texte", "Les anciens veillent.", PropType::Text),
                   pBool("auto", "Affichage automatique à proximité", true)};
        t.assets = {"animations/sign.json", "sprites/objects/sign.png"};
        add(t);
    }

    // ------------------------------------------------------------ enemies
    {
        ObjectTypeInfo t;
        t.id = "enemy";
        t.name = "Ennemi";
        t.category = ObjCategory::Enemies;
        t.defaultSize = {16, 16};
        t.resizable = false;
        t.editorColor = {255, 77, 109, 255};
        t.props = {pStr("enemy", "Type d'ennemi", "glowmite", PropType::EnemyRef),
                   pBool("faceLeft", "Regarde à gauche", false),
                   pFloat("patrol", "Distance de patrouille", 96, 0, 2000, 8),
                   pBool("dormant", "En attente (apparaît par événement)", false),
                   pBool("boss", "Boss du niveau", false),
                   // 2.109: « Jumeaux liés » (the same group links two entities) and « Totem » (the enemy that shields it)
                   pStr("linkGroup", "Groupe de jumeaux liés", "", PropType::String, "Deux entités « jumeaux liés » du même groupe sont liées"),
                   pStr("totem", "Son totem (id)", "", PropType::ObjectRef, "L'ennemi placé qui le protège tant qu'il tient"),
                   // 2.210 (simulation 36): L'Outremonde, further from the Seuil (tools/levelgen)
                   pFloat("force", "Force", 1, 1, 4, 0.25f, "PV, coups et vif × la force ; il attaque plus souvent"),
                   // 2.218 (simulation 38)
                   pBool("armor", "Carapace", false, "Aucun coup ne le blesse tant qu'un levier à minuterie qui le vise n'est pas tiré")};
        add(t);
    }

    // -------------------------------------------------------------- zones
    {
        ObjectTypeInfo t;
        t.id = "trigger";
        t.name = "Déclencheur";
        t.category = ObjCategory::Zones;
        t.defaultSize = {64, 96};
        t.editorColor = {120, 255, 120, 255};
        t.props = {pBool("once", "Une seule fois", true)};
        t.help = "Zone invisible : utilisez l'éditeur d'événements pour définir ce qu'elle déclenche.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "combat_zone";
        t.name = "Arène de combat";
        t.category = ObjCategory::Zones;
        t.defaultSize = {320, 160};
        t.editorColor = {255, 120, 60, 255};
        t.props = {pStr("doors", "Portes verrouillées (ids)", "", PropType::ObjectRef),
                   pStr("waves", "Vagues (ids ennemis par vague, ';' sépare les vagues)", "", PropType::Text),
                   pBool("lockCamera", "Bloquer la caméra sur l'arène", true),
                   pBool("announce", "Annoncer le combat (titres)", true),
                   pBool("bossKeepsDamage", "Le boss garde ses blessures si le joueur meurt", true),
                   pStr("music", "Musique pendant le combat", "", PropType::SoundRef),
                   pStr("skullColor", "Aspect : couleur de la tête de mort (vide = couleur de la planète)", "", PropType::Color),
                   pFloat("viewAbove", "Caméra du boss : voûte visible au-dessus (px)", 0, 0, 640, 8)};
        t.help = "Embuscade : en entrant, les portes se ferment et les vagues arrivent ; elles se rouvrent une fois "
                 "l'arène nettoyée. La barre de progression la montre par une tête de mort, de la couleur choisie dans Aspect.";
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "camera_zone";
        t.name = "Zone de caméra";
        t.category = ObjCategory::Zones;
        t.defaultSize = {480, 270};
        t.editorColor = {255, 255, 120, 255};
        t.props = {pEnum("mode", "Mode", "clamp", {"clamp", "lock"}, {"Limiter à la zone", "Caméra fixe"}),
                   pFloat("zoom", "Zoom (0 = inchangé)", 0, 0, 2, 0.05f)};
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "secret_area";
        t.name = "Zone secrète";
        t.category = ObjCategory::Zones;
        t.defaultSize = {128, 96};
        t.editorColor = {255, 217, 138, 255};
        t.props = {pStr("message", "Message à la découverte", "Passage secret découvert !")};
        t.help = "Rend transparents les décors avant au-dessus de la zone et compte comme secret trouvé.";
        add(t);
    }

    // -------------------------------------------------------------- decor
    {
        ObjectTypeInfo t;
        t.id = "decor";
        t.name = "Décor";
        t.category = ObjCategory::Decor;
        t.defaultSize = {32, 48};
        t.resizable = true;
        t.rotatable = true;
        t.freeRotation = true;
        t.snap = 4;
        t.editorColor = {120, 200, 160, 255};
        t.defaultLayer = "bg_decor";
        t.props = {pStr("sprite", "Sprite", "mushroom_tall", PropType::DecorRef),
                   pFloat("alpha", "Opacité", 1, 0, 1, 0.05f), pStr("tint", "Teinte", "#ffffff", PropType::Color),
                   pFloat("animSpeed", "Vitesse d'animation", 1, 0, 4, 0.1f),
                   pBool("glow", "Lueur", true), pFloat("sway", "Balancement", 0, 0, 10, 0.5f)};
        // Atlas resolved per sprite by the exporter (one atlas per planet).
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "light";
        t.name = "Lumière";
        t.category = ObjCategory::Lights;
        t.defaultSize = {16, 16};
        t.resizable = false;
        t.snap = 4;
        t.editorColor = {255, 255, 200, 255};
        t.props = {pStr("color", "Couleur", "#39f0d8", PropType::Color), pFloat("radius", "Rayon", 80, 8, 600, 4),
                   pFloat("flicker", "Scintillement", 0.1f, 0, 1, 0.05f),
                   pBool("bloom", "Halo visible", true)};
        add(t);
    }
    {
        ObjectTypeInfo t;
        t.id = "emitter";
        t.name = "Émetteur de particules";
        t.category = ObjCategory::Lights;
        t.defaultSize = {64, 32};
        t.editorColor = {200, 255, 255, 255};
        t.props = {pStr("effect", "Effet", "fireflies", PropType::EffectRef),
                   pFloat("rate", "Émissions / s", 2, 0.1f, 60, 0.1f)};
        add(t);
    }
    addClockwork(v);
    return v;
}

std::vector<PaletteEntry> buildPalette() {
    std::vector<PaletteEntry> p;
    auto add = [&](const char* label, const char* type, Json props = Json::object(), Vec2 size = {}) {
        p.push_back({label, type, std::move(props), size});
    };
    add("Pierre des ruines", "solid", {{"material", "ruin_stone"}});
    add("Mur secret (traversable)", "solid", {{"material", "ruin_stone"}, {"collision", false}, {"secret", true}});
    add("Métal ancien", "solid", {{"material", "ancient_metal"}});
    add("Roche de cristal", "solid", {{"material", "crystal"}});
    add("Racines géantes", "solid", {{"material", "root"}});
    add("Mur de cristal (Dash)", "power_gate", {{"power", "dash"}});
    add("Barrière de phase (Téléport.)", "power_gate", {{"power", "teleport"}}, {16, 64});
    add("Barrière d'énergie (Onde)", "power_gate", {{"power", "wave"}}, {16, 64});
    add("Rocher fissuré (Impulsion)", "power_gate", {{"power", "impulse"}}, {64, 32});
    add("Rideau de plasma (Bouclier)", "power_gate", {{"power", "shield"}}, {16, 80});
    add("Sol fissuré (Frappe sismique)", "power_gate", {{"power", "ground_pound"}}, {64, 16});
    add("Herse d'horloge (Ralenti temporel)", "power_gate", {{"power", "time_slow"}}, {32, 64});
    add("Basalte", "solid", {{"material", "basalt"}});
    add("Obsidienne", "solid", {{"material", "obsidian"}});
    add("Métal de forge", "solid", {{"material", "forge_metal"}});
    add("Glace (glissante)", "solid", {{"material", "glacier_ice"}});
    add("Roche enneigée", "solid", {{"material", "snow_rock"}});
    add("Métal givré", "solid", {{"material", "frost_metal"}});
    add("Fer des Conduits", "solid", {{"material", "conduit_iron"}});
    add("Grès creux", "solid", {{"material", "hollow_sandstone"}});
    add("Briques de la Forge noyée", "solid", {{"material", "drowned_slag"}});
    add("Pont en ruine", "oneway", {{"style", "ruin_bridge"}});
    add("Corniche technologique", "oneway", {{"style", "tech_ledge"}});
    add("Branche", "oneway", {{"style", "root_branch"}});
    add("Corniche de basalte", "oneway", {{"style", "basalt_ledge"}});
    add("Grille suspendue", "oneway", {{"style", "chain_grate"}});
    add("Corniche de glace", "oneway", {{"style", "ice_ledge"}});
    add("Pont enneigé", "oneway", {{"style", "snow_bridge"}});
    add("Tuyau des Conduits", "oneway", {{"style", "conduit_pipe"}});
    add("Corniche de sable", "oneway", {{"style", "sand_shelf"}});
    add("Grille de foyer", "oneway", {{"style", "forge_grate"}});
    add("Banc de nuage", "solid", {{"material", "cloud_bank"}});
    add("Petit nuage", "oneway", {{"style", "cloud_puff"}});
    add("Calcaire des Lacs", "solid", {{"material", "pale_limestone"}});
    add("Corniche de calcite", "oneway", {{"style", "calcite_ledge"}});
    add("Pierre chair", "solid", {{"material", "heart_stone"}});
    add("Tresse tendue", "oneway", {{"style", "braid_ledge"}});
    add("Planches d'épave", "solid", {{"material", "wreck_plank"}});
    add("Vergue d'épave", "oneway", {{"style", "wreck_spar"}});
    add("Pavés de la Cité", "solid", {{"material", "brass_cobble"}});
    add("Passerelle de laiton", "oneway", {{"style", "gear_catwalk"}});
    add("Terre suspendue", "solid", {{"material", "hanging_loam"}});
    add("Poutre de treillage", "oneway", {{"style", "garden_trellis"}});
    add("Régolithe lunaire", "solid", {{"material", "moon_regolith"}});
    add("Éclat de lune", "oneway", {{"style", "moon_shard"}});
    add("Nuage qui s'enfonce", "moving_platform",
        {{"dx", 0}, {"dy", 96}, {"speed", 45}, {"back", 25}, {"weighted", true}, {"oneway", true}, {"style", "cloud_puff"}}, {64, 16});
    add("Nuage qui monte", "moving_platform",
        {{"dx", 0}, {"dy", -128}, {"speed", 55}, {"back", 25}, {"weighted", true}, {"oneway", true}, {"style", "cloud_puff"}}, {64, 16});
    add("Poussière tassée", "solid", {{"material", "packed_dust"}});
    add("Poutre de soie", "oneway", {{"style", "silk_beam"}});
    add("Plateforme mobile", "moving_platform");
    add("Bulle porteuse", "bubble");
    add("Plateforme fragile", "crumble_platform");
    add("Champignon rebond", "bounce_pad");
    add("Surface rebondissante", "bounce_slope");
    add("Tremplin incliné", "bounce_slope", {{"angle", 30}}, {64, 16});
    add("Lianes grimpables", "ladder");
    add("Pics de cristal", "spikes");
    add("Acide de l'abîme", "liquid", {{"kind", "acid"}});
    add("Eau", "liquid", {{"kind", "water"}});
    add("Lave", "liquid", {{"kind", "lava"}});
    add("Eau glacée", "liquid", {{"kind", "icewater"}});
    // Simulation 48: the geysers and the waves (LiquidJets.h).
    add("Geyser d'eau", "geyser", {{"kind", "water"}});
    add("Geyser de lave", "geyser", {{"kind", "lava"}});
    add("Geyser d'acide", "geyser", {{"kind", "acid"}});
    add("Pilier de sable", "geyser", {{"kind", "sand"}, {"columnWidth", 3.0}, {"columnHeight", 6.0}, {"period", 5.0}, {"jetTime", 3.0}});
    // Simulation 50: the crusher blocks (CrusherEntity.h).
    add("Bloc écraseur", "crusher");
    add("Pilon au guet", "crusher", {{"mode", "watch"}, {"dy", 160}, {"rest", 1.0}}, {64, 48});
    add("Mur écraseur", "crusher", {{"mode", "route"}, {"dx", 192}, {"dy", 0}, {"speed", 60}, {"style", "basalt"}}, {48, 96});
    // 2.242 (La Forge noyée): a chain to swing on is the Balancier, its rod gripped (Up), in the Forge's colours.
    add("Chaîne-balançoire", "pendulum", {{"grip", true}, {"world", "forge"}, {"amplitude", 50}, {"period", 3.2}}, {16, 160});
    add("Combinaison de lave", "lava_suit");
    add("Lave à vagues", "liquid", {{"kind", "lava"}, {"swell", 2.0}, {"swellLength", 16.0}, {"swellFrequency", 0.4}}, {256, 96});
    add("Zone de dégâts", "damage_zone");
    add("Trou noir", "black_hole", Json::object(), {320, 32});
    add("Lave montante", "damage_zone", {{"style", "rising"}, {"active", false}, {"speeds", "0:1.1"}}, {640, 1600});
    add("Porte à chrono (levier)", "lever", {{"duration", 8}, {"oneShot", false}});
    add("Bloc rouge", "color_block", {{"color", "red"}});
    add("Bloc bleu", "color_block", {{"color", "blue"}});
    add("Bloc passage (vert)", "color_block", {{"color", "green"}});
    add("Interrupteur de couleur", "color_switch");
    add("Plateforme au rythme", "beat_platform");
    add("Accélérateur", "boost_pad");
    add("Turbo orienté", "boost_pad", {{"angle", 45}}, {32, 32});
    add("Bloc à pousser", "push_block");
    add("Glace qui fond", "melt_ice");
    add("Sol qui s'efface", "vanish_floor");
    add("Courant", "current");
    add("Courant fort", "current", {{"speed", 260}});
    add("Tourbillon", "current", {{"dir", "cw"}, {"speed", 160}, {"pull", 0.35}});
    add("Tourbillon aspirant", "current", {{"dir", "ccw"}, {"speed", 180}, {"pull", 0.8}});
    add("Jet d'eau", "current", {{"dir", "up"}, {"speed", 320}, {"on", 1.2}, {"off", 1.8}, {"warn", 0.6}});
    add("Clé rouge", "color_key", {{"color", "red"}});
    add("Porte à clé rouge", "key_door", {{"color", "red"}});
    add("Portail", "portal");
    add("Canon", "cannon");
    add("Tyrolienne", "zipline");
    add("Tuyau", "pipe");
    add("Tuyau au plafond", "pipe", {{"dir", "down"}});
    add("Brique", "hit_block");
    add("Bloc à fragments", "hit_block", {{"contents", "shards"}, {"count", 5}});
    add("Bloc à cœur", "hit_block", {{"contents", "heart"}});
    add("Bloc invisible à liane", "hit_block", {{"contents", "vine"}, {"count", 6}, {"invisible", true}});
    add("Bloc à liane", "hit_block", {{"contents", "vine"}, {"count", 4}});
    add("Marée pilotée", "tide");
    add("Balance", "balance");
    add("Mur fissuré", "cracked_wall");
    add("Cristal résistant", "crystal_block");
    add("Gros cristal (5 coups)", "crystal_block", {{"hits", 5}}, {48, 96});
    add("Cristal fondant", "crystal_melt");
    add("Cristal repoussant", "crystal_regrow");
    add("Cristal chantant", "crystal_chime");
    add("Bombe", "bomb");
    add("Zone d'obscurité", "dark_zone");
    add("Circuit logique", "circuit");
    add("Caisse à porter", "carry_block");
    add("Zone de gravité inversée", "gravity_zone");
    add("Mini-planète", "mini_planet");
    add("Tapis roulant", "conveyor", {{"speed", 90}}, {128, 8});
    add("Mur de lave", "damage_zone", {{"style", "rising"}, {"dir", "right"}, {"active", false}, {"speeds", "0:3"}, {"maxGap", 30}}, {3200, 480});
    add("Zone de ralentissement", "slow_zone");
    add("Laser ancien", "laser");
    for (const char* t : {"player_start", "checkpoint", "exit", "shard", "relic", "health_orb", "energy_orb"}) add("", t);
    add("Tablette : Dash", "power_unlock", {{"power", "dash"}});
    add("Tablette : Onde", "power_unlock", {{"power", "wave"}});
    add("Tablette : Bouclier", "power_unlock", {{"power", "shield"}});
    add("Tablette : Impulsion", "power_unlock", {{"power", "impulse"}});
    add("Tablette : Téléportation", "power_unlock", {{"power", "teleport"}});
    add("Tablette : Planeur", "power_unlock", {{"power", "glide"}});
    add("Tablette : Frappe sismique", "power_unlock", {{"power", "ground_pound"}});
    add("Tablette : Tir chargé", "power_unlock", {{"power", "charge_shot"}});
    add("Tablette : Grappin", "power_unlock", {{"power", "grapple"}});
    add("Tablette : Triple saut", "power_unlock", {{"power", "triple_jump"}});
    add("Tablette : Ralenti temporel", "power_unlock", {{"power", "time_slow"}});
    add("Tablette : Aimant", "power_unlock", {{"power", "magnet"}});
    add("Tablette : Ruée aérienne", "power_unlock", {{"power", "air_dash"}});
    add("Tablette : Bombe plasma", "power_unlock", {{"power", "plasma_bomb"}});
    add("Tablette : Lame boomerang", "power_unlock", {{"power", "boomerang"}});
    add("Tablette : Nova de givre", "power_unlock", {{"power", "frost_nova"}});
    add("Tablette : Leurre holographique", "power_unlock", {{"power", "decoy"}});
    add("Tablette : Balise de rappel", "power_unlock", {{"power", "recall"}});
    add("Tablette : Boomerang chargé", "power_unlock", {{"power", "boomerang_charge"}});
    add("", "heart_container");
    add("", "grapple_point");
    add("", "updraft");
    for (const char* t : {"door", "lever", "receptor", "sign", "trigger", "combat_zone", "camera_zone", "secret_area",
                          "light", "emitter"})
        add("", t);
    // Horlogerie (simulation 23): the mechanisms of the Échappement, in the order of docs/RAIDS.md §34.
    for (const char* t : {"gear", "pendulum", "escapement", "winding_key", "time_field", "flash_vine", "bud", "thorn_wall", "snowflake",
                          "frozen_hourglass", "time_loop", "nova_echo", "pressure_plate", "rewind_stone", "rising_rubble",
                          "suspended_second", "suspended_page", "clock_hand", "hour_clock"})
        add("", t);
    add("Pont de lianes éclair", "flash_vine", {{"form", "bridge"}}, {96, 16});
    add("Mur à crans", "escapement", {{"solid", true}, {"dx", 16}, {"dy", 0}}, {16, 64});
    add("Champ temporel rapide", "time_field", {{"factor", 2.0}});
    return p;
}

}  // namespace

namespace ObjectTypes {

const std::vector<ObjectTypeInfo>& all() {
    heap::ArenaOutside normalHeap;  // a global table: never in a savestate's arena (engine/core/ArenaHeap.h)
    static const std::vector<ObjectTypeInfo> types = build();
    return types;
}

const ObjectTypeInfo* find(const std::string& id) {
    for (const auto& t : all())
        if (t.id == id) return &t;
    return nullptr;
}

const std::vector<PaletteEntry>& palette() {
    heap::ArenaOutside normalHeap;  // (as all())
    static const std::vector<PaletteEntry> p = [] {
        auto v = buildPalette();
        for (auto& e : v)
            if (e.label.empty())
                if (const auto* t = find(e.type)) e.label = t->name;
        return v;
    }();
    return p;
}

}  // namespace ObjectTypes

}  // namespace cosmic
