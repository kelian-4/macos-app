# Journal

## 31 décembre 2026

Vérifié par exécution (conteneur Linux 6.18, rustc 1.91) :
- `runtime/tahoe-run` se construit et se lie ;
- les 185 tests de `nucleo` passent ;
- `tests/sud` intercepte un appel système Darwin (Syscall User Dispatch) ;
- `outils/recuperer.sh` déchiffre et range une fausse archive.

Non vérifié : tout ce qui demande des binaires Apple. Rien n’a encore chargé Notes.

Prochaine étape : extraction, puis `outils/lancer.sh Notes` et traiter les arrêts un par un.
