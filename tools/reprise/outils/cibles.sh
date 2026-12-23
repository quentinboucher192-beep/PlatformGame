#!/bin/bash
# cibles.sh <repo> <label> <filter> [<filter> ...] : runs each filter in its own process (own TMPDIR), nice -5, logs $S/cibles_<label>_<k>.log
S=${S:-$HOME/cibles}; mkdir -p "$S"
repo=$1; label=$2; shift 2
cd "$repo" || exit 1
k=0; pids=()
for f in "$@"; do
  k=$((k+1)); d=$S/tmp_cibles_${label}_$k; rm -rf "$d"; mkdir -p "$d"
  ( TMPDIR=$d SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy nice -n -5 stdbuf -oL ./build/bin/cosmic_tests "$f" > "$S/cibles_${label}_$k.log" 2>&1; echo "EXIT=$?" >> "$S/cibles_${label}_$k.log" ) &
  pids+=($!)
done
wait
k=0
for f in "$@"; do
  k=$((k+1)); l="$S/cibles_${label}_$k.log"
  echo "== $k [$(echo "$f" | cut -c1-70)] OK=$(grep -c '^\[ OK \]' $l) FAIL=$(grep -c '^\[FAIL\]' $l) $(tail -1 $l)"
  grep '^\[FAIL\]' $l | cut -c1-200
done
date -u +"fin %H:%M:%S UTC"
