#!/usr/bin/env python3
"""Passe le jeu à une nouvelle version, avec ses notes de version en français et en anglais.

    python3 tools/release/bump_version.py 2.150.0 notes.json

notes.json : [["ligne en français", "the English line"], ...], dans l'ordre d'affichage.
Écrit la version dans CMakeLists.txt et installer/CosmicPlatformer.iss, ajoute les lignes en tête de
data/news/changelog.json, leur anglais dans data/i18n/en.json (via tools/i18n/extract.py --merge), puis
vérifie que tout est traduit (extract.py --check). La publication : tools/release/publish_staging.sh.
"""
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def main() -> int:
    if len(sys.argv) != 3 or not re.fullmatch(r"\d+\.\d+\.\d+", sys.argv[1]):
        print(__doc__)
        return 2
    version, notes_path = sys.argv[1], Path(sys.argv[2])
    pairs = json.loads(notes_path.read_text(encoding="utf-8"))
    if not pairs or not all(isinstance(p, list) and len(p) == 2 and all(isinstance(x, str) and x.strip() for x in p) for p in pairs):
        print("notes.json : une liste de paires [français, anglais] non vides")
        return 2

    cmake = ROOT / "CMakeLists.txt"
    text = cmake.read_text(encoding="utf-8")
    text, n = re.subn(r"(project\(CosmicPlatformer\s+VERSION )\d+\.\d+\.\d+", rf"\g<1>{version}", text, count=1)
    if n != 1:
        print("Version introuvable dans CMakeLists.txt")
        return 1
    cmake.write_text(text, encoding="utf-8")

    iss = ROOT / "installer" / "CosmicPlatformer.iss"
    raw = iss.read_bytes().decode("utf-8")
    raw, n = re.subn(r'(#define MyAppVersion ")\d+\.\d+\.\d+(")', rf"\g<1>{version}\g<2>", raw, count=1)
    if n != 1:
        print("Version introuvable dans installer/CosmicPlatformer.iss")
        return 1
    iss.write_bytes(raw.encode("utf-8"))

    log_path = ROOT / "data" / "news" / "changelog.json"
    log = json.loads(log_path.read_text(encoding="utf-8"))
    if version in log:
        print(f"{version} est déjà dans changelog.json")
        return 1
    log = {version: [fr for fr, _ in pairs], **log}
    log_path.write_text(json.dumps(log, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")

    with tempfile.NamedTemporaryFile("w", suffix=".json", delete=False, encoding="utf-8") as f:
        json.dump({fr: en for fr, en in pairs}, f, ensure_ascii=False, indent=2)
        merge = f.name
    subprocess.run([sys.executable, "tools/i18n/extract.py", "--merge", merge, "--quiet"], cwd=ROOT, check=True)
    Path(merge).unlink()
    return subprocess.run([sys.executable, "tools/i18n/extract.py", "--check", "--quiet"], cwd=ROOT).returncode


if __name__ == "__main__":
    sys.exit(main())
