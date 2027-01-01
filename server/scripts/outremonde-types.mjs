// The wiki of L'Outremonde: what it does with each type of object of the world (outremonde-catalog.mjs). A type in
// neither list stops the build and fails test/wikiOutremonde.test.ts: a new mechanic is shown, or left out on purpose.

/** What a room's page shows. */
export const SHOWN_TYPES = [
    "enemy", "om_coffre", "om_objet", "om_marchand", "checkpoint", "power_unlock", "power_gate", "heart_container", "health_orb", "shard",
    "secret_area", "crevice", "wire", "combat_zone", "om_terrain", "sign", "door", "spikes", "bounce_pad", "moving_platform",
    // The mechanics of the rooms to come (tools/levelgen/outremonde_salles.py): a type without a branch of its own in
    // the catalogue is counted with the room's mechanics, under its name of data/online/object_types.
    "lever", "circuit", "receptor", "pressure_plate", "crumble_platform", "vanish_floor", "beat_platform", "cannon", "bomb", "color_key",
    "liquid", "pipe", "damage_zone", "gravity_zone", "tide",
    // 2.200.0, the 242 rooms: what the types of the catalogue lay there.
    "bud", "carry_block", "clock_hand", "cracked_wall", "current", "energy_orb", "ladder", "laser", "portal", "thorn_wall", "zipline",
    // 2.209.0, the rooms filled: the floors of bricks broken from below and the blocks that grow a vine.
    "hit_block",
    // 2.213.0, the mechanisms in series: conveyor belts on the branches and the floors.
    "conveyor",
    // 2.221.0, the secrets of the Racines: colour blocks and their switch (a passage shown for a few seconds).
    "color_block", "color_switch",
    // 2.237.0, the Mer de nuages without a floor: the black hole at the bottom of its rooms.
    "black_hole",
    // 2.239.0, the Mer de nuages enlarged: its storms (the room darkened) and the winds that hold Nova up.
    "dark_zone", "updraft",
    // 2.242.0, La Forge noyée: the crusher blocks (simulation 50).
    "crusher",
    // 2.240.0, the four regions opened: the quicksand of the Sables creux and the soft earth the Foreuse digs.
    "slow_zone", "geyser", "pendulum", "boost_pad", "bounce_slope",
    // Simulation 52, Les Cavernes de cristal: the resistant crystal (several blows) and the melting one (a mount's fire).
    "crystal_block", "crystal_melt", "crystal_regrow", "crystal_chime",
    // 2.241.0, the small trials beside the path: the carrying bubbles of the Lacs.
    "bubble",
    // 2.248.0, the Mer de nuages: the grapple points and the mini-planets of its rooms.
    "grapple_point", "mini_planet",
];
/** What a room's page counts as its mechanics: every type shown without a line of its own in outremonde-catalog.mjs. The map
 * draws those of the world of 65 rooms (spikes, bounce pads, moving platforms, doors); the others are told on the room's page. */
export const MECHANIC_TYPES = SHOWN_TYPES.filter((t) => ![
    "enemy", "om_coffre", "om_objet", "om_marchand", "checkpoint", "power_unlock", "power_gate", "heart_container", "health_orb", "shard",
    "secret_area", "crevice", "wire", "combat_zone", "om_terrain", "sign",
].includes(t));
/** The powers whose wall the map draws with the game's own picture (outremonde_art.py GATES); another one: a dashed frame. */
export const GATE_PICTURES = ["dash", "impulse", "ground_pound"];

/**
 * The pictures the world asks for (`need`: index.art of the catalogue) that the two sheets of the site lack
 * (`map`, `pages`: the exports of site/outremonde-art.js and site/outremonde-fiches-art.js). One missing stops site-i18n.mjs.
 */
export function missingPictures(need, map, pages) {
    const of = (prefix, list) => list.map((id) => prefix + "/" + id);
    const f = need.fiches;
    const lack = (art, keys) => keys.filter((k) => !Object.hasOwn(art.ART, k));
    return [
        ...need.materials.filter((m) => map.TILES[m]?.tileSize !== 16).map((m) => "tiles/" + m),
        ...lack(map, [
            ...of("tiles", need.materials), ...of("plat", need.platforms), ...of("decor", need.decor), ...of("creature", need.creatures), ...of("coffre", need.chests),
            ...of("boutique", need.shops), ...of("tablette", need.powers), ...of("objet", need.objects), ...of("mur", need.gates),
            "balise", "eclat", "orbe", "coeur", "rebond", "pics", "plateforme", "depart", "panneau",
        ]),
        ...lack(pages, [...of("creature", f.creatures), ...of("objet", f.objects), ...of("pouvoir", Object.keys(f.powers)), ...of("forme", f.forms), ...of("boutique", f.shops)]).map((k) => k + " (fiches)"),
    ];
}

/** Left out, on purpose: the walls and floors themselves, the scenery, the lights and what the player never sees. */
// The earth the Foreuse digs is a wall; the flaps, gutters and dust of the nooks only a form reaches stay secret (2.240.0).
export const HIDDEN_TYPES = ["solid", "soft_earth", "om_battant", "om_gouttiere", "om_poussiere", "oneway", "decor", "light", "emitter", "camera_zone", "player_start", "trigger"];
