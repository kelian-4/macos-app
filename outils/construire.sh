#!/usr/bin/env bash
# Construit runtime/tahoe-run. Arch : pacman -S --needed rust clang python git
set -euo pipefail
cd "$(dirname "$0")/.."
# Les sources publiques de XNU ne servent qu’à nommer les appels système dans le journal.
[ -d build/xnu ] || git clone -q --depth 1 https://github.com/apple-oss-distributions/xnu build/xnu
cd runtime
[ -f sysnames.rs ] || python3 gen_sysnames.py --rust ../build/xnu > sysnames.rs
"${CARGO:-cargo}" build --release --manifest-path nucleo/Cargo.toml
# Statique et sans PIE : les adresses hautes restent libres pour macOS.
clang -O1 -g -static -o tahoe-run -Wl,-u,main nucleo/target/release/libnucleo.a
echo "prêt : runtime/tahoe-run"
