#!/usr/bin/env bash
# 2.228 : rapatrie les retouches des salles faites dans l'éditeur du jeu (mode admin › « Éditer cette salle » ›
# « Envoyer la retouche ») vers tools/levelgen/retouches/<salle>.json, la plus récente de chaque salle.
# Le générateur (tools/levelgen/outremonde.py) les remet ensuite dans le monde à chaque régénération.
#
# Usage : tools/release/pull_retouches.sh            toutes les salles retouchées
#         tools/release/pull_retouches.sh r0_13 r2_5  seulement ces salles
# Puis : python3 tools/levelgen/outremonde.py, prouver, committer, publier (docs/OUTREMONDE_VOYAGE.md « Éditer une salle »).
# Le jeton Cloudflare n'est jamais dans le dépôt : CLOUDFLARE_API_TOKEN vient de l'environnement (ou du proxy de la session).
set -euo pipefail

BUCKET=${BUCKET:-cosmic-online-staging-files}
export CLOUDFLARE_API_TOKEN=${CLOUDFLARE_API_TOKEN:-proxy-injected}
ROOT=$(git rev-parse --show-toplevel)
DEST="$ROOT/tools/levelgen/retouches"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$DEST"

get() { (cd "$ROOT/server" && npx wrangler r2 object get "${BUCKET}/$1" --remote --env staging --pipe) > "$2"; }

get outremonde/retouches.json "$WORK/index.json" || { echo "Index des retouches introuvable (aucune envoyée ?)"; exit 1; }
# La plus récente de chaque salle (celles demandées seulement, s'il y en a) : « id salle » par ligne.
python3 -I - "$WORK/index.json" "$@" > "$WORK/choix.txt" <<'EOF'
import json, re, sys
rows = json.load(open(sys.argv[1], encoding="utf-8"))["retouches"]
voulues = set(sys.argv[2:])
best = {}
for r in rows:
    rid, room = int(r["id"]), str(r["room_id"])
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,64}", room) or (voulues and room not in voulues):
        continue
    if rid > best.get(room, 0):
        best[room] = rid
for room, rid in sorted(best.items()):
    print(rid, room)
EOF
[ -s "$WORK/choix.txt" ] || { echo "Aucune retouche à rapatrier"; exit 0; }

while read -r id room; do
    get "outremonde/retouches/${id}.json" "$WORK/${id}.json"
    # Le générateur la revérifie (outremonde_retouches.lire) ; ici : bien une retouche de cette salle, de ce numéro.
    python3 -I -c 'import json,sys; r=json.load(open(sys.argv[1],encoding="utf-8")); sys.exit(0 if r.get("format")=="cosmic-outremonde-retouche" and r.get("id")==int(sys.argv[2]) and r.get("room")==sys.argv[3] else "pas la retouche attendue")' \
        "$WORK/${id}.json" "$id" "$room"
    cp "$WORK/${id}.json" "$DEST/${room}.json"
    echo "${room} : retouche n° ${id}"
done < "$WORK/choix.txt"
echo "Rapatriées dans tools/levelgen/retouches/ : régénérer le monde (python3 tools/levelgen/outremonde.py)."
