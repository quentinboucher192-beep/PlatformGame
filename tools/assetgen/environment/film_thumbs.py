#!/usr/bin/env python3
"""The pictures the films of Asterion share, and the thumbnails of the game's films (§43 of docs/RAIDS.md).

« Après Asterion » (2.81) was removed by §43 (one victory film only: « LA CHUTE D'ASTERION »; the viewing together after
the fall is « LE BALANCIER »); its generator (story_asterion_apres.py), its scenes and its own pictures went with it.
What it also wrote and other films use stays here, the same bytes:

* the golden cloud left where the titan stood (assets/stories/asterion/nuage_or.png), drawn by the two transition films
  (story_horloger.py: « Le Balancier », « Encore un tour »);
* the thumbnails of the films' lists (ADMINISTRATION › Films, Collection › Galerie › Films: ui/screens/FilmCatalog), each
  a still of one of its scenes as the game draws it (assets/ui/films/): Asterion's film, the film of its fall, the
  trailer. They are rendered from the scenes and the pictures on disk: after a change of one of them, run its
  generator first, then this one.

    python3 tools/assetgen/environment/film_thumbs.py [--check]

Deterministic (fixed seeds): `--check` builds everything twice and compares the bytes with each other and with the
files."""
import json
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import numpy as np  # noqa: E402
from PIL import Image  # noqa: E402

import story_asterion as A  # noqa: E402

S = A.S
REPO = S.REPO


# =================================================================== the shared picture
def img_cloud(w=320, h=180, seed=81):
    """The golden cloud left where the titan stood: gold and rose veils, a brighter heart, soft edges (additive)."""
    n = A.value_noise(w, h, 50, seed)
    m = A.value_noise(w, h, 22, seed + 4)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    r = np.sqrt(((xx - w / 2) / (w / 2)) ** 2 + ((yy - h / 2) / (h / 2)) ** 2)
    core = np.clip(1.0 - r, 0, 1) ** 1.6
    a = np.clip((n - 0.38) * 2.2, 0, 1) * (0.45 + 0.55 * m) * core
    out = np.zeros((h, w, 4), np.float32)
    c1, c2, c3 = A.col("#ffc050")[:3], A.col("#ff8a5a")[:3], A.col("#fff2c0")[:3]
    mix = np.clip((m - 0.35) * 2, 0, 1)[..., None]
    out[..., :3] = c1 * (1 - mix) + c2 * mix
    hot = np.clip((core - 0.55) * 2.5, 0, 1)[..., None]
    out[..., :3] = out[..., :3] * (1 - hot) + c3 * hot
    out[..., 3] = np.floor(np.clip(a * 2.0, 0, 1) * 8.0) / 8.0 * 230
    out[..., :3] = np.floor(out[..., :3] / 16.0) * 16.0
    return A._rgba(out)


def build_assets():
    return {A.TEX + "nuage_or.png": A.png_bytes(img_cloud())}


THUMB = (320, 180)


def thumb_bytes(stage, t):
    import io
    img = S.render(stage, t, size=THUMB)
    buf = io.BytesIO()
    img.convert("RGB").quantize(colors=128, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).save(buf, format="PNG", optimize=True)
    return buf.getvalue()


def build_thumbs():
    """The thumbnails of the films' lists: a still of one scene of each film (as the game draws it)."""
    import story_asterion_victoire as V
    out = {}
    intro, intro_stills = A.build_scenes()
    intro = json.loads(next(iter(intro.values())).decode("utf-8"))["scenes"]
    out["ui/films/asterion_film.png"] = thumb_bytes(intro["rugissement"], intro_stills["rugissement"])
    fall, fall_stills = V.build_scenes()
    fall = json.loads(next(iter(fall.values())).decode("utf-8"))["scenes"]
    out["ui/films/asterion_victoire.png"] = thumb_bytes(fall["effondrement"], fall_stills["effondrement"])
    with open(os.path.join(REPO, "data", "trailer", "trailer.json"), encoding="utf-8") as f:
        trailer = json.load(f)
    shot = next(x for x in trailer["shots"] if x.get("scene") == "system")
    out["ui/films/trailer.png"] = thumb_bytes(shot["stage"], float(shot.get("duration", 3.0)) * 0.6)
    return out


def build_all():
    files = {os.path.join("assets", k): v for k, v in build_assets().items()}
    S.Anim._cache.clear()
    files.update({os.path.join("assets", k): v for k, v in build_thumbs().items()})
    return files


def check():
    a = build_all()
    b = build_all()
    errs = []
    if a != b:
        errs.append("film_thumbs: two builds differ (not deterministic)")
    for rel, data in sorted(a.items()):
        p = os.path.join(REPO, rel)
        if not os.path.exists(p):
            errs.append(f"{rel}: missing (python3 tools/assetgen/environment/film_thumbs.py)")
            continue
        with open(p, "rb") as f:
            if f.read() != data:
                errs.append(f"{rel}: not the generator's output (regenerate)")
    return errs


if __name__ == "__main__":
    if "--check" in sys.argv:
        e = check()
        print("\n".join(e) or "OK")
        sys.exit(1 if e else 0)
    for p in A.write(build_all()):
        print(os.path.relpath(p, REPO), os.path.getsize(p))
