#!/usr/bin/env python3
"""Ne laisse dans LaunchDaemons que les services de services.txt (agents compris)."""
import pathlib, plistlib, sys

lib = pathlib.Path(sys.argv[1]) / "System/Library"
actifs = lib / "LaunchDaemons"
for ancien in actifs.glob("*.plist"):
    ancien.unlink()
for nom in pathlib.Path(__file__).with_name("services.txt").read_text().split():
    for dossier in ("LaunchDaemons.tous", "LaunchAgents.tous"):
        source = lib / dossier / f"{nom}.plist"
        if source.is_file():
            d = plistlib.loads(source.read_bytes())
            # Une seule session, sans domaine graphique : les agents vont dans le domaine système.
            d.pop("LimitLoadToSessionType", None)
            (actifs / source.name).write_bytes(plistlib.dumps(d))
            break
    else:
        print("service absent :", nom)

# Nos propres services (ils remplacent ceux de macOS qu’on ne lance pas).
for source in (pathlib.Path(__file__).parent.parent / "serveur").glob("*.plist"):
    (actifs / source.name).write_bytes(source.read_bytes())
