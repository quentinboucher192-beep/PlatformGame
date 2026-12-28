#!/usr/bin/env bash
# 2.216 : publie une révision de l'Outremonde sur le staging, sans nouvel installateur (docs/online/OUTREMONDE_EN_LIGNE.md).
# Le jeu de cette version la télécharge au lancement suivant, la vérifie (taille, SHA-256, JSON) et la joue au lancement
# d'après ; une autre version du jeu, ou d'autres règles (kSimulationVersion), gardent le monde installé.
#
# Usage : tools/release/publish_outremonde.sh
#   1. régénérer le monde (python3 tools/levelgen/outremonde.py), le prouver, le committer et le pousser ;
#   2. lancer ce script : il envoie les fichiers dans R2, puis le manifeste en dernier.
# Le serveur doit déjà avoir les routes /outremonde/monde (2.216, publish_staging.sh). Le jeton Cloudflare n'est jamais
# dans le dépôt : CLOUDFLARE_API_TOKEN vient de l'environnement (ou du proxy de la session).
set -euo pipefail

BUCKET=${BUCKET:-cosmic-online-staging-files}
SERVER=${SERVER:-https://cosmic-online-staging.xpg-licences-workersdev.workers.dev}
export CLOUDFLARE_API_TOKEN=${CLOUDFLARE_API_TOKEN:-proxy-injected}

ROOT=$(git rev-parse --show-toplevel)
cd "$ROOT"
WORK=${WORK:-$(mktemp -d)}
mkdir -p "$WORK"

VER=$(sed -nE 's/^ *VERSION ([0-9]+\.[0-9]+\.[0-9]+)$/\1/p' CMakeLists.txt | head -1)
SIM=$(sed -nE 's/^constexpr int kSimulationVersion = ([0-9]+);.*/\1/p' game/online/LevelFingerprint.h)
[ -n "$VER" ] && [ -n "$SIM" ] || { echo "Version du jeu ou de la simulation introuvable"; exit 1; }
[ -z "$(git status --porcelain -- data/outremonde data/i18n)" ] || { echo "data/outremonde ou data/i18n pas propre : committer d'abord"; exit 1; }
# Le monde doit tourner sur le jeu livré : aucune règle du moteur changée depuis la version (sinon, une nouvelle version).
REL=$(git log -1 --format=%H --grep="^Version ${VER} " || true)
[ -n "$REL" ] || { echo "Pas de commit « Version ${VER} » : publier d'abord la version"; exit 1; }
git diff --quiet "$REL" HEAD -- game engine || { echo "Le moteur a changé depuis la ${VER} : il faut une nouvelle version du jeu"; exit 1; }

cd server
if npx wrangler r2 object get "${BUCKET}/outremonde/actuel.json" --remote --env staging --pipe > "$WORK/actuel.json" 2> /dev/null; then
    PREV=$(python3 -I -c 'import json,sys; print(int(json.load(open(sys.argv[1]))["revision"]))' "$WORK/actuel.json")
else
    PREV=0
fi
REV=$((PREV + 1))
cd "$ROOT"

FILES=(data/outremonde/*.json data/i18n/en.json)
python3 -I - "$REV" "$VER" "$SIM" "${FILES[@]}" > "$WORK/manifest.json" <<'EOF'
import hashlib, json, os, sys, datetime
rev, ver, sim, *paths = sys.argv[1:]
files = []
for p in paths:
    b = open(p, "rb").read()
    json.loads(b)  # un fichier qui ne se lit pas ne part pas
    files.append({"name": os.path.basename(p), "sha256": hashlib.sha256(b).hexdigest(), "bytes": len(b)})
# 2.228 : les retouches des salles que ce monde contient (le site les dit « dans le monde »)
retouches = {}
for p in paths:
    retouches.update(((json.loads(open(p, "rb").read()).get("metadata") or {}).get("outremonde") or {}).get("retouches") or {})
print(json.dumps({"revision": int(rev), "jeu": ver, "simulation": int(sim),
                  "published_at": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
                  "files": files, "retouches": retouches}, indent=1))
EOF
echo "Révision ${REV} pour la ${VER} (simulation ${SIM}) : ${#FILES[@]} fichiers"

cd server
for f in "${FILES[@]}"; do
    npx wrangler r2 object put "${BUCKET}/outremonde/r${REV}/$(basename "$f")" --file "$ROOT/$f" --content-type application/json --remote --env staging
done
# Le manifeste en dernier : tant qu'il n'est pas là, les jeux gardent la révision d'avant.
npx wrangler r2 object put "${BUCKET}/outremonde/actuel.json" --file "$WORK/manifest.json" --content-type application/json --remote --env staging
cd "$ROOT"

GOT=$(curl -fsS "${SERVER}/api/v1/outremonde/monde" | python3 -I -c 'import json,sys; print(json.load(sys.stdin)["data"]["monde"]["revision"])')
[ "$GOT" = "$REV" ] || { echo "Le serveur annonce la révision ${GOT}, pas ${REV}"; exit 1; }
echo "En ligne : révision ${REV}, jouée par les jeux ${VER} au lancement d'après le téléchargement."
