#!/bin/bash
# usage: ci.sh <run id>  -> one line per job + the artifacts
R=quentinboucher192-beep/PlatformGame
date -u +"%H:%M:%S UTC"
gh api repos/$R/actions/runs/$1/jobs --jq '.jobs[] | "\(.name) | \(.status) | \(.conclusion) | \([.steps[] | select(.status=="in_progress") | .name] | join(","))"' 2>&1 | cut -c1-150
gh api repos/$R/actions/runs/$1/artifacts --jq '.artifacts[] | "ARTEFACT \(.name) \(.id) \(.size_in_bytes)"' 2>&1 | head -5
