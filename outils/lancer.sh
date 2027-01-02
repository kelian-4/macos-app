#!/usr/bin/env bash
# Démarre le launchd de macOS avec les services de outils/services.txt, puis l’application.
# Usage : outils/lancer.sh [Notes]. Journaux dans build/. Essayé en root seulement.
set -euo pipefail
cd "$(dirname "$0")/.."
APP="${1:-Notes}"; R="$(realpath donnees/racine)"; C="$(realpath donnees/cache)/dyld_shared_cache_x86_64h"; RUN="$PWD/runtime/tahoe-run"
[ -x "$RUN" ] && [ -f "$C" ] && [ -f "$R/sbin/launchd" ] || { echo "lancer d’abord construire.sh et recuperer.sh" >&2; exit 1; }
# Volatil, vidé à chaque démarrage : des restes d’arrêts brutaux font échouer dirhelper et ses clients.
rm -rf "$R"/private/var/{folders,run,tmp,dirs_cleaner} "$R"/private/tmp
mkdir -p build "$R"/private/{tmp,etc,var/{db,db/diagnostics,db/uuidtext,db/dslocal/nodes/Default,folders,log/com.apple.xpc.launchd,run,root,tmp}}
mkdir -p "$R/Library/Application Support/com.apple.TCC" "$R/Library/Preferences" "$R/private/var/root/Library/Application Support/com.apple.TCC" "$R/private/var/root/Library/Preferences" "$R/private/var/root/Library/Caches"
for l in tmp etc var; do [ -e "$R/$l" ] || ln -s "private/$l" "$R/$l"; done
[ -f "$R/private/etc/passwd" ] || { echo 'root:*:0:0:System Administrator:/var/root:/bin/sh' > "$R/private/etc/passwd"
  echo 'root:*:0:0::0:0:System Administrator:/var/root:/bin/sh' > "$R/private/etc/master.passwd"; echo 'wheel:*:0:root' > "$R/private/etc/group"; }
python3 outils/comptes.py "$R"
# Tous les services de macOS dépassent 4 Go de mémoire : on ne garde que la liste.
for d in LaunchDaemons LaunchAgents; do
  L="$R/System/Library/$d"; [ -d "$L.tous" ] || { mv "$L" "$L.tous"; mkdir "$L"; }
done
python3 outils/services.py "$R"
if [ "$(id -u)" = 0 ]; then U=(--pid --fork --mount --mount-proc); N=(--mount --pid)
else U=(--pid --fork --user --map-root-user --mount-proc); N=(--user --mount --pid --preserve-credentials); fi
mkdir -p build/cache-rebase
E_=(PATH=/usr/bin:/bin HOME=/var/root USER=root LOGNAME=root TAHOE_ROOT="$R" TAHOE_CACHE_DIR="$PWD/build/cache-rebase")
env -i "${E_[@]}" TAHOE_LOGFILE="$PWD/build/launchd.log" TAHOE_FD2LOG=1 ${TRACE:+TAHOE_TRACE=1} TAHOE_STUB_EXEC=/sbin/mount,/usr/libexec/tzinit \
  setsid unshare "${U[@]}" "$RUN" "$C" "$R/usr/lib/dyld" "$R/sbin/launchd" </dev/null >/dev/null 2>&1 &
trap 'pkill -9 -x tahoe-run || true; rm -f /dev/shm/tahoe* /dev/shm/sem.tahoe*' EXIT
sleep "${ATTENTE:-20}"
L=""; for p in $(pgrep -x tahoe-run); do grep -q '^NSpid:.*[[:space:]]1$' "/proc/$p/status" && { L=$p; break; }; done
[ -n "$L" ] || { echo "launchd s’est arrêté, voir build/launchd.log" >&2; exit 1; }
REG="$(cat /proc/"$L"/task/*/maps 2>/dev/null | grep -o '/dev/shm/tahoe-ports-[0-9a-f]*' | head -1)"
T="$(ls "/proc/$L/task" | grep -vx "$L" | head -1)"
BIN="$R/System/Applications/$APP.app/Contents/MacOS/$APP"
env -i "${E_[@]}" TAHOE_LOGFILE="$PWD/build/$APP.log" ${TRACE_APP:+TAHOE_TRACE=1} TAHOE_PORTS="$REG" TAHOE_PORTS_OWNER="${REG#/dev/shm/tahoe-ports-}" \
  nsenter -t "${T:-$L}" "${N[@]}" -- "$RUN" "$C" "$R/usr/lib/dyld" "$BIN"
