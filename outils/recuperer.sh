#!/usr/bin/env bash
# Télécharge et déchiffre les éléments macOS publiés par le workflow.
# Usage : outils/recuperer.sh <cle-privee.pem>
set -euo pipefail
[ $# -eq 1 ] || { echo "usage : $0 <cle-privee.pem>" >&2; exit 2; }
CLE="$(realpath "$1")"
cd "$(dirname "$0")/.."
T="$(mktemp -d -p .)"; trap 'rm -rf "$T"' EXIT
git clone -q --depth 1 -b donnees-apps-macos "${DEPOT:-https://github.com/kelian-4/macos-app}" "$T"
openssl pkeyutl -decrypt -inkey "$CLE" -pkeyopt rsa_padding_mode:oaep -in "$T/cle.bin.enc" -out "$T/cle.bin"
rm -rf donnees; mkdir -p donnees/brut donnees/racine
cat "$T"/apps.tar.zst.enc.part* | openssl enc -d -aes-256-cbc -pbkdf2 -pass "file:$T/cle.bin" \
  | zstd -d | tar -C donnees/brut -xf -
mv donnees/brut/os/* donnees/racine/
mkdir -p donnees/racine/System/Applications donnees/racine/Applications
mv donnees/brut/Notes.app donnees/racine/System/Applications/
mv donnees/brut/Safari.app donnees/racine/Applications/
mv donnees/brut/dyld donnees/cache
# Complément : launchd, sbin, bin et launchservicesd.
git clone -q --depth 1 -b donnees-apps-macos-complement "${DEPOT:-https://github.com/kelian-4/macos-app}" "$T/c"
openssl pkeyutl -decrypt -inkey "$CLE" -pkeyopt rsa_padding_mode:oaep -in "$T/c/cle.bin.enc" -out "$T/c/cle.bin"
openssl enc -d -aes-256-cbc -pbkdf2 -pass "file:$T/c/cle.bin" -in "$T/c/complement.enc" | zstd -d | tar -C donnees/racine -xf -
echo "prêt : donnees/"
