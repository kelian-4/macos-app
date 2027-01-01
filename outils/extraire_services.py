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
    # Le bundle le plus externe porte aussi l’Info.plist et les ressources ; un framework entier est inutile.
    parties = pathlib.Path(prog).parts
    fin = next((i for i, p in enumerate(parties) if p.endswith((".app", ".bundle", ".xpc"))), None)
    src = str(pathlib.Path(*parties[: fin + 1])) if fin is not None else prog
    print("copie", src)
    # Le programme peut être un lien (coreservicesd) : copier aussi sa cible.
    cibles = {src, str(pathlib.Path(prog).resolve())}
    subprocess.run(["sudo", "rsync", "-aR", *sorted(cibles), dest + "/"], check=True)
