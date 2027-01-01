# Architecture

| Couche | Choix | État |
|---|---|---|
| Chargement, appels BSD et Mach | `runtime/` (repris de LiMac) : vrai dyld, vrai cache, Syscall User Dispatch | charge Notes avec le vrai launchd ; Notes attend un service |
| Démons et XPC | seulement ceux que Notes réclame, sans session macOS complète | vrai launchd, liste réduite |
| Fenêtres | notre serveur à la frontière SkyLight, une fenêtre Wayland par fenêtre macOS | à écrire |
| Composition | principes repris d’ipa | à écrire |

Wayland uniquement : un second pilote doublerait le travail de fenêtres et d’entrées.
Règle : implémenter le comportement général d’un framework, jamais un cas propre à une application.

## Mémoire
Contrainte : tenir sur une machine de 4 Go. Mesuré le 1er janvier 2027 (Notes en attente, sans fenêtre) : pic d’environ 760 Mo utilisés sur la machine entière. À surveiller à chaque ajout de service.
Le cache rebasé partagé (`TAHOE_CACHE_DIR`) est indispensable : sans lui, chaque processus recopie le cache en mémoire privée et 4 Go ne suffisent pas.
