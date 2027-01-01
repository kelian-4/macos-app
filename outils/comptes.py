#!/usr/bin/env python3
"""Crée la base locale /Local/Default (comptes système) lue par opendirectoryd."""
import pathlib, plistlib, sys, uuid

base = pathlib.Path(sys.argv[1]) / "private/var/db/dslocal/nodes/Default"

def fiche(genre, nom, **champs):
    d = base / genre
    d.mkdir(parents=True, exist_ok=True)
    champs = {"name": nom, "passwd": "*",
              "generateduid": str(uuid.uuid5(uuid.NAMESPACE_URL, f"{genre}/{nom}")).upper(), **champs}
    (d / f"{nom}.plist").write_bytes(plistlib.dumps({k: [str(v)] for k, v in champs.items()}))

for nom, uid, home in (("root", 0, "/var/root"), ("daemon", 1, "/var/root"), ("nobody", -2, "/var/empty")):
    fiche("users", nom, uid=uid, gid=max(uid, -2), home=home, shell="/usr/bin/false", realname=nom)
for nom, gid in (("wheel", 0), ("daemon", 1), ("staff", 20), ("admin", 80), ("nobody", -2), ("everyone", 12)):
    fiche("groups", nom, gid=gid)

# Les services déclarent leur compte (UserName, GroupName) : il doit exister.
noms = set()
for plist in pathlib.Path(sys.argv[1]).glob("System/Library/LaunchDaemons*/*.plist"):
    try:
        d = plistlib.loads(plist.read_bytes())
    except Exception:
        continue
    noms.update(n for n in (d.get("UserName"), d.get("GroupName")) if isinstance(n, str) and n.startswith("_"))
for i, nom in enumerate(sorted(noms)):
    fiche("users", nom, uid=200 + i, gid=200 + i, home="/var/empty", shell="/usr/bin/false", realname=nom)
    fiche("groups", nom, gid=200 + i)
