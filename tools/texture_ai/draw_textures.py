#!/usr/bin/env python3
"""Faire dessiner une texture du jeu par Claude, en vectoriel (SVG), et la proposer sur le site de gestion.

    python3 tools/texture_ai/draw_textures.py ui/icons_medals.png --scale 4 --cell 32x32
    python3 tools/texture_ai/draw_textures.py ui/icons_medals.png --scale 4 --cell 32x32 --propose

Deux clés, chacune pour son rôle (docs/IA_IMAGES.md § 9) :
  * la clé Cosmic (site de gestion › Clés API et outil, droits « Lire » et « Proposer ») : la fiche de la
    texture (GET /api/v1/site/assets/template) et l'envoi de la proposition (POST /api/v1/site/assets/upload) ;
    variable COSMIC_ASSETS_KEY, ou ajoutée par le proxy de l'environnement (secret réseau de l'hôte du serveur) ;
  * la clé Claude (Claude Console) : les dessins ; variable COSMIC_CLAUDE_KEY, sinon ANTHROPIC_API_KEY (une
    session Claude Code dans le cloud ne transmet pas ANTHROPIC_API_KEY aux commandes : COSMIC_CLAUDE_KEY y arrive).

Pour chaque case de la planche (une icône, une image d'animation) : Claude voit l'original et sa palette, écrit un
SVG, l'outil le convertit en PNG à la taille exacte (raster.cjs, Chromium de Playwright), le montre à Claude qui
le corrige ou le valide (--review), puis la planche entière est assemblée et vérifiée. Rien n'est publié : une
proposition s'essaie dans son jeu et se publie sur le site, par un humain.
"""
from __future__ import annotations

import argparse
import base64
import io
import json
import os
import re
import subprocess
import sys
import tempfile
import urllib.error
import urllib.parse
import urllib.request
import zipfile
from pathlib import Path

try:
    from PIL import Image
except ImportError:  # pragma: no cover - message pour l'utilisateur
    sys.exit("Il manque Pillow : pip install pillow")

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent

# Prix en dollars par million de jetons (entrée, sortie, lecture du cache, écriture du cache) : une estimation,
# la facture réelle est dans la Claude Console.
# The Claude key: a name of its own first (a Claude Code session in the cloud keeps ANTHROPIC_API_KEY for itself).
CLAUDE_KEY_VARS = ("COSMIC_CLAUDE_KEY", "ANTHROPIC_API_KEY")
PRICES = {
    "claude-opus-5-5": (4.0, 20.0, 0.20, 5.0),
    "claude-sonnet-5-5": (2.0, 10.0, 0.10, 2.5),
    "claude-haiku-5-5": (0.10, 0.50, 0.01, 0.125),
}
# Repli côté serveur quand le modèle refuse une demande (pas de repli pour Haiku 5.5).
FALLBACK_MODELS = {"claude-opus-5-5", "claude-sonnet-5-5"}

SYSTEM = """You draw replacement textures for "Cosmic Platformer", a 2D side-scrolling platformer, as SVG.

STYLE — "Cosmic Platformer HD" (keep exactly this style for every image):
- Clean, smooth 2D game art, crisp vector-like shapes with sharp anti-aliased edges. NOT pixel art: no square
  pixels, no dithering.
- Flat colour areas with 2-3 tone cel shading and soft glows; gradients only for light and glow.
- Clean dark outline (#0b0f1e or a darker shade of the local colour), the same weight on every image of a sheet.
  Glowing parts have no outline on their lit side.
- Light comes from the top-left; shadows toward the bottom-right.
- Mood: alien worlds at dusk, ancient technological ruins, bioluminescent glows (cyan, violet, amber).
- Keep the original's composition, silhouette, colours and meaning: same subject, same place in the frame, same
  anchor (feet on the same row for characters), readable when shrunk to the original size.

SVG RULES (the file is checked and rejected otherwise):
- One <svg> element with xmlns="http://www.w3.org/2000/svg" and viewBox="0 0 W H" where W x H is the frame size
  in ORIGINAL pixels given in the request; nothing drawn outside the viewBox.
- Only shapes, paths, gradients, filters (feGaussianBlur for glows), <g>, <use>, <defs>, <clipPath>, <mask>.
- No <image>, no <text>, no <script>, no <foreignObject>, no event attributes, no external or data: references.
- Transparent background: draw no full-frame background rectangle unless the original has one.
- Reply with the SVG only, in a single ```svg code block."""

REVIEW = """Above: left, the ORIGINAL frame (enlarged); right, YOUR SVG rendered at the final size, on a dark grey
background so transparency shows. Compare them: same subject, composition and anchor, colours from the palette,
clean outline, readable, nothing cut at the edges. If it is good, reply exactly OK. Otherwise reply with the
corrected SVG only, in a single ```svg code block."""

FORBIDDEN = re.compile(r"<\s*(script|image|foreignObject|text|iframe|audio|video|animate\w*|set)\b|\bon\w+\s*=|"
                       r"(?:xlink:)?href\s*=\s*[\"'](?!#)|url\(\s*[\"']?(?!#)", re.I)


def die(msg: str, code: int = 1) -> None:
    print(msg, file=sys.stderr)
    sys.exit(code)


def server_url(arg: str | None) -> str:
    if arg:
        return arg.rstrip("/")
    if os.environ.get("COSMIC_ONLINE_URL"):
        return os.environ["COSMIC_ONLINE_URL"].rstrip("/")
    cfg = json.loads((ROOT / "data/online/config.json").read_text(encoding="utf-8"))
    return cfg["servers"][cfg["environment"]].rstrip("/")


def cosmic_request(server: str, method: str, route: str, body: bytes | None = None, ctype: str | None = None):
    """A request to the management site's API with the Cosmic key; returns (status, bytes)."""
    req = urllib.request.Request(server + route, data=body, method=method)
    key = os.environ.get("COSMIC_ASSETS_KEY", "").strip()
    if key:
        req.add_header("Authorization", "Bearer " + key)
    if ctype:
        req.add_header("Content-Type", ctype)
    req.add_header("User-Agent", "cosmic-texture-ai/1")
    try:
        with urllib.request.urlopen(req, timeout=120) as r:
            return r.status, r.read()
    except urllib.error.HTTPError as e:
        return e.code, e.read()


def api_error(status: int, data: bytes) -> str:
    try:
        err = json.loads(data).get("error", {})
        return f"{status} {err.get('code', '')} : {err.get('message', '')}".strip()
    except Exception:
        return f"{status} {data[:200]!r}"


def parse_grid(fiche_en: str, scale: int):
    """The frame size and grid of the fiche, in ORIGINAL pixels (None for a plain image)."""
    m = re.search(r"- Frames: (\d+) × (\d+) pixels", fiche_en)
    g = re.search(r"- Grid: (\d+) columns × (\d+) rows", fiche_en)
    if not (m and g):
        return None
    return int(m.group(1)) // scale, int(m.group(2)) // scale, int(g.group(1)), int(g.group(2))


def png_b64(img: Image.Image) -> str:
    buf = io.BytesIO()
    img.save(buf, "PNG")
    return base64.standard_b64encode(buf.getvalue()).decode()


def image_block(img: Image.Image) -> dict:
    return {"type": "image", "source": {"type": "base64", "media_type": "image/png", "data": png_b64(img)}}


def enlarge(img: Image.Image, target: int = 256) -> Image.Image:
    k = max(1, target // max(img.size))
    return img.resize((img.width * k, img.height * k), Image.NEAREST)


def extract_svg(text: str) -> str | None:
    m = re.search(r"```(?:svg|xml)?\s*(<svg[\s\S]*?</svg>)\s*```", text) or re.search(r"(<svg[\s\S]*?</svg>)", text)
    return m.group(1).strip() if m else None


def check_svg(svg: str, w: int, h: int) -> str | None:
    """Why the SVG is refused, or None."""
    if FORBIDDEN.search(svg):
        return "élément ou référence interdits (image, texte, script, lien externe…)"
    vb = re.search(r'viewBox\s*=\s*["\']\s*([-\d.]+)[ ,]+([-\d.]+)[ ,]+([-\d.]+)[ ,]+([-\d.]+)', svg)
    if not vb or [float(x) for x in vb.groups()] != [0, 0, w, h]:
        return f'viewBox différent de "0 0 {w} {h}"'
    if len(svg) > 200_000:
        return "SVG trop long"
    return None


def rasterise(jobs: list[dict]) -> None:
    with tempfile.NamedTemporaryFile("w", suffix=".json", delete=False) as f:
        json.dump(jobs, f)
    try:
        r = subprocess.run(["node", str(HERE / "raster.cjs"), f.name], capture_output=True, text=True)
        if r.returncode != 0:
            die("Conversion SVG → PNG impossible (node + Playwright) : " + (r.stderr or r.stdout).strip()[:500], 5)
    finally:
        os.unlink(f.name)


def on_dark(img: Image.Image) -> Image.Image:
    bg = Image.new("RGBA", img.size, (40, 44, 60, 255))
    bg.alpha_composite(img.convert("RGBA"))
    return bg


class Claude:
    def __init__(self, model: str, effort: str, budget: float):
        try:
            import anthropic
        except ImportError:
            die("Il manque le SDK de Claude : pip install anthropic", 5)
        self.key_var = next((v for v in CLAUDE_KEY_VARS if os.environ.get(v)), None)
        if not self.key_var:
            die("Clé Claude absente : ni COSMIC_CLAUDE_KEY ni ANTHROPIC_API_KEY (Claude Console) n'est définie. Dans une "
                "session Claude Code dans le cloud, range-la sous COSMIC_CLAUDE_KEY (ANTHROPIC_API_KEY n'y arrive pas "
                "aux commandes), puis ouvre une nouvelle session.", 3)
        self.anthropic = anthropic
        self.client = anthropic.Anthropic(api_key=os.environ[self.key_var])
        self.model, self.effort, self.budget = model, effort, budget
        self.spent = 0.0
        self.calls = 0

    def cost(self, usage) -> float:
        p_in, p_out, p_cr, p_cw = PRICES.get(self.model, PRICES["claude-opus-5-5"])
        return (usage.input_tokens * p_in + usage.output_tokens * p_out
                + (usage.cache_read_input_tokens or 0) * p_cr
                + (usage.cache_creation_input_tokens or 0) * p_cw) / 1e6

    def ask(self, messages: list) -> tuple[str, list]:
        """One turn; returns (text, assistant content to replay unchanged)."""
        if self.spent >= self.budget:
            die(f"Budget atteint ({self.spent:.2f} $ sur {self.budget:.2f} $) : arrêt avant un nouvel appel.", 6)
        kwargs = dict(model=self.model, max_tokens=24000, system=SYSTEM, messages=messages,
                      cache_control={"type": "ephemeral"}, output_config={"effort": self.effort})
        if self.model in FALLBACK_MODELS:
            kwargs.update(betas=["server-side-fallback-2026-07-01"], fallbacks="default")
        try:
            with self.client.beta.messages.stream(**kwargs) as stream:
                msg = stream.get_final_message()
        except self.anthropic.AuthenticationError:
            die(f"Clé Claude refusée ({self.key_var}) : vérifie-la dans la Claude Console.", 3)
        except self.anthropic.APIStatusError as e:
            die(f"Erreur de l'API Claude : {e.status_code} {e.message}", 4)
        except self.anthropic.APIConnectionError:
            die("API Claude injoignable.", 4)
        self.calls += 1
        self.spent += self.cost(msg.usage)
        if msg.stop_reason == "refusal":
            return "", msg.content
        text = "".join(b.text for b in msg.content if b.type == "text")
        return text, msg.content


def main() -> None:
    ap = argparse.ArgumentParser(description="Faire dessiner une texture par Claude (SVG) et la proposer sur le site.")
    ap.add_argument("path", help="chemin de la texture dans le paquet, ex. ui/icons_medals.png")
    ap.add_argument("--scale", type=int, choices=[1, 2, 4], default=4, help="échelle de la version dessinée (défaut 4)")
    ap.add_argument("--cell", help="taille d'une case en pixels de l'original, ex. 32x32 (planches sans animation)")
    ap.add_argument("--cells", help="seulement ces cases (numéros séparés par des virgules, de gauche à droite puis de haut en bas)")
    ap.add_argument("--model", default="claude-opus-5-5", choices=sorted(PRICES))
    ap.add_argument("--effort", default="medium", choices=["low", "medium", "high", "xhigh", "max"])
    ap.add_argument("--review", type=int, default=1, help="tours de vérification par case (défaut 1, 0 pour aucun)")
    ap.add_argument("--budget", type=float, default=5.0, help="dépense estimée maximale en dollars (défaut 5)")
    ap.add_argument("--out", help="dossier de sortie (défaut texture_ai_out/<nom>)")
    ap.add_argument("--server", help="adresse du serveur (défaut : celui du jeu, data/online/config.json)")
    ap.add_argument("--propose", action="store_true", help="envoyer la planche comme proposition sur le site")
    a = ap.parse_args()

    server = server_url(a.server)
    S = a.scale
    name = Path(a.path).stem
    out = Path(a.out) if a.out else Path.cwd() / "texture_ai_out" / name
    out.mkdir(parents=True, exist_ok=True)

    claude = Claude(a.model, a.effort, a.budget)   # la clé Claude d'abord : rien n'est téléchargé sans elle

    # 1. La fiche (clé Cosmic).
    q = urllib.parse.quote(a.path, safe="")
    status, data = cosmic_request(server, "GET", f"/api/v1/site/assets/template?path={q}" + (f"&scale={S}" if S > 1 else ""))
    if status in (401, 403):
        die("Clé Cosmic absente ou refusée : " + api_error(status, data), 3)
    if status != 200:
        die("Fiche impossible : " + api_error(status, data), 1)
    zf = zipfile.ZipFile(io.BytesIO(data))
    fiche = out / "fiche"
    zf.extractall(fiche)
    original = Image.open(fiche / "original.png").convert("RGBA")   # déjà à l'échelle S (agrandie)
    W, H = original.width // S, original.height // S                 # taille de l'original
    palette = (fiche / "palette.txt").read_text(encoding="utf-8") if (fiche / "palette.txt").exists() else ""
    fiche_en = (fiche / "fiche.en.md").read_text(encoding="utf-8")

    if a.cell:
        cw, ch = (int(x) for x in a.cell.lower().split("x"))
        cols, rows = W // cw, H // ch
    else:
        grid = parse_grid(fiche_en, S)
        cw, ch, cols, rows = grid if grid else (W, H, 1, 1)
    if cols < 1 or rows < 1:
        die(f"Case {cw}x{ch} plus grande que l'image {W}x{H}.", 2)
    wanted = {int(x) for x in a.cells.split(",")} if a.cells else None
    print(f"{a.path} : {W}x{H}, {cols}x{rows} cases de {cw}x{ch}, dessin à x{S} ({W*S}x{H*S}), modèle {a.model}")

    sheet = original.copy()   # les cases non redessinées gardent l'original (agrandi)
    reference_svgs: list[str] = []
    done = skipped = refused = 0

    for k in range(cols * rows):
        cx, cy = (k % cols) * cw, (k // cols) * ch
        box = (cx * S, cy * S, (cx + cw) * S, (cy + ch) * S)
        cell_orig = original.crop(box).resize((cw, ch), Image.NEAREST)
        if wanted is not None and k not in wanted:
            continue
        if cell_orig.getextrema()[3][1] == 0:
            skipped += 1
            continue   # case vide : elle reste transparente
        prompt = [
            {"type": "text", "text": f"Texture {a.path}, frame {k} of {cols * rows} ({cols} x {rows} grid). "
                                     f"Frame size: {cw} x {ch} original pixels; it will be rendered at {cw * S} x {ch * S}. "
                                     f"Use viewBox=\"0 0 {cw} {ch}\".\nThe original frame, enlarged:"},
            image_block(enlarge(cell_orig)),
            {"type": "text", "text": "Colours of the whole original image:\n" + palette[:1500]},
        ]
        if reference_svgs:
            prompt.append({"type": "text", "text": "Frames already drawn for this sheet (match their outline weight, "
                                                   "lighting and style exactly):\n" + "\n\n".join(reference_svgs[:2])})
        prompt.append({"type": "text", "text": "Draw this frame as SVG."})
        messages = [{"role": "user", "content": prompt}]
        svg = None
        for turn in range(1 + max(0, a.review)):
            text, content = claude.ask(messages)
            if not text and turn == 0:
                break
            if turn > 0 and text.strip().upper().startswith("OK"):
                break
            candidate = extract_svg(text)
            why = check_svg(candidate, cw, ch) if candidate else "pas de SVG dans la réponse"
            if why:
                print(f"  case {k} : SVG refusé ({why})")
                if turn == a.review:
                    break
                messages += [{"role": "assistant", "content": content},
                             {"role": "user", "content": f"Refused: {why}. Reply with a corrected SVG only."}]
                continue
            svg = candidate
            svg_path = out / f"case_{k:03d}.svg"
            png_path = out / f"case_{k:03d}.png"
            svg_path.write_text(svg + "\n", encoding="utf-8")
            rasterise([{"svg": str(svg_path), "png": str(png_path), "width": cw * S, "height": ch * S}])
            if turn == a.review:
                break
            rendered = Image.open(png_path).convert("RGBA")
            messages += [{"role": "assistant", "content": content},
                         {"role": "user", "content": [image_block(on_dark(enlarge(cell_orig, cw * S))), image_block(on_dark(rendered)),
                                                      {"type": "text", "text": REVIEW}]}]
        if svg is None:
            refused += 1
            print(f"  case {k} : non dessinée (refus ou SVG invalide), l'original reste")
            continue
        drawn = Image.open(out / f"case_{k:03d}.png").convert("RGBA")
        if drawn.size != (cw * S, ch * S):
            die(f"Rendu de la case {k} à la mauvaise taille {drawn.size}.", 5)
        sheet.paste(drawn, box)
        if len(reference_svgs) < 2:
            reference_svgs.append(svg)
        done += 1
        print(f"  case {k} : dessinée ({claude.spent:.2f} $ estimés depuis le début)")

    result = out / f"{name}_x{S}.png"
    sheet.save(result)
    if sheet.size != (W * S, H * S):
        die(f"Planche de taille inattendue {sheet.size}.", 5)
    print(f"Planche : {result} ({sheet.width}x{sheet.height}) — {done} cases dessinées, {skipped} vides, "
          f"{refused} non dessinées ; {claude.calls} appels, environ {claude.spent:.2f} $ (estimation ; "
          f"la facture réelle est dans la Claude Console)")

    if a.propose and done:
        status, data = cosmic_request(server, "POST", f"/api/v1/site/assets/upload?path={q}", result.read_bytes(), "image/png")
        if status not in (200, 201):
            die("Proposition refusée : " + api_error(status, data), 1)
        rev = json.loads(data).get("data", {})
        print(f"Proposée sur le site : {json.dumps(rev, ensure_ascii=False)[:300]}")
        print("À faire sur le site : ouvrir la texture, « Essayer d'abord dans mon jeu », puis publier ou refuser.")


if __name__ == "__main__":
    main()
