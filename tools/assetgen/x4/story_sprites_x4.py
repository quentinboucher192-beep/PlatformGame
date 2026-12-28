#!/usr/bin/env python3
"""Some sprite sheets of a story (assets/stories/<boss>/<name>.png), built by story_stage.build_sheets from the
story's own characters/story_<boss>_sprites.SHEETS, for fine_run.py (which sets the scale and the output folder):
    python3 tools/assetgen/x4/fine_run.py --scale 4 --out DIR story_sprites_x4:build titan ouvrier1 moule"""
import importlib


def build(boss, *names):
    import story_stage
    sp = importlib.import_module("story_%s_sprites" % boss)
    sheets = {n: sp.SHEETS[n] for n in (names or sp.SHEETS)}
    built, files = story_stage.build_sheets(boss, sheets, {})
    for f in files:
        print(f)
    return None
