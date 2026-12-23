#!/bin/bash
# Proposes (never publishes) every PNG under <dir> on the staging site, at the path it has under <dir>.
# usage: proposer_x4.sh <dir> <out dir>    -> <out dir>/resultats.tsv : HTTP code, path, answer file
set -u
BASE="https://cosmic-online-staging.xpg-licences-workersdev.workers.dev/api/v1"
dir="$1"; out="$2"; mkdir -p "$out"
( cd "$dir" && find . -name "*.png" | sed 's|^\./||' | sort ) | while read -r rel; do
  ans="$out/$(echo "$rel" | tr '/' '_').json"
  code=$(curl -sS -o "$ans" -w "%{http_code}" -X POST -H "content-type: image/png" --data-binary "@$dir/$rel" "$BASE/site/assets/upload?path=$rel")
  printf '%s\t%s\t%s\n' "$code" "$rel" "$ans" | tee -a "$out/resultats.tsv"
done
