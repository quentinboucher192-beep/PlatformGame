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
];
/** Left out, on purpose: the walls and floors themselves, the scenery, the lights and what the player never sees. */
export const HIDDEN_TYPES = ["solid", "oneway", "decor", "light", "emitter", "camera_zone", "player_start", "trigger"];
