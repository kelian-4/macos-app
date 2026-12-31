#!/usr/bin/env bash
# Usage : outils/lancer.sh [Notes|Safari]. Journal dans build/<app>.log
set -euo pipefail
cd "$(dirname "$0")/.."
APP="${1:-Notes}"
RACINE="$PWD/donnees/racine"
CACHE="$PWD/donnees/cache/dyld_shared_cache_x86_64h"
[ -f "$CACHE" ] || CACHE="$PWD/donnees/cache/dyld_shared_cache_x86_64"
BIN="$RACINE/System/Applications/$APP.app/Contents/MacOS/$APP"
[ -f "$BIN" ] || BIN="$RACINE/Applications/$APP.app/Contents/MacOS/$APP"
for f in "$CACHE" "$BIN" runtime/tahoe-run; do
  [ -f "$f" ] || { echo "manquant : $f" >&2; exit 1; }
done
mkdir -p build
TAHOE_ROOT="$RACINE" TAHOE_LOGFILE="$PWD/build/$APP.log" \
  runtime/tahoe-run "$CACHE" "$RACINE/usr/lib/dyld" "$BIN"
