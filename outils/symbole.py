#!/usr/bin/env python3
"""Nomme des adresses du dyld shared cache. Usage : symbole.py donnees/cache 0x7ff8…"""
import bisect, glob, mmap, struct, sys

maps, fichiers = [], []
for chemin in sorted(glob.glob(sys.argv[1] + "/dyld_shared_cache_x86_64h*")):
    with open(chemin, "rb") as f:
        m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    if m[:7] != b"dyld_v1":
        continue
    off, n = struct.unpack_from("<II", m, 0x10)
    for i in range(n):
        adr, taille, fo = struct.unpack_from("<QQQ", m, off + 32 * i)
        maps.append((adr, taille, fo, m))
    fichiers.append((chemin, m))

def lire(adr, n):
    for a, t, fo, m in maps:
        if a <= adr < a + t:
            return m[fo + adr - a : fo + adr - a + n]
    return b""

principal = min(fichiers, key=lambda f: len(f[0]))[1]
off, n = struct.unpack_from("<II", principal, 0x18)
if not off:
    off, n = struct.unpack_from("<II", principal, 0x1C0)
images = []
for i in range(n):
    adr, _, _, chemin = struct.unpack_from("<QQQI", principal, off + 32 * i)
    images.append((adr, principal[chemin : principal.find(b"\0", chemin)].decode()))

def segments(base):
    ncmds = struct.unpack("<I", lire(base + 16, 4))[0]
    p = base + 32
    for _ in range(ncmds):
        cmd, taille = struct.unpack("<II", lire(p, 8))
        yield cmd, lire(p, taille)
        p += taille

def nommer(cible):
    for base, chemin in images:
        segs, symtab = {}, None
        for cmd, c in segments(base):
            if cmd == 0x19:
                segs[c[8:24].rstrip(b"\0")] = struct.unpack_from("<QQQ", c, 24)
            elif cmd == 2:
                symtab = struct.unpack_from("<IIII", c, 8)
        t = segs.get(b"__TEXT")
        if not t or not t[0] <= cible < t[0] + t[1]:
            continue
        nom = chemin.rsplit("/", 1)[-1]
        if not symtab or b"__LINKEDIT" not in segs:
            return f"{nom}+{cible - base:#x}"
        symoff, nsyms, stroff, _ = symtab
        vm, _, fo = segs[b"__LINKEDIT"]
        table = lire(vm + symoff - fo, 16 * nsyms)
        syms = sorted((v, s) for s, typ, _, _, v in struct.iter_unpack("<IBBHQ", table)
                      if typ & 0x0E == 0x0E and not typ & 0xE0)
        i = bisect.bisect_right(syms, (cible, 1 << 40)) - 1
        if i < 0:
            return f"{nom}+{cible - base:#x}"
        v, s = syms[i]
        brut = lire(vm + stroff - fo + s, 160).split(b"\0")[0].decode(errors="replace")
        return f"{nom} {brut}+{cible - v:#x}"
    return "?"

for a in sys.argv[2:]:
    print(a, nommer(int(a, 16)))
