// The wiki of L'Outremonde: what it does with each type of object of the world (outremonde-catalog.mjs). A type in
// neither list stops the build and fails test/wikiOutremonde.test.ts: a new mechanic is shown, or left out on purpose.

/** What a room's page shows. */
export const SHOWN_TYPES = [
    "enemy", "om_coffre", "om_objet", "om_marchand", "checkpoint", "power_unlock", "power_gate", "heart_container", "health_orb", "shard",
    "secret_area", "crevice", "wire", "combat_zone", "om_terrain", "sign", "door", "spikes", "bounce_pad", "moving_platform",
];
/** Left out, on purpose: the walls and floors themselves, the scenery, the lights and what the player never sees. */
export const HIDDEN_TYPES = ["solid", "oneway", "decor", "light", "emitter", "camera_zone", "player_start"];
