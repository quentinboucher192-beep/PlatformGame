"""Source fixes for the ×K renders of the boss generators (tools/assetgen/characters/boss_*.py and their kits).

Those modules touch their rendered frames by hand, in the frame's own pixels: `f[y, x] = c`, `f[y, x, 3] == 0`,
`img[GY + 1:] = 0`, `h, w = f.shape[:2]` for the loops' bounds. At ×K the frames are K times finer, so an import hook
(`install()`) rewrites those few forms, line by line, before the module is compiled:

    f[y, x] = c            ->  _x4_px(f)[y, x] = c          a round dot of one original pixel (fine_ops.View)
    f[y, x, 3] / f[y, x]   ->  _x4_px(f)[y, x, 3] / …       read in original pixels
    f[a:] = 0, f[:b] = 0   ->  f[_x4r(a):] = 0 …            rows in original pixels
    h, w = f.shape[:2]     ->  h, w = _x4_px(f).shape[:2]   the bounds in original pixels
    np.zeros((H, W, 4) …   ->  np.zeros((_x4d(H), _x4d(W), 4) …  a new frame at the fine size

for the frame names below only. At ×1 `_x4_px` and `_x4r` return what they are given: the module runs as written
(checked: the ×1 sheets are identical to assets/). Anything else (a mask built from fine pixels, fancy indexing) is
left as it is; a frame that still differs from the ×1 is found by comparing them and fixed by hand."""
import importlib.abc
import importlib.machinery
import importlib.util
import os
import re
import sys

import numpy as np

FRAMES = r"(?:f|img|g|fr|frame|piece|out|tmp|im|last|layer|sheet_img|canvas_img|base|over_img|o|dst|src|buf)"
IDX = r"[^\[\]:,=]+?"
SET2 = re.compile(r"^(\s*)(" + FRAMES + r")\[(" + IDX + r"),(" + IDX + r")\](\s*=\s*)(?!=)")
GET3 = re.compile(r"(?<![\w.\]])(" + FRAMES + r")\[(" + IDX + r"),(" + IDX + r"),\s*(\d)\]")
GET2 = re.compile(r"(?<![\w.\]])(" + FRAMES + r")\[(" + IDX + r"),(" + IDX + r")\](?!\s*=[^=])")
ROWS_FROM = re.compile(r"(?<![\w.\]])(" + FRAMES + r")\[(" + IDX + r"):((?:,\s*:)*)\](\s*=)")
ROWS_TO = re.compile(r"(?<![\w.\]])(" + FRAMES + r")\[:(" + IDX + r")((?:,\s*:)*)\](\s*=)")
IDXN = r"[^\[\]:,=\s][^\[\]:,=]*?"
COLS_FROM = re.compile(r"(?<![\w.\]])(" + FRAMES + r")\[:,\s*(" + IDXN + r"):((?:,\s*:)*)\](\s*=)")
COLS_TO = re.compile(r"(?<![\w.\]])(" + FRAMES + r")\[:,\s*:(" + IDXN + r")((?:,\s*:)*)\](\s*=)")
DIM = re.compile(r"(?<![\w.\]])(" + FRAMES + r")\.shape\[([01])\]")
ZEROS = re.compile(r"np\.zeros\(\(([^(),]+), ([^(),]+), 4\)")
SHAPE = re.compile(r"^(\s*\w+\s*,\s*\w+\s*=\s*)(" + FRAMES + r")\.shape\[:2\]")


def _plain(s):
    """True when an index text is a plain expression (no slice, no list, no string)."""
    return '"' not in s and "'" not in s and "..." not in s and ":" not in s


def fix_line(line):
    code = line.split("#", 1)[0] if not line.lstrip().startswith(("'", '"')) else line
    if not code.strip() or code.lstrip().startswith(("def ", "class ", "import ", "from ")):
        return line
    rest = line[len(code):]
    out = code
    m = SET2.match(out)
    if m and _plain(m.group(3)) and _plain(m.group(4)):
        head = "%s_x4_px(%s)[%s,%s]%s" % (m.group(1), m.group(2), m.group(3), m.group(4), m.group(5))
        tail = out[m.end():]
        tail = GET3.sub(lambda g: "_x4_px(%s)[%s,%s, %s]" % g.groups() if _plain(g.group(2)) and _plain(g.group(3)) else g.group(0), tail)
        tail = GET2.sub(lambda g: "_x4_px(%s)[%s,%s]" % g.groups() if _plain(g.group(2)) and _plain(g.group(3)) else g.group(0), tail)
        out = head + tail
    else:
        out = GET3.sub(lambda g: "_x4_px(%s)[%s,%s, %s]" % g.groups() if _plain(g.group(2)) and _plain(g.group(3)) else g.group(0), out)
        out = GET2.sub(lambda g: "_x4_px(%s)[%s,%s]" % g.groups() if _plain(g.group(2)) and _plain(g.group(3)) else g.group(0), out)
    out = ROWS_FROM.sub(lambda g: "%s[_x4r(%s):%s]%s" % g.groups(), out)
    out = ROWS_TO.sub(lambda g: "%s[:_x4r(%s)%s]%s" % g.groups(), out)
    out = COLS_FROM.sub(lambda g: "%s[:, _x4r(%s):%s]%s" % g.groups(), out)
    out = COLS_TO.sub(lambda g: "%s[:, :_x4r(%s)%s]%s" % g.groups(), out)
    out = SHAPE.sub(lambda g: "%s_x4_px(%s).shape[:2]" % g.groups(), out)
    out = ZEROS.sub(lambda g: g.group(0) if "shape" in g.group(0) else "np.zeros((_x4d(%s), _x4d(%s), 4)" % g.groups(), out)
    if "_x4_px(" in out:  # bounds checked on the same line: in original pixels too
        out = DIM.sub(lambda g: "_x4_px(%s).shape[%s]" % g.groups(), out)
    return out + rest


PACK_DIM = re.compile(r"(?<![\w.])(H|W|fh|fw)(?![\w(])")


# Lines of one module that no general rule covers, fixed by hand: (old text, new text), each found exactly once.
PATCHES = {
    "story_titan_sprites": [  # the steam's holes: drawn per original pixel as at ×1 (same draws), each a whole block
        ("holes = np.random.default_rng(seed + 7 + i).random(f.shape[:2])", "holes = np.random.default_rng(seed + 7 + i).random((64, 64))"),
        ("yy = np.indices(f.shape[:2])[0]", "yy = np.indices((64, 64))[0]"),
        ("holes |= (np.random.default_rng(seed + i).random(f.shape[:2])", "holes |= (np.random.default_rng(seed + i).random((64, 64))"),
        ("    f[holes] = 0\n    return f", "    f[np.kron(holes, np.ones((_x4R(), _x4R()), bool))] = 0\n    return f"),
    ],
    "boss_d_singularis": [
        ("X = np.arange(W, dtype=np.float32)[None, :] + 0.5", "X = (np.arange(_x4R() * W, dtype=np.float32)[None, :] + 0.5) / _x4R()"),
        ("Y = np.arange(H, dtype=np.float32)[:, None] + 0.5", "Y = (np.arange(_x4R() * H, dtype=np.float32)[:, None] + 0.5) / _x4R()"),
    ],
    "boss_j_titan": [
        ("        row = img[GY - 1]\n        row[row[:, 3] > 0] = OUTLINE",
         "        row = img[_x4r(GY - 1):_x4r(GY)]\n        row[row[:, :, 3] > 0] = OUTLINE"),
        ("cv_y, cv_x = np.mgrid[0:H, 0:W].astype(np.float32) + 0.5",
         "cv_y, cv_x = (np.mgrid[0:_x4R() * H, 0:_x4R() * W].astype(np.float32) + 0.5) / _x4R(); cv1_y, cv1_x = np.mgrid[0:H, 0:W].astype(np.float32) + 0.5"),
        ("        m[GY:] = False\n        k = np.clip((1.0 - s) * 2.6",
         "        m[_x4r(GY):] = False\n        k = np.clip((1.0 - s) * 2.6"),
        ("    r1 = grow(a) & ~a\n", "    af, a = a, _x4a1(out); r1 = grow(a) & ~a\n"),
        ("    n = _hash(cv_x + 0.0, np.floor(cv_y / 2) + phase * 5.0, 3)\n    out[r1 & (n < 0.75)] = PC[3]\n    out[r2 & (n < 0.4)] = PC[2]",
         "    n = _hash(cv1_x + 0.0, np.floor(cv1_y / 2) + phase * 5.0, 3)\n    out[_x4up(r1 & (n < 0.75)) & ~af] = PC[3]\n    out[_x4up(r2 & (n < 0.4)) & ~af] = PC[2]"),
    ],
    "boss_h_phenix": [
        # the feathers' canvas masks are fine: windows, sample centres, edges and grains in original pixels
        ("    x, y = cv.px[y0:y1, x0:x1], cv.py[y0:y1, x0:x1]\n",
         "    _r = cv.R; x, y = cv.px[_r * y0:_r * y1, _r * x0:_r * x1], cv.py[_r * y0:_r * y1, _r * x0:_r * x1]\n"),
        ("    m[y0:y1, x0:x1] = inside\n", "    m[_r * y0:_r * y1, _r * x0:_r * x1] = inside\n"),
        ("(xs + 0.5 - root[0])", "((xs + 0.5) / cv.R - root[0])"),
        ("(ys + 0.5 - root[1])", "((ys + 0.5) / cv.R - root[1])"),
        ("hh = _hash(xs, ys, k + 0.3", "hh = _hash(xs // cv.R, ys // cv.R, k + 0.3"),
        ("nb = np.roll(np.roll(L2, dy, 0), dx, 1)", "nb = np.roll(np.roll(L2, dy * cv.R, 0), dx * cv.R, 1)"),
        ("def _dilate(m, n=1):\n    out = m.copy()\n    for _ in range(n):",
         "def _dilate(m, n=1):\n    out = m.copy()\n    for _ in range(n * max(1, m.shape[0] // H)):"),
        ("def _erode(m):\n    g = m.copy()",
         "def _erode(m):\n    for _ in range(max(1, m.shape[0] // H) - 1):\n        m = _erode1(m)\n    return _erode1(m)\n\n\n"
         "def _erode1(m):\n    g = m.copy()"),
        # a star speckle: the canvas arrays are fine, (xi, yi) an original pixel (its whole block, read at its centre)
        ("        if not (0 <= xi < cv.w and 0 <= yi < cv.h) or cv.mat[yi, xi] < 0:\n            return\n"
         "        if on is not None and cv.mats[cv.mat[yi, xi]] not in on:\n            return\n"
         "        cv.mat[yi, xi] = cv._mid(STAR)\n        cv.inten[yi, xi] = 0.8 if bright else 0.3\n",
         "        _r = cv.R; _cy, _cx = _r * yi + _r // 2, _r * xi + _r // 2\n"
         "        if not (0 <= xi < cv.w and 0 <= yi < cv.h) or cv.mat[_cy, _cx] < 0:\n            return\n"
         "        if on is not None and cv.mats[cv.mat[_cy, _cx]] not in on:\n            return\n"
         "        _b = (slice(_r * yi, _r * (yi + 1)), slice(_r * xi, _r * (xi + 1)))\n"
         "        cv.mat[_b] = cv._mid(STAR)\n        cv.inten[_b] = 0.8 if bright else 0.3\n"),
        ("    n = 0.65 * _hash(xs // 4, ys // 4, seed % 97)",
         "    ys, xs = ys // _x4d(1), xs // _x4d(1); n = 0.65 * _hash(xs // 4, ys // 4, seed % 97)"),
        ("    y0, y1 = rows[0], rows[-1]\n", "    ys, xs = ys // _x4d(1), xs // _x4d(1); y0, y1 = rows[0] // _x4d(1), rows[-1] // _x4d(1)\n"),
        ("not np.all(img[int(y), int(x), :3] == np.array(OUTLINE[:3], np.uint8))",
         "not np.all(_x4_px(img)[int(y), int(x)][:3] == np.array(OUTLINE[:3], np.uint8))"),
        ("    top = np.where(a.any(axis=0), np.argmax(a, axis=0), -1)\n    for x in range(2, w - 2):",
         "    a = _x4a1(out); w = a.shape[1]; top = np.where(a.any(axis=0), np.argmax(a, axis=0), -1)\n    for x in range(2, w - 2):"),
    ],
    "boss_g_kraken": [
        ("        alpha = img[:, :, 3] > 0\n        if not alpha.any():\n            return out\n        depth = np.zeros((H, W), np.float32)",
         "        alpha_f = img[:, :, 3] > 0; alpha = _x4alpha1(img)\n        if not alpha.any():\n            return out\n        depth = np.zeros(alpha.shape, np.float32)"),
        ("        out[keep] = img[keep]\n        out[edge & (noise > 0.5)] = INK[1]\n        out[edge & (noise <= 0.5)] = INK[2]",
         "        out[_x4up(keep) & alpha_f] = img[_x4up(keep) & alpha_f]\n        out[_x4up(edge & (noise > 0.5)) & alpha_f] = INK[1]\n"
         "        out[_x4up(edge & (noise <= 0.5)) & alpha_f] = INK[2]"),
        ("        d = np.full(xs.shape, 9.0)\n",
         "        xi, yi = xs // _x4R(), ys // _x4R(); xs, ys = (xs + 0.5) / _x4R() - 0.5, (ys + 0.5) / _x4R() - 0.5; d = np.full(xs.shape, 9.0)\n"),
        ("            sel &= (xs + ys) % 2 == 0\n        if light >= 3:\n            sel &= ys % 2 == 0",
         "            sel &= (xi + yi) % 2 == 0\n        if light >= 3:\n            sel &= yi % 2 == 0"),
        # a small sucker's light: the canvas masks are fine, the pixel (xi, yi) an original one (its whole block)
        ("                    glo_m[yi, xi] = True\n                    glo_i[yi, xi] = gi - 0.1\n",
         "                    _r = _x4R(); glo_m[_r * yi:_r * (yi + 1), _r * xi:_r * (xi + 1)] = True\n"
         "                    glo_i[_r * yi:_r * (yi + 1), _r * xi:_r * (xi + 1)] = gi - 0.1\n"),
    ],
    "boss_e_pyrrhax": [  # crumble: the ×1's cells and draws, each block falling whole original pixels
        ("        ys, xs = np.nonzero(img[:, :, 3] > 0)\n        out = np.zeros_like(img)",
         "        ys, xs = np.nonzero(img[:, :, 3] > 0); _k = _x4d(1)\n        out = np.zeros_like(img)"),
        ("        y0, y1, x0, x1 = ys.min(), ys.max(), xs.min(), xs.max()\n        seeds",
         "        y0, y1, x0, x1 = ys.min() // _k, ys.max() // _k, xs.min() // _k, xs.max() // _k\n        seeds"),
        ("lab = np.argmin((xs[:, None] + 0.5 - seeds[None, :, 0]) ** 2 + (ys[:, None] + 0.5 - seeds[None, :, 1]) ** 2,",
         "lab = _x4lab(xs, ys, seeds, _k,"),
        ("t0 = 0.5 * (py.mean() - y0)", "t0 = 0.5 * (py.mean() / _k - y0)"),
        ("                out[py, px] = img[py, px]\n", "                out[py, px, :] = img[py, px, :]\n"),
        ("dy = int(round(170 * age * age + 8 * age))", "dy = _k * int(round(170 * age * age + 8 * age))"),
        ("dx = int(round(drift[k] * age))", "dx = _k * int(round(drift[k] * age))"),
        ("if py.mean() + dy > ground:", "if (py.mean() + dy) / _k > ground:"),
        ("ok = (ny >= 1) & (ny < H - 1) & (nx >= 1) & (nx < W - 1)",
         "ok = (ny >= _k) & (ny < _k * (H - 1)) & (nx >= _k) & (nx < _k * (W - 1))"),
        ("by0, by1, bx0, bx1 = ny[ok].min() - 1, ny[ok].max() + 2, nx[ok].min() - 1, nx[ok].max() + 2",
         "by0, by1, bx0, bx1 = ny[ok].min() - _k, ny[ok].max() + 2 * _k, nx[ok].min() - _k, nx[ok].max() + 2 * _k"),
        ("piece = np.zeros((by1 - by0, bx1 - bx0, 4), np.uint8)", "piece = np.zeros((int(by1 - by0), int(bx1 - bx0), 4), np.uint8)"),
        ("tuple(g[yi, xi, :3]) != (11, 15, 30)", "tuple(_x4_px(g)[yi, xi][:3]) != (11, 15, 30)"),
    ],
    "boss_n_coeur": [
        ("yy, xx = np.mgrid[0:fh, 0:fw].astype(np.float32)",
         "yy, xx = (np.mgrid[0:_x4d(fh), 0:_x4d(fw)].astype(np.float32) + 0.5) / _x4d(1) - 0.5"),
    ],
}


# Per-module regular expressions, after PATCHES: the canvas masks (H × W) and their windows at the canvas's samples.
_FINE_HW = (r"np\.(zeros|full)\(\(H, W\)", r"np.\1((_x4R() * H, _x4R() * W)")
RX = {
    "boss_g_kraken": [
        _FINE_HW,
        (r"\[(w?y0):(w?y1), (w?x0):(w?x1)", r"[_x4R() * \1:_x4R() * \2, _x4R() * \3:_x4R() * \4"),
        (r"shp = \(y1 - y0, x1 - x0\)", r"shp = (_x4R() * (y1 - y0), _x4R() * (x1 - x0))"),
    ],
    "boss_i_liche": [_FINE_HW],
    "boss_h_phenix": [_FINE_HW, (r"np\.zeros\(\(cv\.h, cv\.w\)", r"np.zeros((cv.R * cv.h, cv.R * cv.w)"),
                      (r"px, py = xs \+ 0\.5, ys \+ 0\.5", r"px, py = (xs + 0.5) / cv.R, (ys + 0.5) / cv.R")],
    "boss_e_pyrrhax": [_FINE_HW, (r"px, py = xs \+ 0\.5, ys \+ 0\.5", r"px, py = (xs + 0.5) / cv.R, (ys + 0.5) / cv.R"),
                       (r"def _dilate\(m, n=1\):\n    out = m.copy\(\)\n    for _ in range\(n\):",
                        r"def _dilate(m, n=1):\n    out = m.copy()\n    for _ in range(n * max(1, m.shape[0] // H)):")],
}


def patch_module(name, src):
    for old, new in PATCHES.get(name, []):
        assert src.count(old) == 1, (name, old)
        src = src.replace(old, new)
    for rx, rep in RX.get(name, []):
        src = re.sub(rx, rep, src)
    return src


def fix_source(src):
    """Every line through fix_line; in a function named `pack` (the sheets' assembly), the frame sizes of the sheet
    and of its slices are the fine ones (H, W, fh, fw -> _x4d(…))."""
    out, in_pack, indent = [], False, 0
    for l in src.split("\n"):
        s = l.lstrip()
        if s.startswith("def "):
            in_pack, indent = s.startswith("def pack("), len(l) - len(s)
        elif in_pack and s and len(l) - len(s) <= indent and not s.startswith(("#", ")")):
            in_pack = False
        if in_pack and ("np.zeros(" in l or s.startswith("img[")):
            l = PACK_DIM.sub(lambda g: "_x4d(%s)" % g.group(1), l)
        out.append(fix_line(l))
    return "\n".join(out)


def _x4_px(a):
    import fine_ops
    if fine_ops.K > 1 and isinstance(a, np.ndarray) and a.ndim == 3:
        return fine_ops.View(a)
    return a


def _x4d(v):
    import fine_ops
    return v * fine_ops.K if fine_ops.K > 1 else v


def _x4R():
    """Samples a side of an original pixel in raster.Canvas (SCALE × SS)."""
    import raster
    return raster.Canvas.SCALE * raster.Canvas.SS


def _x4r(v):
    import fine_ops
    if fine_ops.K > 1:
        return int(v) * fine_ops.K
    return v


def _x4a1(f):
    """The original-pixel opacity mask of the frame f (any opaque sample)."""
    import fine_ops
    k = fine_ops.K
    if k <= 1:
        return f[:, :, 3] > 0
    h, w = f.shape[0] // k, f.shape[1] // k
    return f[:h * k, :w * k, 3].reshape(h, k, w, k).max(axis=(1, 3)) > 0


def _x4alpha1(f):
    """The original's own opacity mask of f, recorded by the ×1 pass (fine_ops.alpha1)."""
    import fine_ops
    return fine_ops.alpha1(f)


def _x4up(m):
    """An original-pixel mask (or field) spread over the fine frame's samples."""
    import fine_ops
    k = fine_ops.K
    if k <= 1:
        return m
    return np.repeat(np.repeat(m, k, axis=0), k, axis=1)


def _x4lab(xs, ys, seeds, k, axis=1):
    """The nearest seed of each sample (xs, ys: fine indices; seeds in original pixels), in chunks (memory)."""
    out = np.empty(len(xs), np.int64)
    for a in range(0, len(xs), 20000):
        px = (xs[a:a + 20000, None] + 0.5) / k
        py = (ys[a:a + 20000, None] + 0.5) / k
        out[a:a + 20000] = np.argmin((px - seeds[None, :, 0]) ** 2 + (py - seeds[None, :, 1]) ** 2, axis=axis)
    return out


class _Loader(importlib.machinery.SourceFileLoader):
    def source_to_code(self, data, path, *, _optimize=-1):
        src = fix_source(patch_module(self.name, data.decode("utf-8")))
        return compile(src, path, "exec", dont_inherit=True, optimize=_optimize)

    def exec_module(self, module):
        module._x4_px = _x4_px
        module._x4r = _x4r
        module._x4d = _x4d
        module._x4R = _x4R
        module._x4a1 = _x4a1
        module._x4up = _x4up
        module._x4alpha1 = _x4alpha1
        module._x4lab = _x4lab
        super().exec_module(module)


class _Finder(importlib.abc.MetaPathFinder):
    def __init__(self, names, dirs):
        self.names, self.dirs = names, dirs

    def find_spec(self, fullname, path=None, target=None):
        if not any(re.fullmatch(n, fullname) for n in self.names):
            return None
        for d in self.dirs:
            p = os.path.join(d, fullname + ".py")
            if os.path.exists(p):
                return importlib.util.spec_from_file_location(fullname, p, loader=_Loader(fullname, p))
        return None


def install(names, dirs):
    """Modules whose name fully matches one of `names` (regular expressions) are imported fixed, from `dirs`."""
    sys.dont_write_bytecode = True
    sys.meta_path.insert(0, _Finder(names, dirs))


if __name__ == "__main__":  # print the lines a module would get changed
    for p in sys.argv[1:]:
        name = os.path.splitext(os.path.basename(p))[0]
        old = open(p, encoding="utf-8").read().split("\n")
        new = fix_source(patch_module(name, "\n".join(old))).split("\n")
        assert len(old) == len(new), "a patch changes the line count of " + name
        for i, (l, n) in enumerate(zip(old, new), 1):
            if n != l:
                print("%s:%d\n  - %s\n  + %s" % (os.path.basename(p), i, l.strip(), n.strip()))
