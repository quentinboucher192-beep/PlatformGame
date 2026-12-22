"""Outremonde: the sheets of every creature of the bestiary.

Each creature is one script, tools/assetgen/characters/outremonde_<id>.py, which registers itself
(outremonde_common.emit) and builds alone. This one imports them all (every outremonde_*.py of this folder but
itself and outremonde_common) and rebuilds the registered creatures, all or the ids given:

    python3 tools/assetgen/characters/outremonde_sheets.py [id ...]
        assets/sprites/enemies/<id>.png and assets/animations/<id>.json (--assets DIR: under DIR instead)
    python3 tools/assetgen/characters/outremonde_sheets.py --scale 4 --out DIR [id ...]
        the xK versions (docs/ASSET_SPEC.md section 22): only DIR/sprites/enemies/<id>.png, no JSON, never in assets/
    --contact DIR: also a contact sheet DIR/<id>.png of each

With no creature registered it does nothing and says so. Deterministic."""
import glob
import importlib
import os
import sys
import traceback

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import outremonde_common as om  # noqa: E402


def load():
    """Imports the creature scripts (each one registers itself). Returns those that could not be imported: one
    broken script must not stop the others."""
    broken = []
    for path in sorted(glob.glob(os.path.join(HERE, "outremonde_*.py"))):
        name = os.path.splitext(os.path.basename(path))[0]
        if name in ("outremonde_common", "outremonde_sheets"):
            continue
        try:
            importlib.import_module(name)
        except Exception:  # noqa: BLE001
            traceback.print_exc()
            broken.append(name)
    return broken


def build(only=None):
    """Writes the x1 sheets (all, or those of `only`); hitparts.py can call it in label mode."""
    load()
    return om.build(only)


def build_fine(scale, out, only=None):
    """The x`scale` versions under `out`, at the sheets' paths; nothing under assets/."""
    load()
    return om.build(only, scale, out)


if __name__ == "__main__":
    broken = load()
    om.cli()
    if broken:
        om.fail("could not import %s (the others were built)" % ", ".join(broken))
