// Raid 2 « L'HORLOGER » (docs/HORLOGER.md « Les récompenses de l'Horloger »): its rewards, the counterparts of Asterion's
// (raidRewards.ts, raidWorldRewards.ts, raidHeartRewards.ts), in the same system: granted by the server only, from validated
// results (the consensus of each instance, the shared falls written once by raidHorloger.storeBossDamage), once per player,
// reward and event (raid_reward_grants), then claimed by the player (POST /raids/rewards/claim). No import here: raidRewards.ts
// reads this table when it loads.
//
//   Asterion                                   L'Horloger
//   a badge per gigaboss (present at its fall) a badge per guardian (present at its validated fall)
//   Cœur d'Asterion (badge, effect, frame, …)  l'Innommé (badge, victory effect, frame, collective clan title)
//   « Assaillant d'Asterion » (5 min)          « Rhabilleur des six mondes » (5 min)
//   « Briseur de magma » (score ≥ 1 500)       « Maître des rouages » (score ≥ 1 500)
//   « Fléau de Pyroclast » (top 3)             « Fléau des gardiens » (top 3, present at a guardian's fall)
//   « Écorce d'Asterion » (+ argentée)          « Laiton de l'Échappement » (+ argenté)
//   « Dévoreurs dévorés » (clans' top 10)      « Remonteurs de la montre » (clans' top 10)

export const HORLOGER_REWARDS = {
    // A badge per guardian of the six worlds (the achievement « communaute_<guardian> » the player may then declare).
    jardinier_badge: {
        id: "jardinier_badge",
        name: "Badge « Cisailles du Jardinier »",
        kind: "badge",
        ref: "communaute_jardinier",
        why: "Présent à la chute validée du Jardinier (votre instance était dans son arène)",
        rank: "gigaboss",
    },
    colosse_badge: {
        id: "colosse_badge",
        name: "Badge « Sablier de givre »",
        kind: "badge",
        ref: "communaute_colosse",
        why: "Présent à la chute validée du Colosse de givre (votre instance était dans son arène)",
        rank: "gigaboss",
    },
    forgeron_badge: {
        id: "forgeron_badge",
        name: "Badge « Marteau du Forgeron »",
        kind: "badge",
        ref: "communaute_forgeron",
        why: "Présent à la chute validée du Forgeron-fourneau (votre instance était dans son arène)",
        rank: "gigaboss",
    },
    pelerin_badge: {
        id: "pelerin_badge",
        name: "Badge « Auréole du Pèlerin »",
        kind: "badge",
        ref: "communaute_pelerin",
        why: "Présent à la chute validée du Pèlerin (votre instance était dans son arène)",
        rank: "gigaboss",
    },
    bibliothecaire_badge: {
        id: "bibliothecaire_badge",
        name: "Badge « Lanterne du Bibliothécaire »",
        kind: "badge",
        ref: "communaute_bibliothecaire",
        why: "Présent à la chute validée du Bibliothécaire (votre instance était dans son arène)",
        rank: "gigaboss",
    },
    sentinelle_badge: {
        id: "sentinelle_badge",
        name: "Badge « Aiguilles de la Sentinelle »",
        kind: "badge",
        ref: "communaute_sentinelle",
        why: "Présent à la chute validée de la Sentinelle (votre instance était dans son arène)",
        rank: "gigaboss",
    },
    // The raid's titles (phase 3's counterparts): participation, performance, the top of the event.
    horloger_participation: {
        id: "horloger_participation",
        name: "Titre « Rhabilleur des six mondes »",
        kind: "item",
        ref: "title_rhabilleur_six_mondes",
        why: "Participation : 5 minutes de combat validées dans le raid de l'Horloger",
        rank: "participation",
    },
    horloger_performance: {
        id: "horloger_performance",
        name: "Titre « Maître des rouages »",
        kind: "item",
        ref: "title_maitre_rouages",
        why: "Score de contribution d'au moins 1 500 dans le raid de l'Horloger (dégâts, évités, soutien, missions, objectifs, présence)",
        rank: "performance",
    },
    horloger_top: {
        id: "horloger_top",
        name: "Titre « Fléau des gardiens »",
        kind: "item",
        ref: "title_fleau_gardiens",
        why: "Parmi les 3 meilleurs scores de contribution de l'événement, présent à la chute validée d'un gardien ou de l'Innommé",
        rank: "performance",
    },
    // The world events (phase 5's counterparts): the exclusive suit, its silver version, the clans' top 10.
    horloger_laiton: {
        id: "horloger_laiton",
        name: "Combinaison « Laiton de l'Échappement »",
        kind: "item",
        ref: "suit_laiton_echappement",
        why: "Exclusive à l'événement mondial de l'Horloger : 5 minutes de combat validées pendant l'événement",
        rank: "participation",
    },
    horloger_laiton_argent: {
        id: "horloger_laiton_argent",
        name: "Combinaison « Laiton de l'Échappement argenté »",
        kind: "item",
        ref: "suit_laiton_argent",
        why: "Session de rattrapage de l'Horloger : 5 minutes de combat validées (version argentée, sans effet sur le résultat officiel)",
        rank: "participation",
    },
    horloger_clan_top10: {
        id: "horloger_clan_top10",
        name: "Titre de clan « Remonteurs de la montre »",
        kind: "item",
        ref: "title_remonteurs_montre",
        why: "Votre clan dans le top 10 du classement mondial officiel d'un événement de l'Horloger",
        rank: "performance",
    },
    // L'Innommé pushed back (the Cœur d'Asterion's counterparts).
    innomme_badge: {
        id: "innomme_badge",
        name: "Badge « La Septième Aiguille »",
        kind: "badge",
        ref: "communaute_innomme",
        why: "Présent quand l'Innommé a été repoussé (votre instance était dans son arène, sa chute validée)",
        rank: "gigaboss",
    },
    innomme_carillon: {
        id: "innomme_carillon",
        name: "Effet de victoire « Carillon des six mondes »",
        kind: "item",
        ref: "victory_carillon_horloger",
        why: "A combattu l'Innommé (1 minute validée dans la Montée et son atelier) jusqu'à ce qu'il soit repoussé",
        rank: "participation",
    },
    innomme_decor: {
        id: "innomme_decor",
        name: "Cadre de profil « Cadran des six mondes »",
        kind: "item",
        ref: "frame_cadran_horloger",
        why: "Parmi les 10 meilleurs scores de contribution de l'événement (score mixte : dégâts, évités, soutien, mécanismes, objectifs, présence), l'Innommé repoussé",
        rank: "performance",
    },
    innomme_clan: {
        id: "innomme_clan",
        name: "Titre de clan « Veilleurs de l'heure juste »",
        kind: "item",
        ref: "title_veilleurs_heure_juste",
        why: "Récompense collective : votre clan était présent quand l'Innommé a été repoussé",
        rank: "participation",
    },
} as const;

export type HorlogerRewardId = keyof typeof HORLOGER_REWARDS;

/** The badge of each guardian and of l'Innommé (their name as raid_gigaboss_fights.boss writes it: the catalog's `gigaboss`). */
export const HORLOGER_BADGES: Record<string, HorlogerRewardId> = {
    "Le Jardinier": "jardinier_badge",
    "Le Colosse de givre": "colosse_badge",
    "Le Forgeron-fourneau": "forgeron_badge",
    "Le Pèlerin": "pelerin_badge",
    "Le Bibliothécaire": "bibliothecaire_badge",
    "La Sentinelle": "sentinelle_badge",
    "L'Innommé": "innomme_badge",
};

/** The rewards of an event of the Horloger that stand for Asterion's (the same rules, the raid's own items). */
export const HORLOGER_EQUIVALENT: Record<string, HorlogerRewardId> = {
    asterion_participation: "horloger_participation",
    pyroclast_performance: "horloger_performance",
    pyroclast_top: "horloger_top",
    asterion_ecorce: "horloger_laiton",
    asterion_ecorce_argent: "horloger_laiton_argent",
    asterion_clan_top10: "horloger_clan_top10",
};

/** The title a clan of the official top 10 of an event of the Horloger wins (raid_clan_titles). */
export const HORLOGER_CLAN_TOP_TITLE = "Remonteurs de la montre";
/** The collective title of the clans present when l'Innommé was pushed back (raid_clan_titles), and its top. */
export const INNOMME_CLAN_TITLE = "Veilleurs de l'heure juste";
export const INNOMME_TOP_PLAYERS = 10;
/** 1 minute of validated fight in the final route's instance (the Montée and its workshop) gives its « Carillon ». */
export const INNOMME_PARTICIPATION_TICKS = 60 * 120;
