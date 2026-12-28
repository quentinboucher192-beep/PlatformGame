#!/usr/bin/env python3
"""×K thumbnails of the films' lists (assets/ui/films/*.png), the same stills K times the size.

Each thumbnail is a still of one of its film's scenes that the film's own generator renders with
story_stage.render(scene, t, size=(320, 180)) in its thumbs() (tools/levelgen/entry_films.py, outremonde_film.py,
raid_montee.py; tools/assetgen/environment/film_thumbs.py, story_horloger.py). Here those functions run as they are
(nothing of theirs is written) with story_stage.render drawing at K times the size from the ×K sheets of a folder
(FINE, each texture at its own path); the full-colour picture is kept (the ×1 is quantized to 128 colours for its
weight).

  python3 tools/assetgen/x4/film_thumbs_x4.py --list            # the textures the thumbnails draw
  python3 tools/assetgen/x4/film_thumbs_x4.py --scale 4 --fine DIR --out DIR [names…]
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
ENV = os.path.join(ROOT, "tools", "assetgen", "environment")
LEVELGEN = os.path.join(ROOT, "tools", "levelgen")
for p in (ENV, LEVELGEN):
    if p not in sys.path:
        sys.path.insert(0, p)
sys.dont_write_bytecode = True

import story_stage as S  # noqa: E402


def _fine_render():
    """story_stage.render whose layers (el["layer"]: backgrounds, worlds…) are also read from `fine` when it has them, at
    their own scale (the ×1 draws them from assets/, magnified without smoothing)."""
    import inspect
    src = inspect.getsource(S.render)
    old = """            img = Image.open(os.path.join(ASSETS, el["layer"])).convert("RGBA")
            sc = PIX * s["scale"] * k
            w2, h2 = max(1, int(round(img.width * sc))), max(1, int(round(img.height * sc)))
            im = img.resize((w2, h2), Image.NEAREST)"""
    new = """            _lp = os.path.join(fine, el["layer"]) if fine else None
            _lp = _lp if _lp and os.path.exists(_lp) else None
            img = Image.open(_lp or os.path.join(ASSETS, el["layer"])).convert("RGBA")
            _lk = img.width / Image.open(os.path.join(ASSETS, el["layer"])).width if _lp else 1
            sc = PIX * s["scale"] * k / _lk
            w2, h2 = max(1, int(round(img.width * sc))), max(1, int(round(img.height * sc)))
            _whole = abs(sc - round(sc)) < 1e-6 and round(sc) >= 1
            im = img.resize((w2, h2), Image.NEAREST if (_whole or not fine) else Image.LANCZOS)"""
    assert src.count(old) == 1
    ns = {}
    exec(compile(src.replace(old, new), S.__file__, "exec"), S.__dict__, ns)
    return ns["render"]


def horloger_thumbs():
    import story_horloger as SH
    stills, scenes = {}, {}
    for film in ("balancier", "tour"):
        _, stills[film], scenes[film] = SH.build_scenes(film)
    return SH.build_thumbs(scenes, stills)


def sources():
    import entry_films
    import outremonde_film
    import raid_montee
    import film_thumbs
    return [("entry_films", entry_films.thumbs), ("outremonde_film", outremonde_film.thumbs), ("raid_montee", raid_montee.thumbs),
            ("film_thumbs", film_thumbs.build_thumbs), ("story_horloger", horloger_thumbs)]


def run(k, fine, record=None):
    """{relative path of a thumbnail: its picture (PIL, ×k)}, rendered by the generators' thumbs()."""
    orig_render, orig_get = S.render, S.Anim.get.__func__
    fine_render = _fine_render()
    pics, uses = [], []

    def render(stage, t, size=(S.W, S.H), particles_on=False, fine_=None, **kw):
        uses.append({e["layer"] for e in stage["elements"] if "layer" in e})
        img = fine_render(stage, t, size=(size[0] * k, size[1] * k), particles_on=particles_on, fine=fine)
        pics.append(img)
        return img

    def get(cls, rel, fine_=None):
        if record is not None:
            import json
            uses[-1].add(json.load(open(os.path.join(S.ASSETS, rel)))["texture"])
        return orig_get(cls, rel, fine_)

    S.render = render
    S.Anim.get = classmethod(get)
    out = {}
    try:
        for name, fn in sources():
            n0 = len(pics)
            S.Anim._cache.clear()
            res = fn()
            got = pics[n0:]
            assert len(got) == len(res), (name, len(got), len(res))
            for rel, img, u in zip(res.keys(), got, uses[n0:]):
                rel = os.path.relpath(rel, "assets") if rel.startswith("assets") else rel
                out[rel] = img
                if record is not None:
                    record[rel] = sorted(u)
    finally:
        S.render, S.Anim.get = orig_render, classmethod(orig_get)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=4)
    ap.add_argument("--fine")
    ap.add_argument("--out")
    ap.add_argument("--list", action="store_true")
    ap.add_argument("names", nargs="*")
    a = ap.parse_args()
    if a.list:
        rec = {}
        run(1, None, rec)
        for rel, u in sorted(rec.items()):
            print(rel, " ".join(u))
        return
    pics = run(a.scale, a.fine)
    for rel, img in sorted(pics.items()):
        if a.names and os.path.splitext(os.path.basename(rel))[0] not in a.names:
            continue
        p = os.path.join(a.out, rel)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        img.convert("RGBA").save(p, optimize=True)
        print(p, flush=True)


if __name__ == "__main__":
    main()
