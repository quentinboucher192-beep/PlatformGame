#!/usr/bin/env bash
# Publication d'une version du jeu sur le staging de Cosmic Online (docs/BUILDING.md, docs/ASSET_PACK.md) :
#   1. l'installateur Windows produit par la CI (artefact « CosmicPlatformer-Setup » du run donné) ;
#   2. le paquet d'assets du site de gestion, construit par le jeu compilé ici (build/bin) à la même version ;
#   3. la migration de la version (installateur + paquet), écrite par server/scripts/release-migration.mjs ;
#   4. l'envoi dans R2, les migrations D1 et le déploiement du Worker de staging ;
#   5. la vérification de /client/latest (la migration écrite reste à committer).
#
# Usage : tools/release/publish_staging.sh <version> <run de la CI> <numéro de migration>
#   ex. tools/release/publish_staging.sh 2.149.0 49097623509 0324
# Le dépôt doit être propre, au commit de la version. Le jeton Cloudflare n'est jamais dans le dépôt :
# CLOUDFLARE_API_TOKEN vient de l'environnement (ou du proxy de la session).
set -euo pipefail

VER=${1:?version}
RUN=${2:?run de la CI}
NUM=${3:?numéro de migration}
# 4 chiffres, comme les autres migrations (« 365 » sans son zéro se triait après « 0366 » : 2.184.0)
[[ $NUM =~ ^[0-9]{4}$ ]] || { echo "numéro de migration sur 4 chiffres attendu (ex. 0367), reçu : $NUM" >&2; exit 2; }
REPO=${REPO:-quentinboucher192-beep/PlatformGame}
BUCKET=${BUCKET:-cosmic-online-staging-files}
SERVER=${SERVER:-https://cosmic-online-staging.xpg-licences-workersdev.workers.dev}
export CLOUDFLARE_API_TOKEN=${CLOUDFLARE_API_TOKEN:-proxy-injected}

ROOT=$(git rev-parse --show-toplevel)
cd "$ROOT"
WORK=${WORK:-$(mktemp -d)}
mkdir -p "$WORK"
say() { printf '\n== %s\n' "$*"; }

grep -q "VERSION ${VER}\$" CMakeLists.txt || { echo "CMakeLists.txt n'est pas à la ${VER}"; exit 1; }
[ -z "$(git status --porcelain -- server data tools/i18n)" ] || { echo "Dépôt pas propre"; exit 1; }
MIG="server/migrations/${NUM}_release_${VER//./_}.sql"
[ ! -e "$MIG" ] || { echo "$MIG existe déjà"; exit 1; }
# Ce que « wrangler deploy » lance à la fin (étape 4) se joue ici d'abord : un texte du site sans anglais ou un objet
# du monde que le wiki ne connaît pas arrêtait la publication APRÈS les envois et la migration.
(cd server && node scripts/site-i18n.mjs > /dev/null && npx tsc --noEmit) || { echo "Le site ne se génère pas : rien n'a été envoyé"; exit 1; }

say "1. Installateur de la CI (run ${RUN})"
EXE="$WORK/CosmicPlatformer-Setup-${VER}.exe"
if [ ! -f "$EXE" ]; then
    for i in $(seq 1 60); do
        ART=$(gh api "repos/${REPO}/actions/runs/${RUN}/artifacts" --jq '.artifacts[] | select(.name=="CosmicPlatformer-Setup") | .id' || true)
        [ -n "$ART" ] && break
        FAILED=$(gh api "repos/${REPO}/actions/runs/${RUN}/jobs" --jq '[.jobs[] | select(.conclusion=="failure")] | length' || echo 0)
        [ "$FAILED" = "0" ] || { echo "Un job de la CI a échoué"; exit 1; }
        sleep 60
    done
    [ -n "${ART:-}" ] || { echo "Pas d'artefact après 60 min"; exit 1; }
    gh api "repos/${REPO}/actions/artifacts/${ART}/zip" > "$WORK/setup.zip"
    (cd "$WORK" && unzip -o setup.zip "CosmicPlatformer-Setup-${VER}.exe" > /dev/null)
fi
# 2.150 : l'outil cosmic-assets.exe est dans le même artefact (docs/online/API_KEYS.md) ; absent avant.
TOOL="$WORK/cosmic-assets.exe"
[ -f "$TOOL" ] || [ ! -f "$WORK/setup.zip" ] || (cd "$WORK" && unzip -o setup.zip cosmic-assets.exe > /dev/null 2>&1) || true
SHA=$(sha256sum "$EXE" | cut -d' ' -f1)
SIZE=$(stat -c %s "$EXE")
echo "$EXE : $SIZE octets, SHA-256 $SHA"

say "2. Paquet d'assets"
PACK="$WORK/pack"
rm -rf "$PACK" && mkdir -p "$PACK/user"
SDL_VIDEODRIVER=offscreen ./build/bin/CosmicPlatformer --headless --asset-catalog "$PACK/catalog.json" --user-dir "$PACK/user"
python3 tools/assets/pack_assets.py --catalog "$PACK/catalog.json" --assets assets --game-version "$VER" --out-dir "$PACK/out"
python3 tools/assets/pack_assets.py --check "$PACK/out"
PSHA=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["sha256"])' "$PACK/out/pack.json")
PBYTES=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["bytes"])' "$PACK/out/pack.json")
PCOUNT=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["assets"])' "$PACK/out/pack.json")
echo "Paquet $PSHA : $PBYTES octets, $PCOUNT assets"
cd server
if CLOUDFLARE_API_TOKEN=$CLOUDFLARE_API_TOKEN npx wrangler r2 object get "${BUCKET}/assetpacks/${PSHA}/manifest.json" --remote --env staging --pipe > /dev/null 2>&1; then
    echo "Paquet déjà dans R2"
else
    npx wrangler r2 object put "${BUCKET}/assetpacks/${PSHA}/pack.bin" --file "$PACK/out/pack.bin" --content-type application/octet-stream --remote --env staging
    npx wrangler r2 object put "${BUCKET}/assetpacks/${PSHA}/manifest.json" --file "$PACK/out/manifest.json" --content-type application/json --remote --env staging
fi

say "3. Migration ${MIG}"
node scripts/release-migration.mjs "$VER" "$EXE" --changelog > "../$MIG"
NOW=$(date -u +%Y-%m-%dT%H:%M:%SZ)
cat >> "../$MIG" <<EOF

-- Asset pack of the ${VER} for the management site (tools/assets/pack_assets.py, docs/ASSET_PACK.md).
INSERT OR REPLACE INTO asset_packs (sha256, game_version, pack_key, manifest_key, pack_bytes, asset_count, published_at)
VALUES ('${PSHA}', '${VER}', 'assetpacks/${PSHA}/pack.bin', 'assetpacks/${PSHA}/manifest.json', ${PBYTES}, ${PCOUNT}, '${NOW}');
EOF
# 2.160: the campaign levels of this game, registered as POST /admin/levels does (a content the
# server knows is left as it is): 2.156 to 2.159 shipped levels no release had registered.
SDL_VIDEODRIVER=offscreen "$ROOT/build/bin/CosmicPlatformer" --headless --online-manifest "$WORK/manifest.json" --user-dir "$PACK/user" > /dev/null
printf '\n' >> "../$MIG"
node scripts/levels-migration.mjs "$WORK/manifest.json" >> "../$MIG"

say "4. R2, D1, Worker"
npx wrangler r2 object put "${BUCKET}/releases/CosmicPlatformer-Setup-${VER}.exe" --file "$EXE" --content-type application/vnd.microsoft.portable-executable --remote --env staging
if [ -f "$TOOL" ]; then
    npx wrangler r2 object put "${BUCKET}/tools/cosmic-assets/${VER}/cosmic-assets.exe" --file "$TOOL" --content-type application/vnd.microsoft.portable-executable --remote --env staging
else
    echo "Pas de cosmic-assets.exe dans l'artefact : le site garde son bouton caché."
fi
npx wrangler d1 migrations apply cosmic-online-staging --remote --env staging
npx wrangler deploy --env staging
cd ..

say "5. Vérification"
LATEST=$(curl -sf "${SERVER}/api/v1/client/latest?platform=windows")
echo "$LATEST" | head -c 400; echo
echo "$LATEST" | grep -q "\"${VER}\"" || { echo "client/latest n'annonce pas la ${VER}"; exit 1; }
echo "$LATEST" | grep -q "$SHA" || { echo "SHA-256 différent"; exit 1; }
echo "À committer : $MIG (« Publication de la ${VER} (migration ${NUM}, serveur de la ${VER}) [skip ci] »)"
echo "Publiée : ${VER}, ${SIZE} octets, SHA-256 ${SHA} (installateur : ${EXE})"
