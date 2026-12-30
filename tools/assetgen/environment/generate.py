#!/usr/bin/env python3
"""Environment asset generator for Cosmic Platformer (planets Sylvanox, Pyralis, Glacior).

Run from the repository root:  python3 tools/assetgen/environment/generate.py
Optional args: names of steps to run (tiles platforms backgrounds bg_pyralis bg_glacior decor
decor_pyralis decor_glacior decor_confins ui glyphs planets banners bg_aethra aethra_planet confins_planet
drakonys_planet stories raids raid_film decor_horloger decor_asterion outremonde_conduits outremonde_sables
outremonde_forge outremonde_nuages outremonde_lacs outremonde_coeur outremonde_ciel outremonde_cristal outremonde_cite outremonde_jardins outremonde_archipel outremonde_galeries),
--review to also write upscaled review sheets to /tmp/claude-0/assetreview/environment/,
--no-validate to skip the contract checker.

Produces (paths relative to assets/):
  textures/tiles/{ruin_stone,ancient_metal,crystal,root}.png/.json            (tiles)
  textures/tiles/{basalt,obsidian,forge_metal,glacier_ice,snow_rock,frost_metal}.png/.json
  textures/tiles/platforms.png/.json (13 styles; L'Outremonde's rows are drawn by its regions' scripts)  (platforms)
  backgrounds/sylvanox/{sky,far,mid,near,abyss,fg_vines}.png                  (backgrounds)
  backgrounds/pyralis/{sky,far,mid,near,abyss,fg_embers}.png                  (bg_pyralis)
  backgrounds/glacior/{sky,far,mid,near,abyss,fg_icicles}.png                 (bg_glacior)
  sprites/decor/{sylvanox,pyralis,glacior}_decor.png/.json                    (decor*)
  sprites/decor/confins_decor.png/.json (the giga arenas of the campaign, 2.135) (decor_confins)
  ui/icons_powers.png (10 icons), ui/icons_medals.png, ui/icons_hud.png       (ui)
  ui/glyphs/{xbox,playstation,generic}.png                                    (glyphs)
  ui/planets/{sylvanox,pyralis,glacior,sun,sylvanox_banner}.png, ui/map_background.png
  ui/planets/{pyralis,glacior}_banner.png                                     (banners)
  backgrounds/aethra/{sky,far,mid,near,abyss,fg_petals}.png                   (bg_aethra)
  textures/tiles/{sanctum_stone,nebula_rock}.png/.json (Aethra, in tiles)
  ui/planets/aethra.png, ui/planets/aethra_banner.png                         (aethra_planet)
  ui/planets/confins.png, ui/planets/confins_banner.png                       (confins_planet)
  ui/planets/drakonys.png, ui/planets/drakonys_banner.png (the dragon world, 2.155)  (drakonys_planet)
  stories/{singularis,pyrrhax,monolithe,kraken,phenix,liche,titan}_{1..6}.png (giga boss stories, 2.51; kraken 2.53, phenix 2.56, liche 2.57, titan 2.58)  (stories)
  stories/<boss>/*.png, animations/stories/<boss>_*.json, data/stories/<boss>.json (animated scenes: pyrrhax 2.60, the six others 2.63)  (stories)
  ui/raids/asterion.png/.json (the titan of the clan raids in layers, its states and hit masks)  (raids)
  sprites/decor/horloger_decor.png/.json (raid 2's arenas and vestiaires)    (decor_horloger)
  sprites/decor/asterion_decor.png/.json (the props of Asterion's arenas and vestiaires, 2.140)  (decor_asterion)
  textures/tiles/conduit_iron.png/.json, backgrounds/outremonde_conduits/{sky,far,mid,abyss,near,fg_vapeur}.png  (outremonde_conduits)
  textures/tiles/hollow_sandstone.png/.json, backgrounds/outremonde_sables/{sky,far,mid,abyss,near,fg_dust}.png  (outremonde_sables)
  textures/tiles/drowned_slag.png/.json, backgrounds/outremonde_forge/{sky,far,mid,abyss,near}.png              (outremonde_forge)
  textures/tiles/cloud_bank.png/.json, backgrounds/outremonde_nuages/{sky,far,mid,near,fg_brume}.png           (outremonde_nuages)
  textures/tiles/pale_limestone.png/.json, backgrounds/outremonde_lacs/{sky,far,mid,near,fg_gouttes}.png      (outremonde_lacs)
  textures/tiles/heart_stone.png/.json, backgrounds/outremonde_coeur/{sky,far,mid,near,fg_spores}.png          (outremonde_coeur)
  textures/tiles/wreck_plank.png/.json, backgrounds/outremonde_ciel/{sky,far,mid,near,fg_vent}.png            (outremonde_ciel)
  textures/tiles/crystal_rock.png/.json, backgrounds/outremonde_cristal/{sky,far,mid,near,fg_eclats}.png         (outremonde_cristal)
  textures/tiles/brass_cobble.png/.json, backgrounds/outremonde_cite/{sky,far,mid,abyss,near,fg_suie}.png      (outremonde_cite)
  textures/tiles/hanging_loam.png/.json, backgrounds/outremonde_jardins/{sky,far,mid,near,fg_pluie}.png       (outremonde_jardins)
  textures/tiles/moon_regolith.png/.json, backgrounds/outremonde_archipel/{sky,far,mid,near,fg_poussiere}.png  (outremonde_archipel)
  textures/tiles/packed_dust.png/.json, backgrounds/outremonde_galeries/{sky,far,mid,near,fg_poussiere}.png    (outremonde_galeries)
    (L'Outremonde's regions; each script also runs alone, with --scale 4 --out DIR and --check)
All generators are deterministic (fixed seeds).
"""
import os
import sys

sys.dont_write_bytecode = True  # keep the source tree free of __pycache__

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import helpers  # noqa: E402,F401  (sets up sys.path for common.palette)

MODULES = {
    "tiles": ("tiles", "generate"),
    "platforms": ("platforms", "generate"),
    "backgrounds": ("backgrounds", "generate"),
    "bg_pyralis": ("bg_pyralis", "generate"),
    "bg_glacior": ("bg_glacior", "generate"),
    "decor": ("decor", "generate"),
    "decor_pyralis": ("decor_pyralis", "generate"),
    "decor_glacior": ("decor_glacior", "generate"),
    "decor_confins": ("decor_confins", "generate"),  # 2.135: the giga arenas of the campaign
    "ui": ("ui_icons", "generate"),
    "glyphs": ("glyphs", "generate"),
    "planets": ("planets", "generate"),
    "banners": ("banners", "generate"),
    "bg_aethra": ("bg_aethra", "generate"),
    "aethra_planet": ("planet_aethra", "generate"),
    "confins_planet": ("planet_confins", "generate"),
    "drakonys_planet": ("planet_drakonys", "generate"),  # 2.155: the dragon world
    "stories": ("stories", "generate"),
    "raids": ("raid_asterion", "generate"),
    "raid_film": ("story_asterion", "generate"),  # 2.68: Asterion's film (after the titan's sprite)
    "decor_horloger": ("decor_horloger", "generate"),  # raid 2's arenas and vestiaires (HORLOGER_REVISION 3)
    "decor_asterion": ("decor_asterion", "generate"),  # 2.140: the props of Asterion's arenas and vestiaires
    "outremonde_conduits": ("outremonde_conduits", "generate"),  # L'Outremonde, Les Conduits: tiles and backdrop
    "outremonde_sables": ("outremonde_sables", "generate"),      # Les Sables creux
    "outremonde_forge": ("outremonde_forge", "generate"),        # La Forge noyée
    "outremonde_nuages": ("outremonde_nuages", "generate"),      # La Mer de nuages
    "outremonde_lacs": ("outremonde_lacs", "generate"),          # Les Lacs du dessous
    "outremonde_coeur": ("outremonde_coeur", "generate"),        # Le Cœur de l'Outremonde
    "outremonde_ciel": ("outremonde_ciel", "generate"),          # Le Ciel des épaves
    "outremonde_cristal": ("outremonde_cristal", "generate"),    # Les Cavernes de cristal
    "outremonde_cite": ("outremonde_cite", "generate"),          # La Cité des engrenages
    "outremonde_jardins": ("outremonde_jardins", "generate"),    # Les Jardins à l'envers
    "outremonde_archipel": ("outremonde_archipel", "generate"),  # L'Archipel des lunes
    "outremonde_galeries": ("outremonde_galeries", "generate"),  # Les Galeries de poussière
}


def load_step(name):
    import importlib
    mod, fn = MODULES[name]
    return getattr(importlib.import_module(mod), fn)


ORDER = ["tiles", "platforms", "backgrounds", "bg_pyralis", "bg_glacior", "decor", "decor_pyralis",
         "decor_glacior", "decor_confins", "ui", "glyphs", "planets", "banners", "bg_aethra", "aethra_planet",
         "confins_planet", "drakonys_planet", "stories", "raids", "raid_film", "decor_horloger", "decor_asterion",
         "outremonde_conduits", "outremonde_sables", "outremonde_forge", "outremonde_nuages", "outremonde_lacs", "outremonde_coeur",
         "outremonde_ciel",
         "outremonde_cristal",
         "outremonde_cite", "outremonde_jardins", "outremonde_archipel", "outremonde_galeries"]


def main(argv):
    review = "--review" in argv
    validate = "--no-validate" not in argv
    names = [a for a in argv if not a.startswith("--")] or ORDER
    for n in names:
        if n not in MODULES:
            print(f"unknown step {n}")
            return 2
        files = load_step(n)()
        print(f"[{n}] {len(files)} files")
    if review:
        import preview
        for p in preview.review_all(names):
            print("review:", p)
    if validate:
        import validate as V
        errs = V.check()
        if errs:
            print("VALIDATION FAILED:")
            for e in errs:
                print("  -", e)
            return 1
        print("validation OK")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
