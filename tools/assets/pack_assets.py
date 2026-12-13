#!/usr/bin/env python3
"""Paquet des assets du site de gestion : pack.bin + manifest.json (docs/ASSET_PACK.md).

Le site de gestion (serveur Cosmic Online) montre les assets installés du jeu : l'arborescence
d'ADMINISTRATION › Assets, une vignette de chaque image et animation, ce qui utilise chaque fichier,
et le téléchargement des fichiers (un ZIP « stocké » que le serveur écrit avec le CRC-32 du manifeste).
Ce script assemble ce que la publication d'une version envoie au serveur :

  · pack.bin       chaque fichier du catalogue, dans l'ordre du catalogue, mis bout à bout, puis les
                   vignettes (PNG 96 × 96 transparents, une seule fois chacune) ;
  · manifest.json  « cosmic.asset_pack » version 1 : les dossiers (ordre de l'arbre), chaque asset avec
                   sa place dans pack.bin (offset, length), son SHA-256, son CRC-32 (zlib), ses
                   mesures, ses utilisations, sa vignette et « locked » (2.149 : la raison pour laquelle
                   le site ne peut jamais le remplacer, sinon null) ;
  · pack.json      {sha256, bytes, assets, gameVersion} pour le script de publication.

Le catalogue vient du jeu lui-même (le même qu'ADMINISTRATION › Assets) :

    SDL_VIDEODRIVER=offscreen CosmicPlatformer --headless --asset-catalog catalog.json
    python3 tools/assets/pack_assets.py --catalog catalog.json --assets assets \\
        --game-version 2.148.0 --out-dir /tmp/pack
    python3 tools/assets/pack_assets.py --check /tmp/pack

Mêmes entrées ⇒ mêmes octets (pack.bin, manifest.json, pack.json) : ordre fixe des champs et des
fichiers, PNG écrits ici (IHDR, IDAT, IEND seulement : ni date ni texte), zlib niveau 9.

Vignettes : une planche d'animation (un PNG décrit par une animation de assets/animations) donne la
PREMIÈRE IMAGE de son premier clip (« idle » s'il existe, sinon le premier dans l'ordre de la planche :
rangée, puis colonne — la même image que la vignette du jeu ; entièrement transparente, la première image
visible qui suit), découpée à sa boîte opaque ; le pixel art
est agrandi d'un facteur entier au plus proche voisin (réduit en douceur s'il dépasse 96 px) ; une autre
image est ajustée dans 96 × 96 ; une animation reprend la vignette de sa propre première image (les
mêmes octets que sa planche quand c'est la même image) ; sons, musiques, polices, données : null.

Dépendances : Python 3 et Pillow (déjà utilisé par les outils du dépôt).
"""
import argparse
import hashlib
import io
import json
import os
import struct
import sys
import time
import zlib

try:
    from PIL import Image
except ImportError:  # pragma: no cover
    sys.stderr.write("pack_assets.py : Pillow est nécessaire (pip install Pillow)\n")
    sys.exit(2)

FORMAT = "cosmic.asset_pack"
FORMAT_VERSION = 1
CATALOG_FORMAT = "cosmic.asset_catalog"
THUMB = 96
CHUNK = 1 << 20
TYPES = ("image", "animation", "sound", "music", "font", "data", "text", "other")
TEXT_EXTS = (".txt", ".md")


class PackError(Exception):
    pass


# ----------------------------------------------------------------------------------- PNG

def _chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)


def encode_png(img):
    """RGBA 8 bits, filtre « None » sur chaque ligne, zlib niveau 9 : rien d'autre que IHDR, IDAT, IEND."""
    img = img.convert("RGBA")
    w, h = img.size
    raw = img.tobytes()
    stride = w * 4
    rows = bytearray()
    for y in range(h):
        rows.append(0)
        rows += raw[y * stride:(y + 1) * stride]
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + _chunk(b"IHDR", ihdr) + _chunk(b"IDAT", zlib.compress(bytes(rows), 9))
            + _chunk(b"IEND", b""))


# ----------------------------------------------------------------------------- thumbnails

def pixel_art(path):
    """Comme le jeu (ui/widgets/AssetPreview.cpp, pixelArtOf) : peintures et photos lissées, le reste net."""
    return not (path.startswith("stories/") or path.startswith("online/") or path.startswith("ui/planets/"))


def frame_order(anim):
    """Les images de la planche dans l'ordre où la vignette les essaie : le premier clip (« idle », sinon le premier
    par rangée, colonne, nom — comme la vignette du jeu), image par image, puis les autres clips dans cet ordre."""
    fw = max(1, int(anim.get("frameWidth", 16) or 16))
    fh = max(1, int(anim.get("frameHeight", 16) or 16))
    clips = anim.get("clips") if isinstance(anim.get("clips"), dict) else {}
    ordered = []
    for name in sorted(clips):
        c = clips[name]
        if isinstance(c, dict):
            ordered.append(((0 if name == "idle" else 1, int(c.get("row", 0) or 0), int(c.get("start", 0) or 0), name), c))
    ordered.sort(key=lambda kc: kc[0])
    rects = []
    for _key, c in ordered:
        row, start = int(c.get("row", 0) or 0), int(c.get("start", 0) or 0)
        for i in range(max(1, int(c.get("count", 1) or 1))):
            rects.append(((start + i) * fw, row * fh, fw, fh))
    return rects or [(0, 0, fw, fh)]


def fit(img, pixel):
    """L'image ramenée dans 96 × 96 : pixel art agrandi d'un facteur entier (plus proche voisin), sinon lissé."""
    w, h = img.size
    m = max(w, h)
    if pixel and m <= THUMB:
        k = max(1, THUMB // m)
        return img.resize((w * k, h * k), Image.NEAREST) if k > 1 else img
    if m == THUMB:
        return img
    s = THUMB / float(m)
    return img.resize((max(1, min(THUMB, round(w * s))), max(1, min(THUMB, round(h * s)))), Image.LANCZOS)


def centred(img):
    canvas = Image.new("RGBA", (THUMB, THUMB), (0, 0, 0, 0))
    w, h = img.size
    canvas.paste(img, ((THUMB - w) // 2, (THUMB - h) // 2))
    return canvas


def sheet_thumb(sheet_file, anim, path):
    with Image.open(sheet_file) as src:
        img = src.convert("RGBA")
    # La première image ; entièrement transparente (une apparition en fondu), la première image visible après elle.
    chosen = None
    for x, y, w, h in frame_order(anim):
        if x >= img.width or y >= img.height:
            continue
        frame = img.crop((x, y, min(img.width, x + w), min(img.height, y + h)))
        box = frame.getchannel("A").getbbox()
        if box:
            chosen = frame.crop(box)
            break
        if chosen is None:
            chosen = frame
    if chosen is None:  # une planche plus petite que sa première image : son coin
        x, y, w, h = frame_order(anim)[0]
        chosen = img.crop((0, 0, min(img.width, w), min(img.height, h)))
    return encode_png(centred(fit(chosen, pixel_art(path))))


def image_thumb(file, path):
    with Image.open(file) as src:
        img = src.convert("RGBA")
    return encode_png(centred(fit(img, pixel_art(path))))


# ----------------------------------------------------------------------------------- pack

def manifest_type(entry):
    t = entry.get("type", "data")
    if t not in ("image", "animation", "sound", "music", "font", "data"):
        return "other"
    if t == "data":
        ext = os.path.splitext(entry["path"])[1].lower()
        if ext in TEXT_EXTS:
            return "text"
        if ext != ".json":
            return "other"
    return t


def load_catalog(path):
    with open(path, "rb") as f:
        cat = json.loads(f.read().decode("utf-8"))
    if not isinstance(cat, dict) or cat.get("format") != CATALOG_FORMAT or cat.get("formatVersion") != 1:
        raise PackError("%s n'est pas un catalogue « %s » version 1 (CosmicPlatformer --asset-catalog)" % (path, CATALOG_FORMAT))
    return cat


def list_files(root):
    out = set()
    for base, _dirs, files in os.walk(root):
        for name in files:
            out.add(os.path.relpath(os.path.join(base, name), root).replace(os.sep, "/"))
    return out


def sheet_animations(assets):
    """Planche → l'animation qui donne sa vignette : celle du même nom, sinon la première par chemin."""
    by_sheet = {}
    for a in assets:
        if a.get("type") == "animation" and a.get("sheet"):
            by_sheet.setdefault(a["sheet"], []).append(a["path"])
    chosen = {}
    for sheet, anims in by_sheet.items():
        stem = os.path.splitext(os.path.basename(sheet))[0]
        same = [p for p in anims if os.path.splitext(os.path.basename(p))[0] == stem]
        chosen[sheet] = sorted(same)[0] if same else sorted(anims)[0]
    return chosen


def build(catalog_path, assets_dir, game_version, out_dir, quiet=False):
    t0 = time.time()
    cat = load_catalog(catalog_path)
    if cat.get("gameVersion") != game_version:
        raise PackError("le catalogue est celui de la version %s, pas de la %s : refaire le catalogue avec le jeu de cette version"
                        % (cat.get("gameVersion"), game_version))
    folders = cat.get("folders") or []
    assets = cat.get("assets") or []
    if not folders or not assets:
        raise PackError("catalogue vide")

    # Le catalogue doit décrire exactement le dossier des assets (sinon : un catalogue d'une autre version).
    on_disk = list_files(assets_dir)
    catalogued = [a["path"] for a in assets]
    if len(set(catalogued)) != len(catalogued):
        raise PackError("le catalogue nomme deux fois le même fichier")
    missing = sorted(set(catalogued) - on_disk)
    extra = sorted(on_disk - set(catalogued))
    if missing or extra:
        lines = ["absent du dossier : " + p for p in missing[:10]] + ["absent du catalogue : " + p for p in extra[:10]]
        raise PackError("le catalogue ne correspond pas à %s (%d absents, %d en trop) :\n  %s"
                        % (assets_dir, len(missing), len(extra), "\n  ".join(lines)))

    by_path = {a["path"]: a for a in assets}
    anim_of_sheet = sheet_animations(assets)
    anim_json = {}

    def animation(path):
        if path not in anim_json:
            with open(os.path.join(assets_dir, path), "rb") as f:
                j = json.loads(f.read().decode("utf-8"))
            anim_json[path] = j if isinstance(j, dict) else {}
        return anim_json[path]

    os.makedirs(out_dir, exist_ok=True)
    pack_path = os.path.join(out_dir, "pack.bin")
    pack_sha = hashlib.sha256()
    offset = 0
    entries = []
    with open(pack_path, "wb") as pack:
        # 1. Les fichiers, dans l'ordre du catalogue.
        for a in assets:
            path = a["path"]
            sha = hashlib.sha256()
            crc = 0
            length = 0
            with open(os.path.join(assets_dir, path), "rb") as f:
                while True:
                    block = f.read(CHUNK)
                    if not block:
                        break
                    sha.update(block)
                    crc = zlib.crc32(block, crc)
                    pack_sha.update(block)
                    pack.write(block)
                    length += len(block)
            if length != a.get("bytes"):
                raise PackError("%s : %d octets sur le disque, %s dans le catalogue" % (path, length, a.get("bytes")))
            entries.append({"entry": a, "sha256": sha.hexdigest(), "crc32": crc & 0xFFFFFFFF, "offset": offset, "length": length})
            offset += length

        # 2. Les vignettes, chacune une fois (mêmes octets : même place).
        thumbs = {}  # octets du PNG → {offset, length}
        made = 0

        def place(png):
            nonlocal offset
            key = hashlib.sha256(png).digest()
            if key not in thumbs:
                thumbs[key] = {"offset": offset, "length": len(png), "width": THUMB, "height": THUMB}
                pack_sha.update(png)
                pack.write(png)
                offset += len(png)
            return dict(thumbs[key])

        for e in entries:
            a = e["entry"]
            path = a["path"]
            png = None
            try:
                if a["type"] == "image" and path.lower().endswith(".png") and path in anim_of_sheet:
                    png = sheet_thumb(os.path.join(assets_dir, path), animation(anim_of_sheet[path]), path)
                elif a["type"] == "image":
                    png = image_thumb(os.path.join(assets_dir, path), path)
                elif a["type"] == "animation" and a.get("sheet") in by_path:
                    sheet = a["sheet"]
                    png = sheet_thumb(os.path.join(assets_dir, sheet), animation(path), sheet)
            except (OSError, ValueError, KeyError) as err:
                raise PackError("%s : vignette impossible (%s)" % (path, err))
            e["thumb"] = place(png) if png is not None else None
            made += png is not None

    manifest_folders = []
    for f in folders:
        if f.get("parent") is None:  # la racine « Tous les assets » : le manifeste en part
            continue
        manifest_folders.append({
            "id": f["key"],
            "name": f["name"],
            "parent": f["parent"],
            "order": f["order"],
            "count": f["count"],
            "bytes": f["bytes"],
        })
    manifest_assets = []
    for e in entries:
        a = e["entry"]
        manifest_assets.append({
            "path": a["path"],
            "name": a["name"],
            "folder": a["folder"],
            "type": manifest_type(a),
            "bytes": e["length"],
            "sha256": e["sha256"],
            "crc32": e["crc32"],
            "offset": e["offset"],
            "length": e["length"],
            "width": a.get("width", 0),
            "height": a.get("height", 0),
            "sheet": a.get("sheet", ""),
            "frames": a.get("frames", 0),
            "clips": [{"name": c["name"], "frames": c["frames"], "seconds": c["seconds"], "loop": c["loop"]} for c in a.get("clips", [])],
            "durationMs": a.get("durationMs", 0),
            "uses": [{"kind": u["kind"], "name": u["name"], "count": u["count"]} for u in a.get("uses", [])],
            "unused": bool(a.get("unused", False)),
            # 2.149 (docs/ASSET_OVERRIDES.md) : une image que le site de gestion ne remplace jamais, et pourquoi
            # (« simulation », « data ») ; null pour les autres. Le serveur refuse un remplacement, le jeu l'ignore.
            "locked": a.get("locked") if isinstance(a.get("locked"), str) and a.get("locked") else None,
            "thumb": e["thumb"],
        })
    sha_hex = pack_sha.hexdigest()
    manifest = {
        "format": FORMAT,
        "formatVersion": FORMAT_VERSION,
        "gameVersion": game_version,
        "packSha256": sha_hex,
        "packBytes": offset,
        "folders": manifest_folders,
        "assets": manifest_assets,
    }
    write_json(os.path.join(out_dir, "manifest.json"), manifest)
    summary = {"sha256": sha_hex, "bytes": offset, "assets": len(manifest_assets), "gameVersion": game_version}
    write_json(os.path.join(out_dir, "pack.json"), summary)
    if not quiet:
        print("pack.bin : sha256 %s" % sha_hex)
        print("pack.bin : %d octets (%.1f Mo), %d assets, %d vignettes (%d distinctes), %d dossiers"
              % (offset, offset / 1048576.0, len(manifest_assets), made, len(thumbs), len(manifest_folders)))
        print("écrit dans %s en %.1f s" % (out_dir, time.time() - t0))
    return summary


def write_json(path, obj):
    data = json.dumps(obj, ensure_ascii=False, separators=(",", ":")) + "\n"
    with open(path, "wb") as f:
        f.write(data.encode("utf-8"))


# ---------------------------------------------------------------------------------- check

def check(out_dir, quiet=False):
    """Relit pack.bin et vérifie chaque place, SHA-256, CRC-32 et vignette du manifeste. Retourne les erreurs."""
    errors = []
    try:
        with open(os.path.join(out_dir, "manifest.json"), "rb") as f:
            m = json.loads(f.read().decode("utf-8"))
    except (OSError, ValueError) as err:
        return ["manifest.json illisible : %s" % err]
    if m.get("format") != FORMAT or m.get("formatVersion") != FORMAT_VERSION:
        return ["manifest.json n'est pas un « %s » version %d" % (FORMAT, FORMAT_VERSION)]
    pack_path = os.path.join(out_dir, "pack.bin")
    try:
        size = os.path.getsize(pack_path)
    except OSError as err:
        return ["pack.bin illisible : %s" % err]
    if size != m.get("packBytes"):
        errors.append("pack.bin : %d octets, le manifeste en annonce %s" % (size, m.get("packBytes")))

    # Les dossiers : clés uniques, chaque parent avant ses enfants.
    seen = set()
    for f in m.get("folders", []):
        if f.get("id") in seen or not f.get("id"):
            errors.append("dossier en double ou sans clé : %r" % f.get("id"))
        if f.get("parent") != "" and f.get("parent") not in seen:
            errors.append("dossier %s avant son parent %s" % (f.get("id"), f.get("parent")))
        seen.add(f.get("id"))

    with open(pack_path, "rb") as pack:
        whole = hashlib.sha256()
        while True:
            block = pack.read(CHUNK)
            if not block:
                break
            whole.update(block)
        if whole.hexdigest() != m.get("packSha256"):
            errors.append("pack.bin : SHA-256 %s, le manifeste dit %s" % (whole.hexdigest(), m.get("packSha256")))

        expected = 0
        files_end = 0
        checked_thumbs = {}
        for a in m.get("assets", []):
            path = a.get("path")
            if a.get("type") not in TYPES:
                errors.append("%s : type inconnu %r" % (path, a.get("type")))
            if a.get("folder") not in seen and a.get("folder") != "":
                errors.append("%s : dossier inconnu %r" % (path, a.get("folder")))
            off, length = a.get("offset"), a.get("length")
            if not isinstance(off, int) or not isinstance(length, int) or off < 0 or length < 0 or off + length > size:
                errors.append("%s : place hors du paquet (%r, %r)" % (path, off, length))
                continue
            if off != expected:
                errors.append("%s : à l'octet %d, attendu à %d (fichiers bout à bout dans l'ordre)" % (path, off, expected))
            if length != a.get("bytes"):
                errors.append("%s : %d octets dans le paquet, %s annoncés" % (path, length, a.get("bytes")))
            expected = off + length
            files_end = max(files_end, expected)
            pack.seek(off)
            sha = hashlib.sha256()
            crc = 0
            left = length
            while left > 0:
                block = pack.read(min(CHUNK, left))
                if not block:
                    break
                sha.update(block)
                crc = zlib.crc32(block, crc)
                left -= len(block)
            if left:
                errors.append("%s : paquet tronqué" % path)
            if sha.hexdigest() != a.get("sha256"):
                errors.append("%s : SHA-256 différent" % path)
            if (crc & 0xFFFFFFFF) != a.get("crc32"):
                errors.append("%s : CRC-32 différent" % path)

        paths = set(a.get("path") for a in m.get("assets", []))
        for a in m.get("assets", []):
            path = a.get("path")
            t = a.get("thumb")
            # Une image a toujours sa vignette ; une animation aussi quand sa planche est dans le paquet.
            may = a.get("type") in ("image", "animation")
            wants = a.get("type") == "image" or (a.get("type") == "animation" and a.get("sheet") in paths)
            if t is None:
                if wants:
                    errors.append("%s : sans vignette" % path)
                continue
            if not may:
                errors.append("%s : vignette pour un %s" % (path, a.get("type")))
            off, length = t.get("offset"), t.get("length")
            if not isinstance(off, int) or not isinstance(length, int) or off < files_end or length <= 0 or off + length > size:
                errors.append("%s : vignette hors de la zone des vignettes (%r, %r)" % (path, off, length))
                continue
            key = (off, length)
            if key not in checked_thumbs:
                pack.seek(off)
                png = pack.read(length)
                problem = None
                if not png.startswith(b"\x89PNG\r\n\x1a\n"):
                    problem = "pas un PNG"
                else:
                    try:
                        with Image.open(io.BytesIO(png)) as im:
                            im.load()
                            if im.size != (t.get("width"), t.get("height")) or im.size != (THUMB, THUMB):
                                problem = "taille %dx%d" % im.size
                            elif im.mode != "RGBA":
                                problem = "mode %s" % im.mode
                    except (OSError, ValueError) as err:
                        problem = "illisible (%s)" % err
                checked_thumbs[key] = problem
            if checked_thumbs[key]:
                errors.append("%s : vignette %s" % (path, checked_thumbs[key]))

    summary_path = os.path.join(out_dir, "pack.json")
    if os.path.exists(summary_path):
        with open(summary_path, "rb") as f:
            s = json.loads(f.read().decode("utf-8"))
        if s != {"sha256": m.get("packSha256"), "bytes": m.get("packBytes"), "assets": len(m.get("assets", [])), "gameVersion": m.get("gameVersion")}:
            errors.append("pack.json ne correspond pas au manifeste")
    if not quiet:
        if errors:
            for e in errors[:50]:
                print("ERREUR " + e)
            if len(errors) > 50:
                print("… et %d autres erreurs" % (len(errors) - 50))
        else:
            print("pack.bin vérifié : sha256 %s, %d octets, %d assets, %d vignettes distinctes"
                  % (m.get("packSha256"), size, len(m.get("assets", [])), len(checked_thumbs)))
    return errors


def main(argv=None):
    ap = argparse.ArgumentParser(description="Paquet des assets du site de gestion (docs/ASSET_PACK.md).")
    ap.add_argument("--catalog", help="catalogue écrit par CosmicPlatformer --headless --asset-catalog")
    ap.add_argument("--assets", help="dossier assets/ du jeu (celui du catalogue)")
    ap.add_argument("--game-version", help="version du jeu (doit être celle du catalogue)")
    ap.add_argument("--out-dir", help="dossier où écrire pack.bin, manifest.json et pack.json")
    ap.add_argument("--check", metavar="DIR", help="vérifie un paquet déjà écrit (code de sortie 1 au moindre écart)")
    args = ap.parse_args(argv)
    if args.check:
        return 1 if check(args.check) else 0
    if not (args.catalog and args.assets and args.game_version and args.out_dir):
        ap.error("--catalog, --assets, --game-version et --out-dir sont nécessaires (ou --check DIR)")
    try:
        build(args.catalog, args.assets, args.game_version, args.out_dir)
    except PackError as err:
        sys.stderr.write("pack_assets.py : %s\n" % err)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
