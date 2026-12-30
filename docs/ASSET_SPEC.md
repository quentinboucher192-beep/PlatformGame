[← Retour à l'accueil (README)](../README.md)

# Cosmic Platformer — Asset Specification

This document is the contract between the asset generators (`tools/assetgen/`) and the
engine code. Every path below is relative to `assets/`. The engine loads exactly these
files; changing a name, frame size or frame count requires updating the matching JSON.

To have an image AI redraw an asset in this style, see the prompt guide [IA_IMAGES.md](IA_IMAGES.md)
(French, prompts in English).

All art is **pixel art**, drawn at 1x (one texel = one world pixel). The world camera shows
480x270 world pixels at zoom 1 and is scaled to the window with the `PIXELART` scale mode.
Tiles are 16x16. All sprites face **right**; the engine mirrors them horizontally. Since 2.151, a
texture replaced from the management site may be 2 or 4 times larger (§ 22, « Haute résolution »).

## 1. Art direction — planet Sylvanox

Sylvanox is an alien world at perpetual dusk: ancient technological ruins overgrown by
bioluminescent vegetation, floating islands and broken bridges suspended above a glowing
toxic abyss. Mood: mysterious, calm, beautiful but dangerous.

Shared palette (stick to it; small variations allowed for shading ramps):

| Role | Colours |
|---|---|
| Outline / deepest shadow | `#0b0f1e` |
| Night sky / far background | `#0b0f1e` `#121a33` `#1a2747` `#22365a` `#2e4a73` |
| Ruin stone | `#1d2b3a` `#2a3e4f` `#3b5466` `#577286` `#7d97a8` |
| Vegetation / moss | `#0f3b3a` `#135c50` `#1f8a6a` `#35b583` |
| Bioluminescent cyan (main glow) | `#1fb8b0` `#39f0d8` `#8ffff0` `#e6fffb` |
| Bioluminescent violet (secondary glow) | `#6a2bb8` `#b04cff` `#e08aff` |
| Ancient-tech amber lights | `#c8741f` `#ffb347` `#ffd98a` |
| Toxic abyss (acid) | `#2f7a1a` `#4fbf26` `#9dff3a` `#e4ffb0` |
| Danger / enemy accents | `#a3123a` `#ff4d6d` `#ff8a3d` |
| Hero suit | `#e8eef5` `#c3d0de` `#9fb3c8` `#6c819a` |
| Hero visor | `#39f0d8` `#8ffff0` |
| Hero scarf (complementary, makes Nova pop) | `#b8421e` `#ff7a45` `#ffb08a` |

Rules: 1px dark outline (`#0b0f1e` or a darker shade of the local colour) around characters,
enemies and props; light comes from the top-left; glowing parts use the bright tones and no
outline on their lit side. Enemies must read as hostile (red/pink/amber accents, eyes).

## 2. Animation JSON schema (`animations/<name>.json`)

Every animated sheet has a companion JSON:

```json
{
  "texture": "sprites/player/nova.png",
  "frameWidth": 32,
  "frameHeight": 32,
  "pivot": [16, 32],
  "clips": {
    "idle":   { "row": 0, "count": 6, "fps": 8, "loop": true },
    "attack": { "row": 9, "count": 5, "durations": [0.04, 0.05, 0.07, 0.08, 0.10],
                "loop": false, "next": "idle",
                "events": [ { "frame": 2, "name": "hit" } ] }
  }
}
```

* One clip per row, frames left to right starting at column `start` (default 0).
* `pivot` = pixel in the frame placed at the entity anchor = **bottom-centre of the
  collision box** (for every entity, flying ones included).
* `durations` (seconds per frame) overrides `fps`.
* Event names consumed by the engine: `footstep`, `hit`, `fire`, `impact`, `sfx:<sound>`.

## 3. Player — Nova (`sprites/player/nova.png`, `animations/nova.json`)

Frames 32x32, pivot `[16, 32]`. Collision box is 10x22, so the visible body is about
12-14 px wide and 22-24 px tall, centred horizontally, feet on the bottom row.
Design: small explorer in an ivory space suit, round helmet with glowing cyan visor,
orange scarf that trails and reacts to motion, small backpack with a cyan energy core.

| row | clip | frames | notes |
|---|---|---|---|
| 0 | idle | 6 | breathing, scarf sway, loop |
| 1 | walk | 8 | loop, `footstep` on 2 contact frames |
| 2 | run | 8 | leaning forward, scarf streaming, loop, `footstep` on contacts |
| 3 | jump | 3 | takeoff → rising, hold last |
| 4 | double_jump | 6 | forward flip / spin, then hold |
| 5 | fall | 3 | loop, scarf up |
| 6 | land | 3 | squash, `next: idle` |
| 7 | slide | 3 | low ground slide (body ~12 px tall), hold last |
| 8 | wall_slide | 2 | back against wall, hand on wall (wall is on the RIGHT side of the frame), loop |
| 9 | climb | 4 | seen from behind climbing vines, loop |
| 10 | attack | 5 | energy-blade slash forward, `hit` on frame 2 |
| 11 | air_attack | 4 | airborne slash, `hit` on frame 1 |
| 12 | cast | 4 | arm thrust forward for powers, `fire` on frame 1 |
| 13 | dash | 4 | stretched horizontal pose, loop |
| 14 | hurt | 3 | recoil |
| 15 | death | 10 | collapse then dissolve into cyan particles (last frames mostly empty) |
| 16 | respawn | 10 | materialise from cyan light (reverse of dissolve) |
| 17 | victory | 10 | jump/fist pump, hold last |
| 18 | interact | 4 | reach forward (press a switch) |

## 4. Enemies (`sprites/enemies/<id>.png`, `animations/<id>.json`)

All face right. Pivot = bottom-centre of the listed collision box.

| id | frame | collision box | description | clips (frames) |
|---|---|---|---|---|
| `glowmite` | 24x16 | 14x10 | small bioluminescent beetle, glowing cyan back with red eyes | idle 4, walk 6, telegraph 3, attack 4 (bite, `hit` f2), hurt 2, death 6 |
| `sentinel` | 32x32 | 16x14 | hovering ancient drone, stone+metal shell, single red-amber eye, small thrusters | idle 6, move 6, telegraph 6 (eye charging, brighter each frame), attack 3 (`fire` f0), hurt 2, death 8 |
| `sporeflower` | 32x32 | 16x20 | carnivorous plant turret rooted in ground, violet bulb that inflates | idle 6, telegraph 5 (inflate), attack 4 (spit, `fire` f1), hurt 2, death 7 |
| `stalker` | 32x24 | 18x12 | fast lean four-legged predator, dark with cyan stripes and magenta eyes | idle 4, run 6, telegraph 4 (crouch), attack 4 (lunge), recover 3, hurt 2, death 7 |
| `golem` | 48x48 | 26x34 | heavy ruin golem: stone body with amber core, big arms, can raise a stone shield arm | idle 4, walk 6, defend 3 (hold last), telegraph 5 (raise arms), attack 5 (slam, `impact` f3), hurt 2, death 9 |
| `wisp` | 24x24 | 12x12 | arcane will-o'-wisp: violet flame with a mask-like face | idle 6, move 6, telegraph 5, attack 4 (`fire` f2), teleport_out 5, teleport_in 5, summon 6, hurt 2, death 7 |
| `thornwarden` | 96x96 | 44x60 | MINI-BOSS "Thornwarden, ancient guardian": giant ruin-knight overgrown with thorny vines, glowing cyan core in chest that turns red when enraged, huge arm | idle 6, walk 8, telegraph_slam 6, slam 6 (`impact` f3), telegraph_charge 4, charge 6 (loop), telegraph_barrage 6, barrage 4 (`fire` f1), summon 6, roar 8, telegraph_laser 6, laser 4 (loop), hurt 2, death 14 |

## 5. Projectiles (`sprites/projectiles/projectiles.png`, `animations/projectiles.json`)

Frames 16x16, pivot `[8, 8]` (projectiles are centred). Each row is a looping clip:
`player_wave` (crescent of cyan energy, 4), `drone_bolt` (red-amber bolt, 4),
`spore` (violet spore ball, 4), `wisp_orb` (violet orb, 4), `boss_thorn` (thorn spike, 4),
`boss_orb` (big red-cyan orb, 4).

## 6. Objects (`sprites/objects/<name>.png` + `animations/<name>.json`)

Pivot = bottom-centre unless noted.

| name | frame | clips |
|---|---|---|
| `checkpoint` | 24x48 | inactive 1, activate 8 (`next: active`), active 6 loop — ancient beacon pylon whose crystal lights cyan |
| `exit_portal` | 64x64 | idle 8 loop, active 8 loop (brighter, swirling) — ancient ring gate |
| `shard` | 12x12 | spin 8 loop — cyan energy shard collectible (pivot centre `[6,6]`) |
| `relic` | 16x16 | idle 8 loop — golden ancient relic (secret collectible) (pivot centre) |
| `health_orb` | 12x12 | idle 6 loop — pink-red heart orb (pivot centre) |
| `energy_orb` | 12x12 | idle 6 loop — cyan energy orb (pivot centre) |
| `power_unlock` | 32x32 | rows `dash`, `wave`, `shield`, `impulse`, `teleport`, each 8 frames loop: floating ancient tablet/orb with the power symbol (pivot centre `[16,16]`) |
| `door` | 16x64 | closed 1, opening 6 (`next: open`), open 1, closing 6 (`next: closed`) — vertical energy barrier between two stone posts |
| `lever` | 16x16 | off 1, switching 4 (`next: on`), on 1 |
| `receptor` | 16x32 | off 1, on 6 loop — energy receptor activated by the energy wave |
| `bounce_pad` | 32x16 | idle 1, bounce 5 (`next: idle`) — mushroom/organic spring pad |
| `breakable_wall` | 32x64 | intact 1, cracked 1 — crystal wall broken by dash (pivot bottom-centre) |
| `phase_wall` | 16x64 | idle 6 loop — shimmering translucent energy wall passable by teleport |
| `sign` | 24x24 | idle 1 — ancient stone tablet with glowing glyph |
| `laser_emitter` | 16x16 | off 1, charging 4, on 4 loop |

Static/3-slice sprites (no JSON needed):

* `sprites/objects/moving_platform.png` 48x32: row 0 = left cap / middle / right cap (16x16 each) normal, row 1 = same with lights on. Floating ancient tech platform with amber lights and a glow under it.
* `sprites/objects/crumble_platform.png` 48x48: three rows (intact, cracked, very cracked), 3-slice each (16 px cap, 16 px repeatable middle, 16 px cap). Mossy fragile stone.
* `sprites/objects/spikes.png` 32x16: two 16x16 variants of upward-pointing crystal thorns/spikes (tileable horizontally).
* `sprites/objects/laser_beam.png` 64x8: 4 frames of 16x8 beam segment, horizontally tileable, red-pink core.
* Liquids, each a 128x32 image: row 0 = 8 frames of a 16x16 animated surface (wave crest
  at the top, horizontally tileable), row 1 = 8 frames of a 16x16 body tile (tileable in
  both directions).
  * `sprites/objects/liquid_acid.png` (toxic lime abyss liquid, glowing)
  * `sprites/objects/liquid_water.png` (deep teal water, slightly transparent)
  * `sprites/objects/liquid_lava.png` (orange-red lava)
* **Rising liquids (2.128)**, generated by `tools/assetgen/environment/liquid_visuals.py` (deterministic,
  `--check` byte for byte, `--review` contact sheet in French): `sprites/objects/flood_<look>.png` +
  `animations/flood_<look>.json`, `<look>` = `lava` (also the raids' opaque magma), `plasma`, `tide` (the
  abyss's dark water), `acid`, `embers` (the Phénix's nest), `souls` (the Liche's ossuary). 64x64 frames
  in 68x68 cells (a 2-px gutter around each, repeating its picture so that the filter never reads the
  next frame: `"gutter": 2`, read with `liquidFrame`), 12 per loop, the same rows in every sheet: `body` (tiles both ways: convection, pulse, currents,
  volutes…), `surface` (tiles in x, crest on row 16: crust that splits, foam, sheen…), `crest` (white,
  additive, tinted), `glow` (light under the surface), `fall` (curtains and cascades), `edge` (the soft
  edge against a wall, columns 0..23), `bubble` (rises 0..4, surfaces on row 40 and pops 5..11), `mote`
  (ember, spark, drop, vapour, soul), `seep` (the warning before a rise, floor on row 44), `trace` (what
  it leaves as it drains), `mist` (a haze, thick at its bottom), `depth` (1 frame, a vertical ramp).
  Drawn by `game/gameplay/LiquidBody.h` (`drawLiquidBody`, `drawLiquidFall`, `drawLiquidWarning`):
  the bosses' floods and their warning, the raids' magma and acid, the arenas' pools and curtains.

## 7. Terrain tilesets (`textures/tiles/<material>.png` + `.json`)

Atlas 256x64 of 16x16 cells:

* Row 0: 16 autotile cells indexed by a 4-bit neighbour mask — bit0 UP, bit1 RIGHT,
  bit2 DOWN, bit3 LEFT (bit set = same material on that side). Edges with no neighbour
  show the border (top edges get the surface/moss lip, sides/bottom a darker rim).
* Row 1: 16 interior variants (mask 15), chosen by position hash — mostly plain with a few
  details (glyph carving, crack, glowing vein, small fossil).
* Row 2: cells 0-3 = inner-corner overlays (TL, TR, BL, BR) drawn over a fully surrounded
  tile whose diagonal neighbour is empty; rest unused (transparent).
* Row 3: 8 top-decoration overlays (grass, glowing moss tufts, small mushrooms, hanging
  roots) drawn above exposed top edges, offset `topDecorOffsetY` = -12 (they overlap the top
  4 px of the tile and stick out 12 px above). Transparent background.

JSON:

```json
{ "texture": "textures/tiles/ruin_stone.png", "tileSize": 16,
  "maskRow": 0, "variantRow": 1, "variantCount": 16,
  "innerCornerRow": 2, "topDecorRow": 3, "topDecorCount": 8, "topDecorOffsetY": -12,
  "mapColor": "#3b5466" }
```

Materials: `ruin_stone` (main: dark teal carved stone, glowing cyan moss on top),
`ancient_metal` (tech ruin plating, amber light strips, rivets), `crystal` (violet crystal rock,
glowing), `root` (giant organic roots/bark with cyan veins).

One-way platforms `textures/tiles/platforms.png` 48x48: row 0 `ruin_bridge` (old stone/metal
bridge with vines), row 1 `tech_ledge` (thin metal ledge with amber light), row 2
`root_branch` (organic branch). Columns: left cap, middle (tileable), right cap. Walkable top
on the first 2 px rows. JSON `textures/tiles/platforms.json`:
`{ "texture": "textures/tiles/platforms.png", "tileSize": 16, "styles": { "ruin_bridge": 0, "tech_ledge": 1, "root_branch": 2 } }`

## 8. Backgrounds (`backgrounds/sylvanox/`)

Each 640x360, horizontally seamless; all but `sky` have transparency.

| file | parallax | content |
|---|---|---|
| `sky.png` | 0.0 | dusk gradient (navy→teal→violet near horizon), stars, nebula, a huge ringed gas giant and two small moons |
| `far.png` | 0.12 | very distant floating ruins and megastructure silhouettes, low contrast, mist |
| `mid.png` | 0.3 | giant bioluminescent mushrooms / alien trees silhouettes with glowing spots |
| `near.png` | 0.55 | closer ruins and foliage, hanging vines with glowing pods, more contrast |
| `abyss.png` | 0.5 | glowing toxic mist rising from below (bright lime/cyan at the bottom, transparent at top) |
| `fg_vines.png` | 1.2 | foreground: dark hanging vines/leaves along the top, mostly transparent |

## 9. Decor atlas (`sprites/decor/sylvanox_decor.png` + `sprites/decor/sylvanox_decor.json`)

```json
{ "texture": "sprites/decor/sylvanox_decor.png",
  "sprites": {
    "mushroom_tall": { "rect": [0, 0, 32, 48], "pivot": [16, 48], "frames": 1, "fps": 0,
                       "glow": "#39f0d8", "glowRadius": 40, "glowOffset": [0, -36] }
  } }
```

Animated decor: `frames` frames laid horizontally from `rect` (each `rect.w` wide).
Required sprites: `mushroom_small`, `mushroom_tall`, `mushroom_cluster`, `glow_fern`,
`glow_flowers` (animated 4), `crystal_cluster`, `crystal_big`, `ruin_pillar`,
`ruin_pillar_broken`, `ruin_arch`, `statue_head`, `tech_panel` (animated 4), `lantern_pod`
(animated 6, hanging from top: pivot at top-centre), `hanging_vine_short`,
`hanging_vine_long` (pivot top-centre), `roots`, `rock_small`, `rock_big`, `floating_rock`,
`holo_glyph` (animated 6), `pipe_broken`, `banner_torn`, `grass_tuft`, `bones_ancient`.

## 10. VFX textures (`textures/fx/`)

White or near-white so they can be tinted at runtime unless noted.

| file | size | content |
|---|---|---|
| `glow.png` | 64x64 | soft radial gradient white→transparent (smooth, not pixelated) |
| `particle.png` | 8x8 | soft round dot |
| `spark.png` | 8x8 | elongated spark (horizontal) |
| `star.png` | 8x8 | 4-point twinkle |
| `ring.png` | 64x64 | thin shockwave ring |
| `smoke.png` | 64x16 | 4 frames 16x16 soft smoke puffs |
| `dust.png` | 80x16 | 5 frames 16x16 dust puff |
| `slash.png` | 192x32 | 4 frames 48x32 slash arc (white/cyan) |
| `hit.png` | 120x24 | 5 frames 24x24 impact star |
| `explosion.png` | 384x48 | 8 frames 48x48 (coloured: amber/white core) |
| `shield.png` | 288x48 | 6 frames 48x48 bubble (cyan, translucent) |
| `teleport.png` | 256x32 | 8 frames 32x32 vertical light burst (cyan/violet) |
| `warning.png` | 16x16 | red "!" alert icon for enemy telegraphs (coloured) |
| `petal.png` | 128x32 | 4 frames 32x32 petal tumbling (face, half, edge-on, back) |
| `leaf.png` | 128x32 | 4 frames 32x32 leaf with its vein, tumbling |
| `snowflake.png` | 32x32 | six-branch crystal |
| `drop.png` | 32x32 | water drop / streak, long axis along +x, head on the right (for `stretch`) |
| `bubble.png` | 32x32 | thin ring with a highlight, nearly empty centre |
| `shard.png` | 32x32 | crystal / glass shard, facets in several greys |
| `feather.png` | 32x32 | feather (shaft and vanes) |
| `flame.png` | 192x32 | 6 frames 32x32 flame lick thinning out, tip toward +x |
| `bolt.png` | 128x32 | 4 frames 32x32 small electric arcs |
| `rune.png` | 128x32 | 4 frames 32x32 arcane glyphs (line art, soft glow) |
| `heart.png` | 32x32 | heart with soft shading, lobes toward +x |
| `gear.png` | 32x32 | cog, 8 teeth and a hole |
| `star4.png` | 32x32 | four-pointed twinkle, long thin rays |
| `puff.png` | 192x32 | 6 frames 32x32 cloud puff appearing, swelling, thinning out |
| `shockwave.png` | 64x64 | soft thick ring, bright outer edge |
| `streak.png` | 32x32 | soft horizontal line fading at both ends (for `stretch`) |
| `debris.png` | 32x32 | rock chunk, lit top-left face |
| `wisp.png` | 128x32 | 4 frames 32x32 flickering soul flame, tip toward +x |
| `confetti.png` | 128x32 | 4 frames 32x32 rectangle flipping (full, thin, full back) |

The 32x32 frames are smooth (drawn 4 times finer, then averaged). An unstretched particle is drawn at a random rotation:
`flame`, `wisp` and `heart` point their top toward +x and their presets set a tiny `stretch` (0.002) so they turn
along their velocity and rise upright.

## 11. UI (`ui/`)

| file | size | content |
|---|---|---|
| `icons_powers.png` | 160x32 | 5 icons 32x32: dash, wave, shield, impulse, teleport |
| `icons_medals.png` | 160x32 | 5 icons 32x32: none (empty outline), bronze, silver, gold, platinum |
| `icons_hud.png` | 176x16 | 11 icons 16x16: heart_full, heart_empty, energy, shard, relic, skull, clock, enemy, star, lock, check |
| `glyphs/xbox.png`, `glyphs/playstation.png`, `glyphs/generic.png` | 608x32 | 19 icons 32x32 in this order: South(A/Cross), East(B/Circle), West(X/Square), North(Y/Triangle), LB/L1, RB/R1, LT/L2, RT/R2, Back/View/Share, Start/Menu/Options, LS click, RS click, DPad up, down, left, right, left stick, right stick, guide |
| `planets/sylvanox.png` | 256x256 | the planet: teal/green with bioluminescent cyan patterns, thin atmosphere halo, transparent bg |
| `planets/pyralis.png` | 256x256 | volcanic teaser planet (red/orange, cracks) |
| `planets/glacior.png` | 256x256 | ice teaser planet (pale blue) |
| `planets/sun.png` | 256x256 | star with corona |
| `planets/sylvanox_banner.png` | 480x270 | pixel-art vista of Sylvanox for the planet info panel |
| `map_background.png` | 960x540 | deep space backdrop with nebula for the planet map |
| `app_icon.png` | 256x256 | game icon: Nova's helmet with cyan visor on dark round badge |
| `report_icons.png` (+ `.json`) | 128x32 | 4 icons 32x32, one per kind of report of ADMINISTRATION › Rapports (`tools/assetgen/environment/report_icons.py`, `--check`), in `reports::Kind` order: performance (cyan gauge), slow (orange hourglass), hang (violet ring with pause bars), crash (red warning triangle) |
| `boss_tag.png` | 512x512 | 2.129, the floating bar of a boss fighting without being the level's boss (`tools/assetgen/boss_tag.py`, cells listed there): plate, wrought rim (and its rage, shield, carapace variants), gauge, rage gauge, loss, phase mark, state icons, glow |
| `teammate_arrow.png` | 384x128 | 2.131, the arrows toward the teammates out of view (`tools/assetgen/teammate_arrow.py`, `--check`): 3 cells 128x128 — a beacon pointing right in light grey (tinted in the teammate's colour by the game), the same beacon ghostly with an empty well (a teammate down), the revival's cross drawn upright over that well |

Also `installer/app.ico` (16, 32, 48, 256) built from `app_icon.png`.

## 12. Audio

Sound effects `sounds/<name>.wav` (16-bit PCM, 44.1 kHz, mono, peak ≤ -1 dBFS):
`jump`, `double_jump`, `land`, `footstep_a`, `footstep_b`, `wall_jump`, `slide`, `dash`,
`wave_cast`, `wave_hit`, `shield_up`, `shield_block`, `shield_down`, `impulse`,
`teleport_out`, `teleport_in`, `slash`, `slash_hit`, `enemy_hurt`, `enemy_death`,
`player_hurt`, `player_death`, `respawn`, `checkpoint`, `collect_shard`, `collect_relic`,
`collect_orb`, `power_unlock`, `door_open`, `lever`, `crumble`, `bounce`, `laser_charge`,
`laser_fire`, `enemy_shoot`, `enemy_alert`, `enemy_telegraph`, `golem_slam`, `explosion`,
`boss_roar`, `boss_phase`, `summon`, `wisp_teleport`, `spore_spit`, `ui_move`, `ui_confirm`,
`ui_back`, `ui_error`, `timer_tick`, `timer_warning`, `medal`, `score_tick`, `portal`,
`energy_low`.

Music `music/<name>.ogg` (Vorbis, 44.1 kHz stereo, seamless loops unless noted):
`menu_theme`, `planet_map`, `sylvanox_level`, `sylvanox_boss`, `victory` (non-looping
jingle, ~6 s), `sylvanox_ambience` (ambient night-forest loop).

## 13. Fonts (`fonts/`)

SIL Open Font License fonts, licence text copied next to them:
`Orbitron.ttf` (titles), `ChakraPetch-Regular.ttf`, `ChakraPetch-SemiBold.ttf` (UI), plus
`OFL-Orbitron.txt`, `OFL-ChakraPetch.txt`.

## 14. v2 content (Pyralis, Glacior, new enemies, bosses and abilities)

Generators: `characters/enemy_<species>.py` + `characters/variants.py` (enemies),
`characters/bosses_a.py` / `bosses_b.py` (bosses, called by `boss.py`), `characters/player_*.py`
(player rows, projectiles, objects), `environment/*` (planets), `audio/*` (music, sounds).
Art direction of the new planets: **Pyralis** — basalt/charcoal, lava oranges, obsidian
glints, rusted metal; **Glacior** — deep navy, ice blues, snow, frost cyan, aurora green/violet.

### 14.1 New enemy species (Sylvanox palette)

| id | frame | pivot | collision | clips (frames) |
|---|---|---|---|---|
| `nightwing` | 32x24 | [16,20] | 14x10 | idle 6, move 6, telegraph 3, attack 4 (`hit` f1), hurt 2, death 6 |
| `gloop` | 24x20 | [12,20] | 14x10 | idle 4, walk 6, telegraph 3, attack 4 (`fire` f1), hurt 2, death 6 |
| `weaver` | 32x24 | [16,24] | 16x12 | idle 4, walk 6, telegraph 3, attack 4 (`fire` f1), hurt 2, death 6 |
| `bulwark` | 32x32 | [16,32] | 16x24 | idle 4, walk 6, defend 3, telegraph 4, attack 5 (`hit` f2), hurt 2, death 8 |
| `bomber` | 32x24 | [16,20] | 18x12 | idle 6, move 6, telegraph 4, attack 4 (`fire` f1), hurt 2, death 8 |
| `burrower` | 32x32 | [16,32] | 18x16 | idle 4, move 4, teleport_out 6, teleport_in 6, telegraph 3, attack 4 (`fire` f1), hurt 2, death 7 |

`gloop_small` (and the themed small gloops) reuse the gloop sheets at scale 0.65.

### 14.2 Themed variants

Real palette swaps of the 12 regular species (same frame size, pivot, clips and events),
with ember specks (Pyralis) or frost rims (Glacior):

| base | Pyralis | Glacior |
|---|---|---|
| glowmite | ember_mite | frost_mite |
| sentinel | forge_drone | cryo_drone |
| sporeflower | cinder_bloom | frost_bloom |
| stalker | lava_stalker | snow_stalker |
| golem | magma_golem | ice_golem |
| wisp | fire_wisp | frost_wisp |
| nightwing | ash_wing | frost_wing |
| gloop | magma_gloop | ice_gloop |
| weaver | ember_weaver | frost_weaver |
| bulwark | forge_bulwark | frost_bulwark |
| bomber | forge_bomber | cryo_bomber |
| burrower | lava_burrower | ice_burrower |

### 14.3 Bosses

Clip sets (exact names, used by `data/enemies/<id>.json`):

* **Knight**: idle 6, walk 8, telegraph_slam 6, slam 6 (`impact` f3), telegraph_charge 4, charge 6,
  telegraph_barrage 6, barrage 4 (`fire` f1), summon 6, roar 8, telegraph_laser 6, laser 4, hurt 2, death 14.
* **Hydra** (rooted): idle 6, roar 8, hurt 2, death 14, telegraph_bite 5, bite 5 (`hit` f2),
  telegraph_spores 6, spores 4 (`fire` f1), telegraph_vines 5, vines 4 (`impact` f1), summon 6.
* **Core** (floating): idle 6, move 6, roar 8, hurt 2, death 14, telegraph_beam 6, beam 4,
  telegraph_volley 5, volley 4 (`fire` f1), telegraph_slam 5, slam 5 (`impact` f2), summon 6.
* **Wyrm** (flying serpent): idle 6, move 6, roar 8, hurt 2, death 14, telegraph_breath 6, breath 4,
  telegraph_dive 5, dive 4, telegraph_meteor 6, meteor 4 (`fire` f1), summon 6.

| id | name | planet | set | frame | collision |
|---|---|---|---|---|---|
| `spore_queen` | Reine Sporale | Sylvanox | hydra | 128x112 | 56x64 |
| `prime_sentinel` | Sentinelle Prime | Sylvanox | core | 112x112 | 48x48 |
| `magmaroth` | Magmaroth | Pyralis | knight | 96x96 (pivot [48,96]) | 44x60 |
| `ignivore` | Ignivore | Pyralis | wyrm | 128x96 (pivot [64,84]) | 56x40 |
| `forge_core` | Forgeron Primordial | Pyralis | core | 112x112 | 48x48 |
| `cryowyrm` | Cryowyrm | Glacior | wyrm | 128x96 (pivot [64,84]) | 56x40 |
| `frost_hydra` | Hydre de Givre | Glacior | hydra | 128x112 | 56x64 |
| `glaciarch` | Glaciarque | Glacior | knight | 96x96 (pivot [48,96]) | 44x60 |

Attack origins (mouths, weapons) are set per attack in the enemy definitions (`origin`, sprite
pixels from the feet, x mirrored with the facing).

### 14.4 Player, projectiles, objects

* `nova` rows 19-25: `glide` 4 (loop), `pound_dive` 2 (loop), `pound_land` 4 (`impact` f0, next idle),
  `charge` 4 (loop), `shoot` 3 (`fire` f0, next idle), `grapple` 4 (`fire` f1), `grapple_pull` 2 (loop).
* `nova` row 26: `crouch` 3 (2.17). Rows 27-29 (2.71, the strikes upwards and downwards, same timings as
  `attack` / `air_attack`): `attack_up` 5 (`hit` f2, next idle; the blade comes from behind and sweeps over
  the helmet, a crescent over the head), `air_attack_up` 4 (`hit` f1, legs in the air), `air_attack_down` 4
  (`hit` f2, knees tucked, a crescent under the boots). A suit created online covers rows 0-26 only
  (320 × 864): it plays `attack` / `air_attack` instead.
* `nova` rows 30-32 (2.157, seated on a mount, the hips at the standing height, the near leg bent along its
  flank, the hands forward on its neck): `ride` 4 (loop), `ride_cast` 4 (its attack, timings of `cast`),
  `ride_hurt` 3 (timings of `hurt`). A sheet or suit without them plays `idle` / `cast` / `hurt`.
* `projectiles` rows 6-18 (16x16, drawn travelling right): `charge_shot`, `fireball`, `magma_glob`,
  `ember`, `ice_shard`, `frost_orb`, `bomb`, `acid_glob`, `web`, `spore_big`, `energy_disc`, `rock`,
  `grapple_hook`.
* Objects: `grapple_point` 24x24 pivot [12,12] (idle 6, active 4), `cracked_floor` 32x16 pivot [16,16]
  (intact, cracked), `updraft_vent` 32x16 pivot [16,16] (idle 6), `heart_container` 16x16 pivot [8,16]
  (idle 8).
* `power_unlock` clips added: `glide`, `ground_pound`, `charge_shot`, `grapple`, `triple_jump`.
* `ui/icons_powers.png` is 320x32: 0 dash, 1 wave, 2 shield, 3 impulse, 4 teleport, 5 glide,
  6 ground_pound, 7 charge_shot, 8 grapple, 9 triple_jump.

### 14.5 Audio

Music: `pyralis_level`, `pyralis_boss`, `pyralis_ambience`, `glacior_level` (3/4),
`glacior_boss`, `glacior_ambience`, `sylvanox_depths` (all seamless loops; ambiences ≈ 60 s at
-24 LUFS, level tracks -14 LUFS, boss tracks -13.5 LUFS).
Sounds: `glide_open`, `glide_loop` (loop), `pound_dive`, `pound_impact`, `charge_loop` (loop),
`charge_ready`, `charge_shot`, `grapple_fire`, `grapple_hit`, `triple_jump`, `heart_pickup`,
`fireball`, `ice_shatter`, `freeze`, `bomb_drop`, `bomb_explode`, `slime_split`, `bat_screech`,
`burrow`, `web_hit`, `lava_bubble`, `boss_roar_fire`, `boss_roar_ice`, `mech_alarm`, `wyrm_roar`,
`updraft_loop` (loop). Loops are played as sustained effects (`AudioSystem::sustainLoop`).

### 14.6 Planet environments

* Tilesets (§7 format): `basalt`, `obsidian`, `forge_metal` (Pyralis); `glacier_ice` (JSON
  `"friction": 0.25`, slippery), `snow_rock`, `frost_metal` (Glacior). Optional JSON key
  `friction` (1 = normal grip).
* `textures/tiles/platforms.png` is 48x112: rows 3 `basalt_ledge`, 4 `chain_grate`, 5 `ice_ledge`,
  6 `snow_bridge`.
* Backgrounds `backgrounds/pyralis/{sky,far,mid,near,abyss,fg_embers}.png` and
  `backgrounds/glacior/{sky,far,mid,near,abyss,fg_icicles}.png`, same roles and parallax as
  Sylvanox (§8); abyss fill colour below the layer: Pyralis `#ff8a3d`, Glacior `#c2dbef`.
* Decor atlases (§9 format, names unique across atlases):
  * `pyralis_decor`: lava_vent (anim 6), basalt_column, basalt_column_broken, obsidian_spire,
    forge_anvil, forge_brazier (anim 6), hanging_chain, hanging_chain_long (pivot top), lava_fall
    (anim 6, pivot top), fire_plant (anim 4), slag_pile, gear_wreck, skull_rock, ember_crystal,
    steam_pipe, burnt_banner, ash_rock_small, ash_rock_big.
  * `glacior_decor`: ice_spire, icicles, icicles_long (pivot top), snow_drift, frozen_tree,
    snow_pine, ice_crystal, ice_crystal_big, frozen_statue, aurora_lamp (anim 6), frost_flower
    (anim 4), ice_arch, frozen_machine, frost_banner, frozen_bones, snow_rock_small, snow_rock_big,
    ice_floating (pivot centre).
* Banners `ui/planets/pyralis_banner.png`, `ui/planets/glacior_banner.png` (480x270).

## 15. 2.19 content: the sanctuary guardians and the planet Aethra

Generators: `characters/bosses_c.py` (called by `boss.py`) with one module per guardian
(`boss_c_mycelia.py`, `boss_c_aurorax.py`, `boss_c_pyrogyre.py`, `boss_c_nyxara.py`, helpers in
`boss_c_common.py`), `characters/boss_c_effects.py` (attack effects), `characters/boss_c_projectiles.py`
(projectile rows), `characters/beams.py` (`prism`), `environment/bg_aethra.py`, `tiles_aethra.py`,
`planet_aethra.py`, `audio/sfx/guardians.py`, `audio/music/songs/{mycelia,aurorax,pyrogyre,nyxara}_boss.py`,
`aethra_level.py`, `aethra_ambience.py`.

### 15.1 Guardians (`sprites/enemies/<id>.png`, `animations/<id>.json`)

Common clips, in row order: `idle` 6 (loop), `walk` (loop), `move` (same cycle, for flying enemies),
`telegraph` 6, `attack` 5, `telegraph_special` 6, `special` 4 (loop), `summon` 6, `roar` 8
(phase change), `hurt` 2, `death` 14.

| id | frame | pivot | collision | walk | attack event | extras | meaning of the clips |
|---|---|---|---|---|---|---|---|
| `mycelia` | 128x112 | [64,112] | 60x64 | 8 (`footstep` f0, f4) | `impact` f2 | `teleport_out` 6, `teleport_in` 6 (burrows / resurfaces) | telegraph: rears, roots glow in the ground; attack: root slammed into the ground; telegraph_special/special: inhale; summon: buds sprout |
| `aurorax` | 128x128 | [64,128] | 48x76 | 8 (`footstep` f1, f5) | `fire` f1 | — | telegraph: lance raised, prism light; attack: lance thrust + prismatic flash; telegraph_special/special: stag charge; summon: lance planted, frost and aurora (mirror doubles, frozen lake) |
| `pyrogyre` | 128x128 | [64,92] | 52x52 (flying) | 6 | `fire` f1 | — | telegraph: ring spins up and widens; attack: ring flare; telegraph_special/special: solar ray (muzzle only); summon: the ring pours lava |
| `nyxara` | 128x128 | [64,92] | 52x52 (flying) | 6 | `fire` f1 | `teleport_out` 5, `teleport_in` 5 (shadow step) | telegraph: eyes flare, stars gather; attack: tentacle lash + star burst; telegraph_special/special: the disc falls in / dark pulses (well, eclipse wave); summon: void rifts |

Useful origins (sprite pixels from the pivot, x mirrored with the facing): Mycelia mouth (2, -37),
cap top (0, -90); Aurorax lance tip at the thrust (50, -105), at the charge (49, -58), heart (3, -70);
Pyrogyre eye (0, -26), ring radii 46 x 15; Nyxara sphere (0, -28), radius 21, disc radii 50 x 8.5.
The mirror doubles of Aurorax are this sheet drawn translucent (only the real one has the green eye).

### 15.2 Projectiles and effects

* `animations/projectiles.json` rows 26-33 (`characters/shot_projectiles.py`, the projectiles à comportement of
  docs/ENEMY_FORMAT.md § 3.2; 16x16, pivot [8,8], 4-frame loops, travelling right; `--check` compares them with
  the sheet): `grenade` (its light lit on frames 0-1), `mine` (lying on its base, its bottom 5 px under the
  middle), `shard_small`, `blade_boomerang` (spun by the game too), `sticky_glob`, `wave_orb`, `comet`, `bubble`
  (see-through).
* `animations/projectiles.json` rows 19-23 (16x16, pivot [8,8], 4-frame loops, travelling right):
  `pollen`, `aurora_shard`, `solar_flame`, `solar_bolt`, `void_star`.
* `animations/beams.json` row 5: `prism` (same 64x16 strip layout as the other beams).
* Dedicated sheets:

| sheet | frame | pivot | clips |
|---|---|---|---|
| `projectiles/root_spike` | 32x64 | [16,64] (ground) | `travel` 4 loop (the bump running under the ground), `erupt` 5 (`hit` f1), `retract` 4 |
| `projectiles/thorn_wall` | 32x96 | [16,96] (ground) | `rise` 5, `idle` 4 loop, `wither` 5 |
| `projectiles/void_well` | 64x64 | [32,32] | `open` 5, `idle` 6 loop, `close` 4 |
| `projectiles/eclipse_ring` | 16x16 | [8,8] | `segment` 4 loop, `edge` 4 loop — tiles laid along the circle, each rotated to the tangent, frame top = outside, row 8 = radius; `edge` closes the band at each side of the opening (band on the left, cap facing +x; mirror it for the other side) |
| `projectiles/shadow_mark` | 32x32 | [16,16] | `appear` 4, `idle` 4 loop, `strike` 4 |
| `objects/frost_floor` | 16x16 | [0,4] | `form` 4, `idle` 6 loop, `melt` 4 — translucent veil tiled every 16 px over the floor, row 4 = floor surface |
| `objects/lava_flood` | 16x16 | [0,0] | `surface` 8, `body` 8 (128x32 PNG in the `liquid_<kind>.png` layout; 2.128: the floods are drawn from `flood_lava`, §6) |

### 15.3 Audio

Sounds (16-bit mono 44.1 kHz): `root_burst`, `thorn_wall`, `inhale`, `mirror_split`, `ice_floor`,
`prism`, `orbit_flames`, `spiral`, `lava_rise`, `gravity_well`, `shadow_step`, `eclipse_ring`.
Music (seamless loops): `mycelia_boss` (68.6 s), `aurorax_boss` (66.0 s, 3/4), `pyrogyre_boss`
(65.8 s), `nyxara_boss` (73.1 s) at -13.5 LUFS like the other boss tracks; `aethra_level` (99.0 s,
-14 LUFS); `aethra_ambience` (60 s, -24 LUFS).

### 15.4 Planet Aethra

* Backgrounds `backgrounds/aethra/{sky,far,mid,near,abyss,fg_petals}.png`, same roles and parallax as
  the other planets; suggested level colours: sky top `#0a0618`, abyss fill `#3a1c5e`.
* Tilesets `textures/tiles/sanctum_stone` (main, map colour `#6e6698`) and `nebula_rock`
  (`#4a3474`), §7 format.
* One-way platform style `sanctum_ledge` = row 7 of `textures/tiles/platforms.png` (48x128).
* `ui/planets/aethra.png` (256x256) and `ui/planets/aethra_banner.png` (480x270).

## 16. 2.33 content: Singularis, the giga boss of the Noyau stellaire

Generators: `tools/assetgen/characters/boss_d_singularis.py` (entry `bosses_d.py`, called by
`boss.py`), `boss_d_effects.py`, `boss_d_projectiles.py`, `audio/sfx/giga.py`,
`audio/music/songs/singularis_boss.py`; its data: `tools/contentgen/singularis.py`.

### 16.1 Singularis (`sprites/enemies/singularis.png` + `singularis_p2..p8.png`)

| Sheet | Frame | Pivot | Collision | Clips |
|---|---|---|---|---|
| one per phase (`animations/singularis.json` = phase 1, `singularis_p<k>.json`) | 192x192, drawn x1.25 | [96,124] | 90x90 world px (flying) | idle 8, telegraph 6, walk 8 (= move, same frames), attack 5 (`fire` f1, right palm), telegraph_special 6, special 4 (loop), hurt 2, summon 6, roar 8, death 14, teleport_out 5, teleport_in 5 |

* Clips are **packed** several per row (`start` = first column; 14 columns): the validator
  accepts shared rows, never a shared frame (`move` is an alias of `walk`).
* The plasma (cracks, core, corona, palms, tethers) uses five tones P0..P4 of the phase ramp
  plus white; each phase sheet is the phase-1 sheet with those five colours swapped (exact
  LUT; flashes applied after the swap). Phases 1-4: the shell whole; 5-8: burst open. The
  roar of the phase-5 sheet is the shattering of the shell, the phase-8 one the ignition of
  the supernova. Ramps: ember red, amber, violet, cyan, magenta, emerald, blue, white.

### 16.2 Effects and projectiles

* `sprites/objects/plasma_flood.png` 128x32, liquid format (`surface` / `body`, 8 frames): the
  tide of star plasma (Flood `look: plasma`) and the plasma zones of the arena (2.128: drawn from
  `flood_plasma` instead, §6).
* `sprites/projectiles/star_wall.png` 32x96, pivot [16,96]: rise 5, idle 4 (loop), wither 5 —
  the walls of starlight (Cage `look: star`).
* `sprites/objects/crumble_platform_star.png` 48x48: the crust floor (`crumble_platform`
  style `star`), three rows intact / shaking / giving way.
* Projectiles (rows 24-25 of `projectiles.png`): `star_shard`, `meteor`.

### 16.3 Audio

`star_roar` (its voice), `shell_shatter` (phase 5), `supernova` (phase 8, its death) and the
loop `singularis_boss` (72.7 s, -13 LUFS). The music budget of the validator is 26 MB.

## 17. 2.128: the marks of the bosses' attacks as textures

The attacks, alerts, hazards and shots of the campaign bosses and the guardians draw no raw shape any more
(rectangle, line, circle, triangle): `game/gameplay/AttackFx.h` draws them with these sheets
(`tools/assetgen/characters/attack_fx.py`, `--check` compares them with the files on disk;
`tests/test_attack_fx.cpp` checks that no raw shape is left in those files).

| sheet | frame | pivot | clips |
|---|---|---|---|
| `projectiles/attack_soft` | 64x64 | [32,32] | white, tinted by the game, drawn with linear filtering: `puff` 4, `wisp` 4, `halo` 4 (thin to thick, radius 22), `mark` 4 (target, shadow, scorch, sigil: drawn squashed on the ground), `streak` 1 (caps of 16 px, the middle stretched), `beam` 4 (tiled along y), `chevron` 2 (stroke, solid), `dash` 1, `spark` 4, `crack` 4 (chained along x), `reticle` 2 (following, locked), `swirl` 1, `glyph` 4 (runes), `runecircle` 1, `flake` 4, `fog` 1, `veil` 1, `trail` 1, `lane` 1 (tiled along x), `pool` 2, `shield` 1 (36°), `arc` 1 (15°) |
| `projectiles/attack_fx` | 16x16 | [8,8] | `stripes` 1 (rows 0-5, tiled along x), `digits` 11 (0-9 and +, white with a dark outline: columns 5-9, rows 4-10), `plate` 1, `chip` 3, `dent` 2, `bone` 2, `skull` 1, `rib` 1, `tentacle` 2 (a section of the tube tiled along it, a sucker), `tentacle_tip` 1 |
| `projectiles/attack_fx32` | 32x32 | [16,16] | `rock` 4 and `rock_rune` 4 (white, tinted), `missile` 4 loop (nose at +x, its flame flickering), `pebble` 4 |
| `projectiles/titan_press` | 16x22 | [8,22] | `head_l`, `head_m` (tiled), `head_r`, `rod` (tiled down from the housing) |
| `projectiles/quake_spike` | 32x64 | [16,64] (ground) | `spike` 3, `spike_vein` 3 (white, tinted) |

`animations/projectiles.json` rows 34-36 (`boss_projectiles.py`): `feather` and `soul` (pale: tinted with the light
of the phase), `bone` (turned by the game). The clips of 2.19 left unused are drawn at last: the bump `travel` of
`root_spike`, `rise` and `wither` of `thorn_wall` and `star_wall`, `open` and `close` of `void_well`, `appear` and
`strike` of `shadow_mark`, `form` and `melt` of `frost_floor`; the ring with one opening (« Onde ») is made of the
tiles of `eclipse_ring`.

## 18. 2.128: the world's other drawings as textures (lot D)

What the world still drew with raw shapes besides the bosses (§ 17) and the raids' marks is drawn with these sheets
(`tools/assetgen/characters/world_fx.py`, `--check` compares them with the files on disk; `validate.py` checks their
sizes, pivots and clips) through `game/gameplay/WorldFx.h`: the revivals (cooperation and raids: the soul, its strand
toward the helper, its mark on the ground, the seal that fills), the objects of the levels (bubble, ember perch, crypt
altar, conveyor, press, valve, receptor timer, power gate beam, laser warning, updraft), the powers (ice block, frost
nova, grapple rope, triblade, recall beacon, maléfice, decoy and its scan lines), the clockwork (winding key, hour clock, time loop,
suspended second), the egg timer, the cosmetics' trails and victories (`ui/screens/CosmeticFx.cpp`: the colours chosen
in the administration tint the white shapes), Bip and the « z » of the sleeping creatures of the tutorial.
`tests/test_world_fx.cpp` reads every source of `game/` and the converted functions of the interface (comments and
the editor's outlines left out) and fails on a raw shape outside its explicit list (the HUD, the avatar frames, the
debug view, the full-screen background and flash, the arrows of another work; since 2.130 the liquids are checked too).

| sheet | frame | pivot | clips |
|---|---|---|---|
| `sprites/fx/revive_fx` | 64x64 | [32,32] | white, tinted, linear filtering: `soul` 8, `soul_core` 1, `strand` 4 (tiled along x), `ring` 1 (radius 26), `anchor` 4, `mote` 4, `aside` 1, `glide` 1, `fill` 24 (the seal, clockwise from the top) |
| `sprites/objects/object_fx` | 64x64 | [32,32] | white, tinted, linear: `bubble`, `bubble_shine` (rim at 27 px), `pop` 4, `nova` (rim 29), `frost_ring` (rim 25), `orb` (solid radius 18, glow 24), `blade` (from the centre toward +x), `rope` 4 (tiled along x), `shackle`, `bar` (capsule 63x13: gauges, streaks), `star`, `zone` (nine-slice, corners 16), `sleep_z` (a « z » 40 px wide) |
| `sprites/objects/level_parts` | 16x16 | [8,8] | pixel art: `ember_l`, `ember_m` 2, `ember_r`, `ember_seam` 4, `ember_flame` 4, `belt` (16x8, scrolled), `roller` (8x8), `lamp` 2 (housing, lens tinted by the game), `press_lamp` 2, `needle` (pivot 4,3.5), `ice` (nine-slice, border 6) |
| `sprites/objects/level_parts_tall` | 16x32 | [8,32] | `housing_l`, `housing_m`, `housing_r`, `cylinder` (10x22 at the top) |
| `sprites/objects/crypt_altar` | 48x40 | [24,40] | `altar`, `runes` 3, `eyes`, `candle`, `valve` |
| `ui/bip` | 96x96 | [48,48] | smooth, linear filtering: `bip`, `bip_blink` (its body 27 px of half width, centred) |
| `sprites/fx/cosmetic_soft` | 64x64 | [32,32] | one row, read at x = 64 k: `dot`, `line`, `star` |
| `sprites/fx/cosmetic_rings_soft` | 128x128 | [64,64] | one row, read at x = 128 k: `ring_0` to `ring_5` (radius 58, a band of 0.0125, 0.025, 0.05, 0.1, 0.2, 0.4 of it: the game picks the nearest thickness, so that a ring keeps it at any size) |
| `sprites/companions/companion_<species>` | 160x160 | [80,80] | 2.164 (`companion_art.py`), the eight companions, body radius 32 centred: `glow`, `core` (white, tinted), `ink` (coloured), 12 frames looping (1 for lumi, noyau, confins); `spin` (noyau 1, confins 12: turned by the game). The salamander looks right. 2.168: `companion_mirage` (12 frames, `spin` 1: its prism shards), and `egg_glyph` (white, tinted: the swirl of its egg, drawn in place of `egg_spots`) |
| `sprites/companions/companion_parts` | 160x160 | [80,80] | white, tinted: `eyes_open/shut/happy/sad` (+`_big`), `glint`(`_big`), `cheeks` (pink), `mouth_idle/smile/sad`, `crest2/3/5` 6, `leaves2/3/5` 6, `rays8`, `rays10`, `ring` (radius 72), `orb` (radius 32), `sparkle`, `star4` (arms 64), `leaf` (128 long), `egg`, `egg_spots`, `egg_shine`, `egg_crack` 5 |

## 19. 2.134: l'Innommé and the films of raid 2's end

The last fight of the raid « L'Horloger » ([HORLOGER.md](HORLOGER.md#16-la-montée-lhorloger-et-linnommé)). Its sheets are
drawn by `tools/assetgen/characters/boss_o_innomme.py` (`--check` compares them with the files on disk); its hit parts
by `tools/assetgen/hitparts.py` (a kit rig, like the Colosse's and the Forgeron's). The films' thumbnails are rendered
from their scenes by `tools/levelgen/raid_montee.py` (`--check`).

| file | frame | pivot | clips |
|---|---|---|---|
| `sprites/enemies/innomme` (+ `_p2`, `_p3`: the phases' colours) | 320x320 | [160,308] | `idle`, `walk`, `move`, `balayage_tele`, `balayage`, `eclats_tele`, `eclats`, `efface_tele`, `efface`, `hurt`, `roar`, `death`, and the generic `telegraph`, `attack`, `telegraph_special`, `special`, `summon` |
| `sprites/enemies/innomme_main` | 64x80 | [32,80] | `idle`, `hurt`, `death`: the hands of the last phase, on the mechanisms |
| `sprites/enemies/innomme_fx` | 96x64 | [48,64] | `effacement` (an erased band), `mecanisme`, `mecanisme_efface`, `lois` (the dial of the laws), `fenetre` (the window on the silhouette), `marque` |
| `hitparts/innomme*.json` | — | — | its body's parts per frame (`hitparts.py`) |
| `ui/films/horloger_innomme_*.png` | 320x180 | — | the thumbnails of the four films (`revelation`, `apparition`, `victoire`, `generique`) in ADMINISTRATION › Films and Collection › Galerie › Films |

## 20. 2.135: the arenas of the campaign's giga bosses

The scenery of the seven arenas of the giga bosses of the campaign and of their rooms of tablets
([CAMPAIGN_ARENAS.md](CAMPAIGN_ARENAS.md)), placed by `tools/levelgen/giga_vaults.py`. One decor atlas (§9 format, names
unique across atlases, 1024 px wide), drawn by `tools/assetgen/environment/decor_confins.py`
(`python3 generate.py decor_confins`; `validate.py` checks its names, frames, top pivots and glows), loaded after the
three others (`DecorAtlas::builtinAtlases`, `AssetCatalog`, `tools/levelgen/levelkit.py`).

* `confins_decor`:
  * Pyrrhax: black_sun (anim 4, glow), obsidian_needle;
  * Monolithe: geode_bands, rune_menhir (anim 6, glow), rune_glyph (anim 6, glow), geode_crystal (pivot top, glow);
  * Kraken: porthole (glow), light_shaft (pivot top), kelp (swaying), jellyfish (anim 6, glow), wreck_mast, wreck_rib
    (pivot top), plank_band (pivot top);
  * Phénix: dawn_sun (anim 4, glow), nest_weave, eggshell_half (glow), nest_twig (pivot top);
  * Liche: crypt_niche (anim 4, glow: a candle in a niche);
  * Titan: skylight (pivot top), light_ray (pivot top), foundry_furnace (anim 6, glow), foundry_gear (anim 8),
    foundry_ladle (pivot top, glow), molten_pour (anim 4, pivot top, glow), lattice_tower, catwalk_rail, hazard_band
    (pivot top), catwalk_deck (pivot top);
  * Singularis: collapsed_heart (anim 4, glow), star_prominence (anim 4, glow), shell_seam (anim 4, glow).
* Particles (`data/effects/effects.json`, display only): `embers_rose`, `bubbles_rising`, `golden_feathers`,
  `geode_dust`, `soul_motes`, `star_motes`.

The particles of the §10 smooth textures (`data/effects/effects_extra.json`, display only), usable from `emitter`
objects, level events and the editor:
* ambiences (one slow particle per emitter tick): `aethra_petals`, `aethra_light_motes`, `sanctuary_glints`,
  `rain_light`, `rain_heavy`, `cave_drips`, `waterfall_mist`, `leaves_swirl`, `pollen_drift`, `dust_motes`,
  `sand_drift`, `snow_crystals`, `ice_glitter`, `cinders_swirl`, `void_wisps`, `soul_wisps`, `clock_gears_drift`,
  `fog_bank`, `electric_crackle`, `bubbles_deep`, `feathers_drift`;
* impacts and combat: `shock_ring`, `impact_star`, `crit_burst`, `ice_shatter`, `glass_shatter`, `stone_debris`,
  `electric_zap`, `fire_lick`, `poison_puff`, `slime_splat`, `parry_flash`, `shield_shatter`, `stun_stars`,
  `curse_wisps`, `heal_hearts`, `smoke_puff_big`, `spark_shower`, `gear_burst`, `rune_burst`, `water_drops`;
* movement: `footstep_snow`, `footstep_leaves`, `footstep_splash`, `speed_lines`, `land_shockwave`, `wall_kick_puff`,
  `glide_feathers`, `swim_bubbles`;
* rewards and bosses: `heart_burst`, `confetti_gold`, `confetti_cyan`, `confetti_pink`, `unlock_rays`,
  `firework_burst`, `firework_glitter`, `boss_enrage_flames`, `phase_shatter`, `arena_dust_fall`, `meteor_trail`,
  `rift_sparks`, `time_stop_gears`, `boss_aura_wisps`.

## 21. 2.140: the props of Asterion's arenas

The props of the validated mockup of Asterion's eight arenas and of their lair's armories that had no sprite
([RAIDS.md](RAIDS.md) §13 ter), placed by the lairs' generators (`tools/levelgen/raid_skullmaw.py`,
`raid_dreadfang.py`, `raid_bras_droit.py`, `raid_heartbreaker.py`, `raid_voidworm.py`, `raid_graviton.py`,
`raid_titanus.py`, `raid_coeur.py`) and by `raid_vestiaires.py`, each stretched to the mockup's size
(`raid_arena_shapes.stretched`). One decor atlas (§9 format, names prefixed `asterion_`, 1024 px wide), drawn by
`tools/assetgen/environment/decor_asterion.py` (`python3 generate.py decor_asterion`; `validate.py` checks its names,
frames, top pivots and glows), loaded after the five others (`DecorAtlas::builtinAtlases`, `AssetCatalog` (folder
« Asterion »), `tools/levelgen/levelkit.py`). The large pieces are drawn at a reduced size (ribs 16 px a board tile,
cables 12 × 10.7) and stretched by their level.

* `asterion_decor`:
  * Crâne: asterion_croc (pivot top: a fang, turned by its level), asterion_crocs (pivot top), asterion_orbite (anim 6,
    glow: its light wanders), asterion_fosse_nasale, asterion_colonne (a spine standing);
  * Bras gauche: asterion_aurore (anim 6: a curtain of three ribbons, fading at both ends);
  * Bras droit: asterion_volcan (glow, its foot fading out), asterion_coulee (anim 4, pivot top, glow: a lava vein);
  * Torse: asterion_vertebre, asterion_cote_1 … asterion_cote_4 (the left ribs, flipped for the right),
    asterion_cote_debout, asterion_coeur (anim 6, glow: a beat and a weaker one), asterion_veine (anim 4, pivot top);
  * Abdomen: asterion_villosite (pivot top, swaying), asterion_arche_chair, asterion_goutte (anim 12, pivot top: a drop
    forming, falling);
  * Jambe gauche: asterion_planetarium (anim 6, glow: a clockwork orrery), asterion_casier (anim 4: its light);
  * Jambe droite: asterion_cables (pivot top: the main cable and its hangers), asterion_hauban (pivot top),
    asterion_treillis (pivot top, laid end to end), asterion_banniere (pivot top);
  * Cœur: asterion_traine (anim 8: a star drawn toward the door), asterion_coeur again.
* Not here: the iris of the doors (the themed doors' own work).

## 22. 2.151: haute résolution (×2 / ×4 replacement textures)

A texture replaced from the management site ([ASSET_OVERRIDES.md](ASSET_OVERRIDES.md) § 8) may be **2 or 4 times
larger** than the file described here, the same factor on both axes: smooth art made at the screen's resolution (at
1920 × 1080 one world pixel is 4 screen pixels, so a ×4 image is copied texel for pixel).

* **Everything else in this document is unchanged**: frame sizes, grids, pivots, tile size and hitparts are still
  counted in the original's pixels (a ×4 sheet of Nova is 1280 × 3840 with 128 × 128 texel frames, still 32 × 32
  frames for the JSON). Draw the ×k image as the original enlarged k times, each frame in its own k × k cell, nothing
  outside it (the neighbouring frame shows at the edges when the image is enlarged on screen).
* **Accepted**: ×1, ×2, ×4 only; above ×1, both sides at most 16,384 and at most 67,108,864 pixels (2.154; 8192 and
  16,777,216 before): the giant gigaboss sheets take ×2. A graphics card holding less reads the file at a smaller scale. A ×3 or a size that is not an exact multiple is refused by the site and by the game.
* **Drawn** with the `LINEAR` scale mode (×1 keeps `PIXELART`): measured best for smooth art at 720p to 1440p.
* **Memory**: a ×4 image weighs 16 times the original. « Paramètres › Graphismes › Textures haute résolution »
  (Auto, the default, within a budget; Activées; Désactivées) may reduce it to ×1 when it is read.
* Kept at ×1: the sprites' outline, the suits created online (recoloured from Nova's sheet reduced to ×1), level
  thumbnails.

## 23. 2.153: the faces of the SUCCÈS star system

Generator: `environment/achievements.py` (`--scale 4 --out DIR` for the ×4 versions).

* `ui/achievements/<category>.png` (one per category of `data/achievements/achievements.json`),
  `moon_<category>.png` (the moons of that planet), `sun.png`: 128x128, transparent, an unlit disc of radius 63
  centred in the picture. The screen lights them from the sun, turns each moon its own way and dims the moons
  not obtained yet.
* `ui/achievements/ring.png` (128x256): the planets' ring, across (x) from its inner edge to its outer one, along
  (y) once around it, seamless top to bottom; nearly white, its alpha the ring's density. The screen tints it
  with the planet's colour as far as its stars go, grey beyond.

## 24. 2.180: the textures of the mechanics

Generator: `environment/mechanics_art.py` (`--scale 4 --out DIR` for the ×4 version, proposed on the management site).

* `sprites/objects/mechanics.png` (256 wide) and `mechanics.json` (`{"frames": {"name": [x, y, w, h]}}`, logical pixels):
  crates `crate0-2` (pushed) and `carry0-2` (carried), `bomb` / `bomb_lit`, `circuit_off` / `circuit_on`, `switch_red` /
  `switch_blue`, `cannon_base` and `cannon_barrel` (pointing right, turned by the game), `crack0-3` (cracks alone, over the
  planet's stone), `rim` (48x48, 9-slice of 16), `panel0-2`, `glyph_color` / `glyph_beat` / `glyph_boost` / `glyph_key`
  (white, tinted), `ice0-2`, `vanish0-2`, `gate_top` / `gate_mid0-2` / `gate_bot` (bars, tinted), `pulley`, `portal` (a ring).
* Nothing uniform: each object picks its variants from its id, and the stone of a cracked wall is the tiles of the terrain
  nearest to it; the metal (rims, gates, the boost strip) is tinted toward that material's map colour
  (game/gameplay/entities/MechanicArt.cpp). The usual standing door is drawn with the gate bars, going up as it opens.

## 25. L'Outremonde: the looks of Les Conduits, Les Sables creux, La Forge noyée and La Cité des engrenages

One generator per region, `environment/outremonde_conduits.py`, `outremonde_sables.py`, `outremonde_forge.py`,
`outremonde_nuages.py`, `outremonde_cite.py`: run alone
(or as a step of `generate.py`) they write the ×1 files; `--scale 4 --out DIR` writes the same drawing four times
finer (redrawn, not enlarged) for the management site; `--check` compares the repository to the drawing, the region's
row of `platforms.png` included (`tests/test_outremonde_decors.cpp` runs them).

| Region | Material (§7 format) | Map colour | Platform, row of `platforms.png` | Backdrop |
|---|---|---|---|---|
| Les Conduits | `conduit_iron`: dead pipes under riveted night-blue plating, a copper thread under the walkable top | `#5b74d8` | `conduit_pipe`, 8: a pipe between two flanges | `backgrounds/outremonde_conduits/{sky,far,mid,abyss,near,fg_vapeur}.png` |
| Les Sables creux | `hollow_sandstone`: packed sandstone in leaning beds, sand on top | (its JSON) | `sand_shelf`, 9: a shelf of sandstone, sand running over its edge | `backgrounds/outremonde_sables/{sky,far,mid,abyss,near,fg_dust}.png` |
| La Forge noyée | `drowned_slag`: fire bricks in herringbone under a skin of cooled slag, lit from below, no crack | `#8f8478` | `forge_grate`, 10: the fire bars of a furnace | `backgrounds/outremonde_forge/{sky,far,mid,abyss,near}.png` |
| La Mer de nuages | `cloud_bank`: dense banks of cloud, white on top, violet below | `#a8a6e8` | `cloud_puff`, 11: a small flat cloud | `backgrounds/outremonde_nuages/{sky,far,mid,near,fg_brume}.png` |
| Les Lacs du dessous | `pale_limestone`: a grey mauve limestone gnawed by the water, flutes and pores, lit from above, its belly wet (`environment/outremonde_lacs.py`) | `#7fb0c8` | `calcite_ledge`, 12: a shelf of calcite fringed with small stalactites | `backgrounds/outremonde_lacs/{sky,far,mid,near,fg_gouttes}.png` |
| Le Cœur de l'Outremonde | `heart_stone`: plum flesh-stone, veined; its top a rose membrane stitched with the eight threads (one stitch every 2 px, the round every 16) | `#c070d8` | `braid_ledge`, 13: a taut cord over a braid of three threads, knotted at the ends | `backgrounds/outremonde_coeur/{sky,far,mid,near,fg_spores}.png` |
| La Cité des engrenages | `brass_cobble`: packed setts and street masonry, a kerb of long slabs on every top, a riveted brass plate or a crazed enamel plaque here and there; lit from the SIDE (left), warm | `#9a8a5c` | `gear_catwalk`, 16: a catwalk, polished steel deck over a brass girder open in cross braces, a knee at each end | `backgrounds/outremonde_cite/{sky,far,mid,abyss,near,fg_suie}.png` |
| Les Galeries de poussière | `packed_dust`: dust packed in thin layers, a fringe of loose dust on top, threads of silk under it | `#c4b49a` | `silk_beam`, 17: a beam of packed dust bound in silk | `backgrounds/outremonde_galeries/{sky,far,mid,near,fg_poussiere}.png` (`outremonde_galeries.py`) |

* `textures/tiles/platforms.png` is now 48x272 (17 rows): 7 `sanctum_ledge` (Aethra), then L'Outremonde's, in the
  order the regions were drawn (11 `cloud_puff`, 12 `calcite_ledge`, 13 `braid_ledge`, 14 `wreck_spar`, 15 `crystal_ledge`, 16 `gear_catwalk`). A new material
  or style always goes LAST, in every list (`TerrainRenderer.cpp`,
  `ObjectTypes.cpp`, `platforms.py`, `validate.py`): an unknown material is drawn as `ruin_stone` and an unknown
  style as row 0, without any error — the test above draws each and compares it to ITS row.
* The game replaces a WHOLE sheet only: a ×4 `platforms.png` is one image of 192x1088 holding the seventeen rows, proposed
  against the sha256 of the ×1 sheet (a ×4 proposed against a smaller sheet is ignored since the sheet grew). Each
  region's `--scale 4` also writes `tiles/<style>.png`, its own row at ×4 (192x64), to assemble that sheet.
* Backdrops: 640x360 planes, seamless in width, `sky` opaque. Their factors, offsets, drifts (`scroll`, px/s: the
  steam of the Conduits, the dust of the Sables, the swell of lava of the Forge, the soot of the Cité), background colour and ambient
  light are in `tools/levelgen/outremonde_decors.py`; how a region declares them and what the vertical factors may be:
  docs/OUTREMONDE.md, « Le décor d'une région ».

---

[← Retour à l'accueil (README)](../README.md)
