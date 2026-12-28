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
ROWS_FROM = re.compile(r"(?<![\w.\]])(" + FRAMES + r")\[(" + IDX + r"):\](\s*=)")
ROWS_TO = re.compile(r"(?<![\w.\]])(" + FRAMES + r")\[:(" + IDX + r")\](\s*=)")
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
    out = ROWS_FROM.sub(lambda g: "%s[_x4r(%s):]%s" % g.groups(), out)
    out = ROWS_TO.sub(lambda g: "%s[:_x4r(%s)]%s" % g.groups(), out)
    out = SHAPE.sub(lambda g: "%s_x4_px(%s).shape[:2]" % g.groups(), out)
    out = ZEROS.sub(lambda g: g.group(0) if "shape" in g.group(0) else "np.zeros((_x4d(%s), _x4d(%s), 4)" % g.groups(), out)
    if "_x4_px(" in out:  # bounds checked on the same line: in original pixels too
        out = DIM.sub(lambda g: "_x4_px(%s).shape[%s]" % g.groups(), out)
    return out + rest


PACK_DIM = re.compile(r"(?<![\w.])(H|W|fh|fw)(?![\w(])")


# Lines of one module that no general rule covers, fixed by hand: (old text, new text), each found exactly once.
PATCHES = {
    "boss_d_singularis": [
        ("X = np.arange(W, dtype=np.float32)[None, :] + 0.5", "X = (np.arange(_x4R() * W, dtype=np.float32)[None, :] + 0.5) / _x4R()"),
        ("Y = np.arange(H, dtype=np.float32)[:, None] + 0.5", "Y = (np.arange(_x4R() * H, dtype=np.float32)[:, None] + 0.5) / _x4R()"),
    ],
}


def patch_module(name, src):
    for old, new in PATCHES.get(name, []):
        assert src.count(old) == 1, (name, old)
        src = src.replace(old, new)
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


class _Loader(importlib.machinery.SourceFileLoader):
    def source_to_code(self, data, path, *, _optimize=-1):
        src = fix_source(patch_module(self.name, data.decode("utf-8")))
        return compile(src, path, "exec", dont_inherit=True, optimize=_optimize)

    def exec_module(self, module):
        module._x4_px = _x4_px
        module._x4r = _x4r
        module._x4d = _x4d
        module._x4R = _x4R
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
        for i, l in enumerate(open(p, encoding="utf-8").read().split("\n"), 1):
            n = fix_line(l)
            if n != l:
                print("%s:%d\n  - %s\n  + %s" % (os.path.basename(p), i, l.strip(), n.strip()))
