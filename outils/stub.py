#!/usr/bin/env python3
"""Désassemble un stub MIG (SkyLight, ou IMAGE=QuartzCore…) : stub.py donnees/cache ID DÉCALAGE [LONGUEUR]."""
import importlib.machinery, importlib.util, pathlib, re, struct, subprocess, sys, tempfile

chargeur = importlib.machinery.SourceFileLoader("s", str(pathlib.Path(__file__).with_name("symbole.py")))
m = importlib.util.module_from_spec(importlib.util.spec_from_loader("s", chargeur))
IMAGE = __import__("os").environ.get("IMAGE", "SkyLight")
cache, ident, decalage = sys.argv[1], int(sys.argv[2]), int(sys.argv[3], 0)
longueur = int(sys.argv[4], 0) if len(sys.argv) > 4 else 0x200
sys.argv = ["x", cache]
chargeur.exec_module(m)
for base, chemin in m.images:
    if not chemin.endswith("/" + IMAGE):
        continue
    for cmd, c in m.segments(base):
        if cmd == 0x19 and c[8:14] == b"__TEXT":
            vm, taille = struct.unpack_from("<QQ", c, 24)
            i = m.lire(vm, taille).find(struct.pack("<I", ident))
            debut = vm + i - decalage
            with tempfile.NamedTemporaryFile() as f:
                f.write(m.lire(debut, longueur))
                f.flush()
                sortie = subprocess.run(["objdump", "-D", "-b", "binary", "-mi386:x86-64", f"--adjust-vma={debut:#x}", f.name], capture_output=True, text=True).stdout
            for ligne in sortie.splitlines()[7:]:
                champs = ligne.split("\t")
                if len(champs) >= 3:
                    print(re.sub(r"\s+", " ", champs[-1]).strip())
