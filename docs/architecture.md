# Architecture

| Couche | Choix | État |
|---|---|---|
| Chargement, appels BSD et Mach | `runtime/` (repris de LiMac) : vrai dyld, vrai cache, Syscall User Dispatch | charge Notes avec le vrai launchd ; Notes attend un service |
| Démons et XPC | seulement ceux que Notes réclame, sans session macOS complète | vrai launchd, liste réduite |
| Fenêtres | notre serveur à la frontière SkyLight, une fenêtre Wayland par fenêtre macOS | à écrire |
| Composition | principes repris d’ipa | à écrire |

Wayland uniquement : un second pilote doublerait le travail de fenêtres et d’entrées.
Règle : implémenter le comportement général d’un framework, jamais un cas propre à une application.
