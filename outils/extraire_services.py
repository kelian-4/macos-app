#!/usr/bin/env python3
"""Sur macOS : copie le programme (ou son bundle) de chaque service de services.txt."""
import glob, pathlib, plistlib, subprocess, sys

noms = set(pathlib.Path(__file__).with_name("services.txt").read_text().split())
dest = sys.argv[1]
for plist in glob.glob("/System/Library/Launch*/*.plist"):
    if pathlib.Path(plist).stem not in noms:
        continue
    d = plistlib.load(open(plist, "rb"))
    prog = d.get("Program") or (d.get("ProgramArguments") or [None])[0]
    if not prog or not pathlib.Path(prog).exists():
        print("sans programme :", plist, prog)
        continue
    # Chemin réel : recréer un dossier là où macOS a un lien bloquerait la copie des liens.
    reel = pathlib.Path(prog).resolve()
    # Le bundle le plus externe porte aussi l’Info.plist et les ressources ; un framework entier est inutile.
    fin = next((i for i, p in enumerate(reel.parts) if p.endswith((".app", ".bundle", ".xpc"))), None)
    src = str(pathlib.Path(*reel.parts[: fin + 1])) if fin is not None else str(reel)
    # Un programme qui est lui-même un lien (coreservicesd) garde son lien.
    sources = [src] + ([prog] if pathlib.Path(prog).is_symlink() else [])
    print("copie", sources)
    subprocess.run(["sudo", "rsync", "-aR", *sources, dest + "/"], check=True)
