#!/usr/bin/env python3
"""×K stills of the giga bosses' stories (assets/stories/<boss>_<n>.png), rendered as story_stage.generate_fine does
(story_stage.render at K times the size, its sheets drawn smooth) but from sheets already in a folder: the ×K sheets
of the story and of the creatures (ours, or those the site publishes) under FINE, each with its texture's own path.

  python3 tools/assetgen/x4/story_stills_x4.py --scale 4 --fine DIR --out DIR kraken liche …
  python3 tools/assetgen/x4/story_stills_x4.py --list kraken   # the textures its stills draw (to put under FINE)
"""
import argparse
import importlib
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ENV = os.path.join(os.path.dirname(HERE), "environment")
sys.path.insert(0, ENV)

import story_stage as S  # noqa: E402

ASSETS = S.ASSETS


def scene(boss):
    S.chars_path()
    return importlib.import_module("story_%s_scene" % boss)


def stills(boss):
    m = scene(boss)
    story = json.load(open(S.story_path(boss), encoding="utf-8"))
    return S.stages(story, m.SHOTS, getattr(m, "SOUNDS", None))


def textures(stage_list):
    out = set()

    def walk(o):
        if isinstance(o, dict):
            for k, v in o.items():
                if k == "sprite" and isinstance(v, str) and v.endswith(".json"):
                    out.add(json.load(open(os.path.join(ASSETS, v)))["texture"])
                walk(v)
        elif isinstance(o, list):
            for v in o:
                walk(v)
    for stage, _ in stage_list:
        walk(stage)
    return sorted(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=4)
    ap.add_argument("--fine")
    ap.add_argument("--out")
    ap.add_argument("--list", action="store_true")
    ap.add_argument("bosses", nargs="+")
    a = ap.parse_args()
    for boss in a.bosses:
        st = stills(boss)
        tex = textures(st)
        if a.list:
            print("\n".join(tex))
            continue
        missing = [t for t in tex if not os.path.exists(os.path.join(a.fine, t))]
        if missing:
            sys.exit("missing under %s: %s" % (a.fine, ", ".join(missing)))
        S.Anim._cache.clear()
        for i, (stage, still) in enumerate(st, 1):
            p = os.path.join(a.out, "stories", "%s_%d.png" % (boss, i))
            os.makedirs(os.path.dirname(p), exist_ok=True)
            S.render(stage, still, size=(S.W * a.scale, S.H * a.scale), fine=a.fine).convert("RGBA").save(p, optimize=True)
            print(p, flush=True)


if __name__ == "__main__":
    main()
