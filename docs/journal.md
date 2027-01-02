# Journal

## 31 décembre 2026

Vérifié par exécution (conteneur Linux 6.18, rustc 1.91) :
- `runtime/tahoe-run` se construit et se lie ;
- les 185 tests de `nucleo` passent ;
- `tests/sud` intercepte un appel système Darwin (Syscall User Dispatch) ;
- `outils/recuperer.sh` déchiffre et range une fausse archive.

Non vérifié à ce stade : tout ce qui demande des binaires Apple.

Prochaine étape : extraction, puis `outils/lancer.sh Notes` et traiter les arrêts un par un.

## Premier chargement de Notes (macOS 26.7.3, 25G342 ; noyau 6.18)

Vérifié par exécution :
- le workflow d’extraction publie `donnees-apps-macos` (3,22 Go chiffrés) ;
- le vrai dyld charge Notes et ses frameworks depuis le cache x86_64h, Objective-C démarre.

| Arrêt | Cause | Suite |
|---|---|---|
| 1. `Failed to look up com.apple.secinitd` | droit `app-sandbox`, aucun bac à sable fourni | franchi : droit masqué dans `csops` (`cs_ffi.rs`) |
| 2. `Application unable to connect to launchservicesd` (erreur 141) | aucun `launchd` ni service | à faire |

Conséquence de l’arrêt 1 : l’application tourne sans bac à sable, avec les droits de l’utilisateur Linux.

Prochaine étape : résoudre les services (bootstrap), en comparant le vrai `launchd` (démons Apple) et un service `launchservicesd` minimal écrit par nous.

| 2. `launchservicesd` introuvable | pas de `launchd` | franchi : vrai `launchd` en PID 1, `TAHOE_STUB_EXEC` pour `mount` et `tzinit` |
| (démarrage) mémoire épuisée sur 4 Go | ~400 services lancés | franchi : liste réduite (`outils/services.txt`) |
| 3. Notes attend une réponse XPC, sans planter | `securityd` (SIGABRT) et `opendirectoryd` (exit 132) échouent ; lien avec l’attente supposé | à faire |

`/var/db/dslocal` (comptes) n’est pas extrait : cause possible pour `opendirectoryd`, non vérifiée.

### Suite (1er janvier 2027)
Vérifié par exécution :
- `securityd` tient avec `mdsDirectory.db` et `/System/Library/Security` (ajoutés au complément) ;
- `opendirectoryd` tient avec une base de comptes générée (`outils/comptes.py`), sans copier celle du Mac ;
- `distnoted` tient avec les comptes de services ;
- mémoire : chaque processus rebasait tout le cache (OOM sur 4 Go). Avec `TAHOE_CACHE_DIR` (cache rebasé partagé), pic à 762 Mo.

Restent : `coreservicesd`, `powerd`, `tccd`, `analyticsd` (exit 78), `diskarbitrationd` (SIGSEGV), `accountsd` introuvable. Ressources des frameworks pas encore installées dans la racine de test. Serveur de fenêtres : à écrire.

### Services et liens (1er janvier 2027, suite)
Franchi, vérifié par exécution :
- codes 78 : programmes des services absents ; copiés par `outils/extraire_services.py` ;
- plantage de `cfprefsd` (`FSEventStreamCreate` nul) : les liens symboliques des frameworks n’étaient pas extraits ;
- `accountsd` jamais enregistré : agent limité à `Aqua` ; restriction retirée par `outils/services.py` ;
- abandon d’`accountsd` : `libobjc-trampolines.dylib` absent ; `/usr/lib/*.dylib` ajouté au complément.

Arrêt actuel : Notes attend `accountsd`, qui plante (SIGSEGV) dans `libunwind __Unwind_RaiseException`, donc en levant une exception. Hypothèse à vérifier : le déroulement de pile (infos `unwind`) fonctionne mal sous `tahoe-run`, ou l’exception signale un autre manque.

### accountsd réparé (1er janvier 2027)
`accountsd` ne plantait que faute de son modèle CoreData (`.momd`), non installé dans la racine de test. Avec les modèles et `Info.plist` des frameworks : aucun service ne sort en erreur, aucune recherche de Notes ou d’accountsd n’échoue.

Notes interroge désormais `com.apple.gpu`, `com.apple.opengl`, `com.apple.ImageIO`, LaunchServices (`lsd.mapdb`) et `diskarbitrationd`, puis attend sans calculer (ports en alternance). Cause à identifier.

Bug séparé à traiter : la propagation d’une exception Objective-C a planté dans `__Unwind_RaiseException` (gestionnaire `rax=0x0020019008070c10`, non canonique). À reproduire : toute application qui rattrape une exception serait touchée.

### Attente sur tccd (1er janvier 2027)
Notes envoie une demande à `com.apple.tccd.system` et ne reçoit pas de réponse. Ajoutés : agent `com.apple.tccd`, `syspolicyd`, dossiers `com.apple.TCC`. Les recherches correspondantes aboutissent, mais l’attente reste. Aucune base `TCC.db` n’est ouverte d’après la trace.
Prochain pas : décoder le contenu des messages XPC dans la trace (clés et valeurs) pour voir la demande et l’éventuelle erreur de `tccd`.
`coreservicesd` sort de nouveau en code 78 sur ces derniers essais, à vérifier.

### Notes atteint le serveur de fenêtres (1er janvier 2027)
Vérifié par exécution :
- l’attente sur `tccd` venait de `coreservicesd` absent (lien copié sans sa cible) ;
- `SystemAppearance.bundle` ajouté : `+[NSAppearance _aquaAppearance]` passe ;
- `-[NSApplication init]` avance ; Notes cherche `com.apple.windowserver`, `com.apple.windowserver.active` et `com.apple.dock.server`, absents.

Prochaines étapes :
1. Écrire notre serveur pour ces services (frontière SkyLight), en commençant par journaliser les messages reçus.
2. Corriger la propagation d’exception : plantage dans `__Unwind_RaiseException` (`rip=0x7ff812e6b4b0`), de nouveau observé après la recherche du serveur de fenêtres. Il masque la cause réelle des exceptions.
3. `xtyped` sort en code 78 (programme absent).

### Enquête sur le bug d’exception (non résolu)
- Les emplacements de personnalité de libobjc, libc++abi, CoreFoundation et AppKit sont correctement rebasés dans la copie en mémoire partagée : la slide n’est pas en cause pour eux.
- La valeur fautive (`0x0020019008070c10`) n’existe dans le cache qu’au milieu du code de libdispatch (`0x7ff802d189d6`, non alignée) ; aucune table de personnalité compacte d’une image du cache ne désigne cette adresse.
- Restent à examiner : le cadre de l’exécutable principal, les entrées DWARF (`__eh_frame`), et la réponse de `_dyld_find_unwind_sections`.
- Prochaine étape : un petit programme Mach-O qui lève et rattrape une exception, compilé sur le runner macOS, pour isoler le bug.

### Premier contact avec notre serveur de fenêtres (2 janvier 2027)
`serveur/fenetres.c` enregistre `com.apple.windowserver` et `.active` ; Notes lui envoie les messages MIG 29010 puis 29000 (24 octets) et recommence après `MIG_BAD_ID`. Prochain pas : lire les stubs MIG de SkyLight pour répondre à ces deux messages.

Le plantage de déroulement vient du gestionnaire de `_dispatch_client_callout` (valeur non canonique) : une exception sortant d’un bloc `dispatch` est fatale de toute façon, il masque seulement son message.

### Connexion SkyLight acceptée (2 janvier 2027)
`_get_session_port` (29010) et `_connect_and_check` (29000, version 600.0) répondus ; formats lus par désassemblage des stubs. Notes envoie ensuite 32006, 32000 (100 octets, complexe) et 34003.
Méthode pour chaque nouveau message : identifiant dans le journal, stub dans SkyLight (`outils/symbole.py`), format de réponse, ajout dans `serveur/fenetres.c`.

### Dialogue SkyLight (2 janvier 2027)
Répondus dans `serveur/fenetres.c`, formats lus par désassemblage : 29010, 29000, 32006 (mémoire des événements), 34006 (état des écrans), 34003 (bloc vide), 32000 (mémoire de session, port de connexion, identifiant à l’octet 0x3c), 30378 (succès).
Les zones partagées sont à zéro : aucun écran n’est encore décrit. Prochain pas : traiter les messages suivants du journal, puis décrire un écran et créer la surface Wayland.

### Format de l’état des écrans (34003), en cours
- `get_current_display_system_state` (0x7ff8093bf3d3) enveloppe le bloc reçu dans un `CFData` puis le désérialise.
- Résultat C++ : vecteur à +0x28/+0x30, éléments de 312 octets ; `SLSGetDisplayList` lit les identifiants aux octets 296 à 311 de chaque élément.
- Appelants : `SLSGetDisplayList`, `initDisplayState`, les fonctions « seed ».
Prochain pas : lire le désérialiseur après l’appel à `CFDataCreateWithBytesNoCopy` pour produire un écran. Autre voie à comparer : interposer `SLSGetDisplayList` et ses voisines dans le processus.

### Écran accepté, arrêt sur les polices (2 janvier 2027)
- Le bloc 34003 avec un écran (listes vides, complété de zéros) est désérialisé sans erreur ; `32000` suit. La valeur des champs de l’écran (dimensions, identifiant) reste à établir.
- Notes envoie ensuite `XTRendezvous` à `fontd` (`com.apple.fonts`) et attend. Ajout local d’une partie de `/System/Library/Fonts` : l’attente reste. Prochain pas : vérifier ce que `fontd` fait de la demande.
- Les démarrages sont parfois instables (`coreservicesd`, `runningboardd` en échec) : l’état laissé dans la racine par les arrêts brutaux en est une cause vérifiée.

### Polices (2 janvier 2027)
`fontd` sortait faute de son profil `com.apple.fontd.sb` ; ATS.framework et les profils de bac à sable ajoutés au complément. Il répond maintenant à `XTRendezvous` et Notes reçoit la liste des polices.
Notes attend ensuite sans plantage ; le point de blocage reste à identifier. Aucun message nouveau vers le serveur de fenêtres après 32000.

### CoreAnimation atteint (2 janvier 2027)
Avec plus de temps, Notes dépasse les polices et cherche `com.apple.CARenderServer`. Enregistré dans `serveur/fenetres.c` : premier message reçu, id 40202 (108 octets).
Restent aussi : une erreur de `containermanagerd` sur le groupe `group.com.apple.notes`.
Prochain pas : lire dans QuartzCore le format de 40202 et y répondre.
