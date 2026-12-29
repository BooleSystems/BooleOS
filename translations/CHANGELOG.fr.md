<!-- entry-sha256: a6e9e399a04ab55c -->
# Journal des modifications

Tous les changements notables de BooleOS sont documentés dans ce fichier, groupés selon la version/phase dans laquelle ils sont sortis. Le format suit librement [Keep a Changelog](https://keepachangelog.com/en/1.0.0/).

Ce fichier a été reconstruit rétroactivement à partir de `git log` (messages de commit et diffs), recoupé avec ce que `README.md` documentait à chaque moment de l'histoire du projet. Là où l'historique des commits n'a pas assez de détails pour dire exactement ce qui a changé, c'est indiqué explicitement au lieu d'être deviné. Voir `PROGRESS.md` pour la mémoire des décisions d'architecture et de la dette technique, que ce journal ne duplique pas.

**Une note sur les numéros de version :** la bannière de version du README du projet a été mise à jour de façon incohérente à quelques endroits, et n'a jamais dépassé `v0.10.1` alors même que les Phases 11–13 ont été terminées ensuite, jusqu'à la Phase 14 (ci-dessous), la première depuis la Phase 10 à mettre réellement la bannière à jour (maintenant `v0.14.0`). Ces anciennes incohérences sont signalées dans le texte au lieu d'être « corrigées » en silence, et `[0.11.0]`–`[0.13.0]` pour les Phases 11–13 sont la numérotation propre à ce journal (suivant le schéma `Phase N → v0.N.0` que le projet a utilisé jusqu'à la Phase 10), et non une chaîne de version qui ait réellement figuré dans le dépôt à l'époque.

<!-- entry-sha256: fd08bd75ca758e5e -->
## [1.0.0-rc.8] - 2026-12-29 - Phase 35: revue de la septième version candidate

La huitième version candidate de la 1.0, issue d'une revue de la rc.7. Aucun de ses correctifs n'est un correctif de sécurité, il n'y a donc pas de nouvelle release 0.34. Les appels système, structures et codes d'erreur de la rc.7 sont inchangés.

### Ajouté
- `CHANGELOG.md` en portugais, espagnol, chinois simplifié, hindi et français, dans `translations/`. Chaque entrée est traduite séparément et porte l'empreinte de son texte anglais, de sorte qu'une nouvelle release n'a besoin que de la traduction de sa nouvelle entrée. `release_checklist` échoue quand une entrée n'a pas de traduction à jour.
- Tests : `uefi_boot` ouvre le shell restreint de Safe Mode ; `dir_loop` vérifie aussi un fichier en boucle, une chaîne coupée et un répertoire sur un cluster invalide ; `shell_files` vérifie `edit` sur un gros fichier ; le selftest vérifie deux flux sur un même fichier et une écriture interrompue par un disque plein.

### Modifié
- `kernel/version.h` est `1.0.0-rc.8`.
- `tools/prev/` contient l'instantané de la v1.0.0-rc.7.

### Corrigé
- Le shell restreint de Safe Mode (option 5) redémarrait une machine à console graphique, ce qui inclut tout démarrage UEFI : la pagination s'activait alors que l'écran était encore écrit à son adresse physique. Avec un framebuffer au-dessus de 4 Go, Safe Mode n'affichait rien ; il active maintenant la pagination avant son menu.
- Avec un fichier ouvert deux fois, une écriture restée dans son dernier cluster ne changeait pas la taille vue par l'autre descripteur, et un ajout depuis celui-ci écrasait les nouvelles données.
- Une erreur de lecture disque, ou une chaîne FAT plus courte que le fichier, était lue comme la fin du fichier. `read` renvoie maintenant `EIO`, et `cp` n'annonce plus comme réussie une copie tronquée.
- Une écriture dans un fichier dont la chaîne FAT boucle écrivait par-dessus le fichier lui-même. Elle renvoie maintenant `EIO` et ne change rien.
- Créer un fichier dans un répertoire au premier cluster invalide écrivait dans la FAT et perdait des clusters.
- `edit` enregistrait les 4095 premiers octets d'un fichier plus grand, ou ce qu'il avait lu avant une erreur, par-dessus le fichier entier. Il le signale maintenant et n'enregistre pas.
- `fwrite`, `fflush` et `fclose` indiquaient un succès quand le disque se remplissait au milieu d'une écriture.
- Un clavier PS/2 restait muet quand le firmware laissait son interruption, la traduction vers le set 1 ou le balayage désactivés.
- Un port série qui n'était jamais prêt bloquait le démarrage à la première ligne.
- Une touche USB enfoncée au moment où son périphérique tombait en panne ou était débranché continuait à se répéter.

<!-- entry-sha256: bd8d0dc9a8c0175a -->
## [1.0.0-rc.7] - 2026-12-26 - Phase 35: revue de la sixième version candidate

La septième version candidate de la 1.0, issue d'une revue de la rc.6. Elle inclut le correctif de la 0.34.7, un correctif de sécurité dans le noyau : toute personne sur une version candidate antérieure devrait mettre à jour ; les détails suivront dans un avis ultérieur. Les appels système, structures et codes d'erreur de la rc.6 sont inchangés.

### Ajouté
- `README.md` et `ROADMAP.md` en portugais, espagnol, chinois simplifié, hindi et français, dans `translations/`, avec des liens de langue dans le README. `CLAUDE.md` demande des traductions avant tout push hors de `nightly`, et `release_checklist` échoue quand l'une d'elles n'est pas à jour.
- Cas de test `dir_loop` : un répertoire dont la chaîne FAT boucle.

### Modifié
- `kernel/version.h` est à `1.0.0-rc.7`.
- `tools/prev/` contient l'instantané de la v1.0.0-rc.6.
- Un répertoire est lu jusqu'à 65536 entrées, la limite de FAT elle-même. Un listage demandé une entrée après l'autre reprend à la dernière au lieu de reparcourir le répertoire à chaque fois.
- Une machine dont le PIT ne lève aucune interruption s'arrête au démarrage avec un message qui le dit, au lieu de s'arrêter en silence à la première attente.
- USB : 50 ms de récupération après la réinitialisation d'un port et 10 ms après qu'un périphérique reçoit son adresse, et jusqu'à trois tentatives pour adresser un périphérique.

### Corrigé
- Sécurité : un correctif dans le noyau, dans la façon dont un processus est créé (détails dans un avis ultérieur).
- Un répertoire dont la chaîne de clusters boucle (disque endommagé) ne bloque plus `ls` ; un nom qui n'y est pas trouvé est une erreur d'E/S, et rien n'y est écrit.
- Un processus dont le tueur se termine avant que le kill soit fini n'est plus laissé incapable d'utiliser le disque.
- Un fichier ouvert enregistre l'état du disque d'avant sa recherche, de sorte qu'un changement fait pendant la recherche est vu à la lecture suivante.

<!-- entry-sha256: f0d59369703d2569 -->
## [1.0.0-rc.6] - 2026-12-26 - Phase 35: revue de la cinquième version candidate

La sixième version candidate de la 1.0, issue d'une revue de la rc.5 et de revues supplémentaires de la candidate avant sa publication. Elle contient des correctifs de sécurité dans le noyau : toute personne sur une version candidate antérieure devrait mettre à jour ; leurs détails suivront dans un avis ultérieur. Les appels système, structures et codes d'erreur de la rc.5 sont inchangés.

### Modifié
- `kernel/version.h` est à `1.0.0-rc.6`.
- `tools/prev/` contient l'instantané de la v1.0.0-rc.5.
- Un `kill` attend tant que sa cible est dans `fork`, `exec`, `spawn`, une écriture de fichier entier, un renommage, un listage de répertoire, `pipe` ou une réservation de mémoire, et la termine dès que l'appel est fini.
- Jusqu'à 16 périphériques USB sont conservés (au lieu de 4), de sorte qu'un périphérique sans pilote n'exclut plus un clavier ou une souris.
- Le selftest a 56 tests.

### Corrigé
- Sécurité : des correctifs dans le noyau, dans la façon dont un processus est créé et terminé et dans la façon dont un fichier ouvert sur le disque est désigné (détails dans un avis ultérieur).
- SATA (AHCI) : un disque qui cesse de répondre est réinitialisé (COMRESET), le port est démarré dans l'ordre que demande la spécification, et les attentes sont chronométrées au lieu de compter les lectures de registres, si bien qu'une commande lente ne fait plus perdre le disque. Un contrôleur encore détenu par le firmware est réclamé (transfert BIOS/OS).
- USB : un contrôleur xHCI dont les registres sont au-dessus de 4 Go est utilisé.
- Une lecture d'un fichier ouvert qu'un autre programme est en train de réécrire à ce moment-là ne peut plus renvoyer les données d'un autre fichier.
- Souris PS/2 : sa configuration ne lit plus une touche enfoncée comme la configuration du contrôleur, et une souris qui ne démarre pas est désactivée ; l'un comme l'autre pouvait laisser le clavier mort.

<!-- entry-sha256: 48b3f6675c0bdbc9 -->
## [1.0.0-rc.5] - 2026-12-23 - Phase 35: revue de la quatrième version candidate

La cinquième version candidate de la 1.0, issue de deux revues de la rc.4 (une par ChatGPT, une par Claude). Elle contient des correctifs de sécurité dans le noyau : toute personne sur une version candidate antérieure devrait mettre à jour ; leurs détails suivront dans un avis ultérieur. Les numéros d'appel système, structures et codes d'erreur de la rc.4 sont inchangés, sauf indication ci-dessous.

### Modifié
- `kernel/version.h` est à `1.0.0-rc.5`.
- `tools/prev/` contient l'instantané de la v1.0.0-rc.4.
- **Une structure que le noyau ne fait que remplir** (`stat`, `dir_read`, `sysinfo`, `wait_status`) accepte toute taille depuis la taille connue jusqu'à 4096 octets et n'exige plus que les octets au-delà de la fin soient à zéro : un programme compilé pour une 1.x ultérieure qui passe sa structure plus grande échouait au hasard sur la 1.0 quand sa pile contenait des déchets à cet endroit. Le noyau écrit la partie connue et `size` revient comme le nombre d'octets écrits (`wait_status` rendait auparavant la taille de l'appelant). Les structures que le programme remplit gardent l'ancienne règle (docs/compatibility.md, R5).
- Un `kill` du shell système par tout autre processus donne `-EPERM` (c'était autorisé). Un `kill` d'un processus encore en cours de création donne `-ESRCH`, pour tout le monde sauf son créateur.
- Le résultat d'un appel système circule dans un `uintptr_t` large comme un registre dans libnos (`nos_arch_syscall()`), de sorte que `nos_mem_reserve()` conserve une adresse entière sur un portage 64 bits.
- docs/abi-review-1.0.md contient la revue de la rc.4 et ce qui a été décidé pour chaque question : ce qui a changé, et ce qui est corrigé tel quel et pourquoi ; docs/compatibility.md R11 liste les règles mises par écrit (FS et GS, descripteurs 0 à 2, transferts partiels, les listes d'erreurs, les appels hors de la promesse).

### Corrigé
- Sécurité : des correctifs dans le noyau, dans la façon dont un processus est créé et terminé, dans le verrou du disque et dans le démarrage d'un nouveau programme (détails dans un avis ultérieur).

<!-- entry-sha256: a64190933422b042 -->
## [1.0.0-rc.4] - 2026-12-23 - Phase 35: un correctif à la troisième version candidate

La quatrième version candidate de la 1.0 : un correctif de plus dans le code d'entrée du noyau, que la rc.3 avait modifié. Les numéros d'appel système, structures et codes d'erreur de la rc.3 sont inchangés. Elle contient un correctif de sécurité : toute personne sur la rc.3 devrait mettre à jour ; les détails suivront dans un avis ultérieur.

Inclut les correctifs de la 0.34.5 (branche de maintenance `release-0.34`, entrée ci-dessous).

### Modifié
- `kernel/version.h` est à `1.0.0-rc.4`.
- `tools/prev/` contient l'instantané de la v1.0.0-rc.3.
- Le journal des modifications contient les releases de la branche de maintenance `release-0.34` (0.34.2 à 0.34.5) sous les versions candidates, classées par version, et chaque candidate dit lesquelles elle inclut. CLAUDE.md a la règle pour les suivantes.

### Corrigé
- Sécurité : un correctif dans le code d'entrée du noyau, dans la partie ajoutée par la rc.3 (détails dans un avis ultérieur).

<!-- entry-sha256: 6b5dbf8704d5972c -->
## [1.0.0-rc.3] - 2026-12-22 - Phase 35: revue de la deuxième version candidate

La troisième version candidate de la 1.0, issue de deux revues de la rc.2. Elle contient des correctifs de sécurité : toute personne sur une version candidate antérieure devrait mettre à jour ; leurs détails suivront dans un avis ultérieur. Les numéros d'appel système et les structures de la rc.2 sont inchangés ; trois codes d'erreur ont changé (ci-dessous).

Inclut les correctifs de la 0.34.4 (branche de maintenance `release-0.34`, entrée ci-dessous).

### Modifié
- `kernel/version.h` est à `1.0.0-rc.3` ; selftest à 55 tests.
- `tools/prev/` contient l'instantané de la v1.0.0-rc.2.
- Un appel de tube avec tous les tubes occupés donne `-EAGAIN` (au lieu de `-ENOMEM`), `open` d'un répertoire donne `-EISDIR` (au lieu de `-ENOENT`), `write_file` sur un fichier du ramfs donne `-EROFS` (au lieu de `-EBADF`).
- La taille 1.0 d'une structure reste acceptée quand une 1.x ultérieure lui ajoute des champs (docs/compatibility.md, R5).
- `errno.h` de la bibliothèque C définit tous les `NOS_E*`.
- La bibliothèque C a `nos_debug_syscall_dirty()` pour les tests : un appel brut fait avec DS/ES nuls et le drapeau de direction positionné.
- `fb_info_t` reste à 16 octets sans champ de taille : en savoir plus sur l'écran passerait par un nouvel appel.

### Corrigé
- Sécurité : des correctifs dans le code d'entrée du noyau et dans des situations de concurrence entre processus (détails dans un avis ultérieur).
- `read` sur un tube renvoie ce qu'il contient ; il attendait davantage quand exactement un bloc interne avait été écrit.
- `kill` attend que la cible sorte d'une opération du système de fichiers, de sorte qu'un renommage ou une écriture n'est jamais laissé à moitié fait.
- Une écriture de fichier entier met la nouvelle chaîne de clusters sur le disque avant que l'entrée de répertoire pointe dessus ; sur un disque plein, le fichier est d'abord vidé.
- Le cache d'écriture du disque est vidé après les écritures brutes et un formatage, et avant le redémarrage et l'extinction.
- Une partition qui dépasse la fin du disque est ignorée.
- `disk_io` et `disk_format` revérifient la présence d'un volume monté une fois qu'ils détiennent le disque.
- Le secteur de configuration de démarrage d'un volume FAT16 n'est utilisé que s'il est vide ou appartient à BooleOS.
- Les touches multimédia et autres touches non mappées ainsi que la touche Pause ne tapent rien ; un relâchement de touche ou de bouton n'est jamais perdu à cause d'une file pleine ; un paquet de souris PS/2 à moitié reçu est jeté.
- Un emplacement réservé à un nouveau processus est lié à son créateur dès qu'il est réclamé.
- Une extension du tas qui échoue rend ses pages.
- Les cas de test `fat32` et `installer` attendent le selftest jusqu'à 600 s sous Bochs (l'exécution de `fat32` a pris 300 s et a expiré sur la CI).

<!-- entry-sha256: 2576828235ebc18d -->
## [1.0.0-rc.2] - 2026-12-21 - Phase 35: revue de la version candidate

Une deuxième version candidate : la revue de la `rc.1` a trouvé des problèmes de sûreté mémoire et de concurrence dans le noyau et quelques aspérités dans l'interface. Ils sont corrigés ici. L'ABI est toujours la candidate 1.0 et sera figée à la `v1.0.0`.

Inclut les correctifs de la 0.34.2 et de la 0.34.3 (branche de maintenance `release-0.34`, entrées ci-dessous).

### Sécurité
- Des correctifs de sûreté mémoire et d'ordonnancement dans le noyau : l'écran, le tas, le système de fichiers FAT, le démarrage et la sortie des processus, `kill`, les tubes, l'installateur et les piles. Comme le demande `SECURITY.md` pour un correctif critique, le code, le tag et l'image sortent ensemble et l'explication suit quelques jours après la release.

### Modifié
- **`SYS_MEMINFO` (7) et `nos_meminfo` ont disparu.** Il était déjà obsolète : utilisez `sysinfo`. Le numéro n'est jamais réutilisé. `SYS_PAGEREF` reste comme appel de test hors de la promesse.
- **Une seule règle pour la taille d'une structure** dans tous les appels qui en ont une : plus petite que celle du noyau, c'est `EINVAL` ; plus grande n'est acceptée que si les octets supplémentaires sont à zéro (docs/compatibility.md, R5). `disk_info`, `disk_io`, `disk_format` et `icmp_echo` exigeaient auparavant la taille exacte.
- **Une nouvelle erreur, `EROFS` (30)**, pour les fichiers de l'image de démarrage : une écriture, un `unlink` ou un `rename` qui répondait `EBADF` ou `ENOENT`.
- La pile noyau d'un processus fait 8 Ko, et la pile utilisateur a une page de garde en dessous.
- `kernel/version.h` est à `1.0.0-rc.2` ; `tools/prev/` contient l'instantané de la v1.0.0-rc.1.

### Corrigé
- `boot_image` avec une longueur de 0 renvoie 0. `wait` sur son propre pid renvoie `EINVAL` au lieu de ne jamais revenir. `stat("/")` fonctionne sans disque. Un programme sans le focus clavier ne vide plus la file d'entrée du programme au premier plan avec le bit flush. `chdir` et `rmdir` du même répertoire ne peuvent pas se croiser. Le journal des appels inconnus sur le port série s'arrête après 32 lignes. Un disque ATA mort est abandonné après environ 16 secondes, et non des minutes.
- La note du programme : une clé de 32 ou plus donnée deux fois est refusée, la vérification de la note refuse un fichier qui n'est pas un exécutable i386, et le point d'entrée doit être dans un segment chargé. `NOS_APP_INFO` est un global, si bien qu'un second provoque une erreur d'édition de liens, et un nom ou une version trop long arrête la compilation.
- `release_checklist` ordonne les versions candidates, de sorte que `rc.1` compte comme antérieure à `rc.2` quand il vérifie l'instantané de la release précédente.
- Commentaires et documentation erronés : la limite d'argument de `spawn`, les tailles de la note, la taille de la pile, les noms de `getcwd`, un message de porte d'IRQ, le fichier du gestionnaire de défaut de page, et où tourne `make test`.

### Ajouté
- Un cas du selftest pour le blit hors écran, la règle de taille, `EROFS`, le `wait` sur l'appelant et `boot_image` de longueur 0, et trois cas dans le test hôte du chargeur ELF.

<!-- entry-sha256: 9dbe83b630376633 -->
## [1.0.0-rc.1] - 2026-12-14 - Phase 35: version candidate de l'ABI 1.0

Ceci est une version candidate, pas la 1.0. L'interface entre les programmes et le noyau est fixée à l'ABI 1.0, mais elle peut encore changer pendant les tests des candidates ; elle sera figée à la `v1.0.0`.

Inclut les correctifs de la 0.34.1 (démarrage UEFI, entrée ci-dessous).

### Ajouté
- **DOOM prêt à lancer.** L'image de démarrage contient `freedoom1.wad`, le premier niveau de Freedoom 0.13.0, censuré (sans sang, restes, cadavres ni décorations gore) et réduit à 5,7 Mo, avec sa licence. `run doom` et la nouvelle tuile DOOM de Raster le lancent, et un WAD sur le disque est prioritaire. La tuile demande quel WAD jouer quand il y en a plusieurs. Un écran de chargement montre les touches pendant la lecture du fichier du jeu.
- **Une démo pour le site** (`tools/make_demo.sh`) : BooleOS sans le petit WAD, et un disque avec tout le Freedoom censuré, Phase 1 et Phase 2, découpé en morceaux zstd que v86 télécharge à mesure qu'ils sont lus (docs/demo.md).
- **Nouveaux appels système :** `wait_status` (comment un processus s'est terminé), `stat` et `dir_read` (type et taille de fichier, listage de répertoire sous forme de données), `spawn` (un programme avec son argument, son entrée et sa sortie en un seul appel), `sysinfo` (mémoire en 64 bits) et `rename`, pour que `mv` déplace fichiers et répertoires sans les copier (docs/syscalls.md).
- **Noms de fichiers longs** sur FAT16 et FAT32, jusqu'à 255 caractères. Les chemins et les noms de programmes vont jusqu'à 255 octets.
- **Un guide pour écrire une application BooleOS** (docs/app-guide.md).
- Tous les contrôleurs USB (xHCI) sont essayés, si bien qu'un clavier sur un portable avec Thunderbolt est trouvé.
- Le selftest sur une machine sans disque utilisable saute les tests de fichiers et se termine par la liste de ce qui a échoué.

### Modifié
- **L'ABI est la candidate 1.0** (docs/abi-review-1.0.md) : la note du programme est obligatoire, et un programme compilé avant la 1.0 est refusé avec « recompile it ». `uptime` (6) et `ping` (37) sont supprimés et leurs numéros restent inutilisés ; `meminfo` est obsolète.
- **Les programmes sont des `.bapp`** au lieu de `.elf` (toujours de l'ELF à l'intérieur). Un répertoire d'application contient `I686.BAPP`.
- **La note du programme est faite d'entrées clé/valeur**, avec sa propre version d'ABI et, en option, un nom, une version et des besoins ; un programme qui a besoin d'un écran graphique ou de SSE2 que la machine n'a pas le dit au lieu d'échouer.
- **`run` attend le programme** et Ctrl+C le termine ; `run <program> &` le garde en arrière-plan.
- **Les gros fichiers s'ouvrent beaucoup plus vite :** une lecture ne reparcourt plus la chaîne FAT depuis le début du fichier.
- `README.md` est réécrit pour les nouveaux venus dans le projet ; l'index technique est `docs/README.md`.
- Les vulnérabilités se signalent par le signalement privé de vulnérabilités de GitHub, et un correctif critique sort avec le code, le tag et l'ISO ensemble.

### Corrigé
- Les appels système renvoient des codes d'erreur précis là où ils renvoyaient -1 ou `EIO` (disque plein, fichier supprimé ou fermé, tube cassé, nom trop long, argument trop long, mauvaises valeurs de `gotoxy` ou `pci_find`). Un chemin plus long que la limite est refusé au lieu d'être coupé, ce qui pouvait agir sur un autre fichier.
- Les appels de libnos qui jetaient le résultat du noyau le renvoient maintenant.
- `exec_pipe` ne garde plus une copie ouverte de son entrée quand il échoue à mi-chemin.
- Le noyau copie le bloc d'informations du chargeur d'amorçage avant le démarrage de la pagination. GRUB peut le laisser au-dessus de 8 Mo, où la lecture de la ligne de commande finissait plus tard en défaut de page au démarrage.
- Le test `uefi_boot` lit le menu GRUB d'un firmware à console large (l'OVMF de Fedora).

<!-- entry-sha256: 83d609bc4f96d763 -->
## [0.34.7] - 2026-12-26 - Correctif de sécurité [release-0.34]

Une sixième version de maintenance sur la ligne 0.34 : un correctif de sécurité dans le noyau, le même que dans la 1.0.0-rc.7, sans changement de l'ABI des appels système ni nouvelle fonctionnalité. Les programmes compilés pour la 0.34 tournent sans modification. Toute personne sur la 0.34.6 devrait mettre à jour ; les détails du correctif suivront dans un avis ultérieur.

### Modifié
- `kernel/version.h` est à `0.34.7`.

### Corrigé
- Sécurité : un correctif dans le noyau, dans la façon dont un processus est créé (détails dans un avis ultérieur).

<!-- entry-sha256: ed4055695f835279 -->
## [0.34.6] - 2026-12-26 - Correctifs de sécurité [release-0.34]

Une cinquième version de maintenance sur la ligne 0.34 : des correctifs de sécurité dans le noyau rétroportés depuis la 1.0.0-rc.5 et la 1.0.0-rc.6, sans changement de l'ABI des appels système ni nouvelle fonctionnalité. Les programmes compilés pour la 0.34 tournent sans modification. Toute personne sur la 0.34.5 devrait mettre à jour ; les détails des correctifs suivront dans un avis ultérieur.

### Modifié
- `kernel/version.h` est à `0.34.6`.
- Un `kill` attend tant que sa cible est dans `fork`, `exec`, une écriture de fichier entier, un listage de répertoire, `pipe`, une réservation de mémoire ou une opération du système de fichiers, et la termine dès que l'appel est fini. Un `kill` d'un processus encore en cours de création renvoie « no such process ».
- Le selftest a 53 tests.

### Corrigé
- Sécurité : des correctifs dans le noyau, dans la façon dont un processus est créé et terminé, dans ses fichiers ouverts, dans le verrou du disque, dans le démarrage d'un nouveau programme et dans la lecture d'un fichier en cours de réécriture (détails dans un avis ultérieur).

<!-- entry-sha256: 1e605d66356a7b00 -->
## [0.34.5] - 2026-12-23 - Correctifs de sécurité [release-0.34]

Une quatrième version de maintenance sur la ligne 0.34 : un correctif de plus dans le code d'entrée du noyau, sans changement de l'ABI des appels système ni nouvelle fonctionnalité. Les programmes compilés pour la 0.34 tournent sans modification. Toute personne sur la 0.34.4 devrait mettre à jour ; les détails du correctif suivront dans un avis ultérieur.

### Modifié
- `kernel/version.h` est à `0.34.5`.

### Corrigé
- Sécurité : un correctif dans le code d'entrée du noyau, dans la partie ajoutée par la 0.34.4 (détails dans un avis ultérieur).

<!-- entry-sha256: 0e526c22368cbc91 -->
## [0.34.4] - 2026-12-22 - Correctifs de sécurité [release-0.34]

Une troisième version de maintenance sur la ligne 0.34 : des correctifs de sécurité dans le code d'entrée du noyau et dans des situations de concurrence entre processus, rétroportés depuis la ligne 1.0, sans changement de l'ABI des appels système ni nouvelle fonctionnalité. Les programmes compilés pour la 0.34 tournent sans modification. Toute personne sur une release 0.34 antérieure devrait mettre à jour ; les détails des correctifs suivront dans un avis ultérieur.

### Modifié
- `kernel/version.h` est à `0.34.4` ; selftest à 52 tests.
- La bibliothèque C a `nos_debug_syscall_dirty()` pour les tests : un appel brut fait avec DS/ES nuls et le drapeau de direction positionné.
- Banc de test : le cas `fat32` attend jusqu'à 600 s (au lieu de 300 s) le selftest sur le disque FAT32, qui prend environ 5 minutes sous Bochs sur un runner de CI.

### Corrigé
- Sécurité : des correctifs dans le code d'entrée du noyau et dans des situations de concurrence entre processus (détails dans un avis ultérieur).
- Un emplacement réservé à un nouveau processus est lié à son créateur dès qu'il est réclamé.
- `disk_io` et `disk_format` revérifient la présence d'un volume monté une fois qu'ils détiennent le disque.
- `fork()` copie la table des fichiers et compte les extrémités de tubes avec les interruptions coupées jusqu'à ce que le fils soit prêt.

<!-- entry-sha256: c741d6521b4acb10 -->
## [0.34.3] - 2026-12-22 - Correctifs de sécurité [release-0.34]

Une deuxième version de maintenance sur la ligne 0.34 : d'autres correctifs de concurrence et de sûreté mémoire du noyau rétroportés depuis la ligne 1.0, sans changement de l'ABI des appels système ni nouvelle fonctionnalité. Les programmes compilés pour la 0.34 tournent sans modification. Les détails des correctifs suivront dans un avis ultérieur.

### Corrigé
- `fork()` ne rend le fils exécutable qu'après la copie de ses fichiers, de sorte que le minuteur ne peut plus exécuter un fils avec la table de fichiers de l'ancien propriétaire de l'emplacement.
- Un programme tué à l'intérieur d'un appel disque ne laisse plus le disque marqué comme occupé, et `kill` ne termine un processus que si son emplacement contient toujours le pid qu'il a cherché (fermer les fichiers de la victime peut mettre en sommeil, et l'emplacement peut être réutilisé entre-temps).
- L'emplacement d'un processus n'est libéré qu'après que les pilotes du disque, du système de fichiers et des tubes ont abandonné leurs pointeurs vers lui, de sorte qu'un nouveau processus ne peut pas hériter du verrou ou de l'entrée d'attente d'un processus mort.
- Un tube avec plusieurs lecteurs ou écrivains les réveille tous ; un processus mort pendant qu'il attendait sur un tube n'y reste plus désigné.
- Démapper une page utilisateur efface son entrée de table des pages avant que le cadre retourne dans la réserve, interruptions coupées ; un descripteur de fichier relit le premier cluster et la taille du fichier quand un autre descripteur l'a réécrit ou tronqué, au lieu de suivre une chaîne de clusters libérée.
- L'entrée d'un appel système s'exécute avec les interruptions coupées jusqu'à ce que l'appel ait lu ses registres sauvegardés, pour que l'appel d'un autre processus ne puisse pas les remplacer entre-temps.

### Modifié
- `kernel/version.h` est à `0.34.3`.
- Banc de test : le cas `installer` attend jusqu'à 600 s (au lieu de 300 s) l'installation et le selftest du système installé, qui prennent environ 5 minutes sous Bochs sur un runner de CI.

<!-- entry-sha256: ce64a84cdb13e3af -->
## [0.34.2] - 2026-12-21 - Correctifs de sécurité [release-0.34]

Une version de maintenance sur la ligne 0.34 : des correctifs de sûreté mémoire et de concurrence dans le noyau rétroportés depuis la ligne 1.0, sans changement de l'ABI des appels système ni nouvelle fonctionnalité. Les programmes compilés pour la 0.34 tournent sans modification. Toute personne sur la 0.34.1 devrait mettre à jour ; les détails des correctifs suivront dans un avis ultérieur.

### Corrigé
- Les appels de dessin du framebuffer découpent chaque rectangle et ligne de pixels en arithmétique 64 bits, de sorte qu'une ligne ou un rectangle qui se termine à gauche ou au-dessus de l'écran ne dessine rien, et un mode de framebuffer dans lequel le pilote ne peut pas dessiner garde la console texte.
- L'allocateur du tas du noyau garde sa liste de blocs cohérente quand le minuteur change de processus au milieu d'un appel système.
- Un volume FAT avec un secteur de démarrage endommagé ou hostile (des tailles qui débordent 32 bits, une taille de cluster qui n'est pas une puissance de deux) ou une chaîne FAT endommagée (un lien hors du volume, une chaîne qui boucle) est refusé ou termine la chaîne, au lieu de lire ou d'écrire hors du volume ou de la FAT en cache ; une taille de fichier proche de 4 Go ne fait plus boucler une longueur de lecture. Une entrée du ramfs dont le décalage plus la taille déborde est traitée comme corrompue.
- L'argument de `exec()` est transmis au nouveau processus au lieu de passer par une seule variable globale du noyau, de sorte que deux programmes démarrés à peu près au même moment ne peuvent plus recevoir l'argument l'un de l'autre.
- Une pile noyau fait 8 Ko au lieu de 4 Ko, qu'une chaîne d'appels profonde du système de fichiers pouvait épuiser.

### Modifié
- `kernel/version.h` est à `0.34.2`.
- La CI tourne aussi sur la branche de maintenance `release-0.34`, avec la porte de release.
- Banc de test : le lecteur du menu UEFI accepte les positions de curseur à trois chiffres de l'OVMF de Fedora (le cas `uefi_boot` échouait sur un hôte qui l'utilise).

<!-- entry-sha256: ac404c4ff238c704 -->
## [0.34.1] - 2026-12-14 - Démarrage UEFI

### Ajouté
- Cas de test `uefi_boot` : chaque entrée GRUB démarre sous un firmware UEFI (OVMF) jusqu'à un écran contenant du texte. Le banc peut démarrer n'importe quel cas sous UEFI (`Vm(uefi=True)`) et lire le menu UEFI de GRUB sur le port série.

### Modifié
- `tools/prev/` contient l'instantané de la v0.34.0, si bien que l'entrée GRUB « previous release » est la v0.34.0.

### Corrigé
- Écran noir après GRUB sur les machines UEFI (vu avec la 0.34.0 sur un vrai portable) : les entrées mode texte, Safe Mode et version précédente demandaient à GRUB le mode texte VGA, que l'UEFI n'a pas, si bien que le noyau écrivait sur un écran que rien n'affichait. Sous UEFI, elles gardent maintenant le framebuffer de GRUB et le noyau y dessine sa console texte.
- Un framebuffer au-dessus de 4 Go, que le firmware UEFI de machines récentes peut fournir, était refusé et le noyau se rabattait sur le mode texte VGA (noir sous UEFI). Il est maintenant mappé avec des pages de 4 Mo PSE-36 (`vmm_map_mmio64()`) quand le processeur a PSE-36.
- Un gros ramfs que GRUB chargeait au-dessus des 8 premiers Mo (cela arrive sous UEFI) faisait planter le démarrage avec un défaut de page lors de son montage. Le noyau lit maintenant le module à travers la correspondance directe de la RAM, ou la fenêtre des périphériques au-delà.

<!-- entry-sha256: f7e0f26b0271ce44 -->
## [0.34.0] - 2026-12-13 - Phase 34: Le portage de DOOM

### Ajouté
- DOOM (docs/doom.md) : `run doom`, le moteur doomgeneric (GPL-2.0-or-later) avec une couche machine BooleOS écrite sur libnos. Aucune donnée de jeu n'est incluse : vous apportez `doom1.wad` ou Freedoom. Nouveau cas `doom` ; `portable_build` compile aussi le portage pour x86-64.
- Une bibliothèque C pour les programmes (MIT) : `<stdio.h>` avec `FILE`, `<stdlib.h>` avec `malloc`, `<string.h>`, `<ctype.h>`, `<errno.h>` et quelques autres, dans `libnosc.a` ; `printf` accepte `%f` (docs/sdk.md « The C library »).
- Appels système `SYS_MEM_RESERVE` (50) : un bloc de mémoire mise à zéro par programme, jusqu'à 64 Mo, et `SYS_SLEEP` (51) : arrêter l'appelant pendant au moins N millisecondes. libnos `nos_mem_reserve()` et `nos_sleep()` ; ABI des appels système 0.34.
- Selftest à 51 tests ; `abicheck` exerce les nouveaux appels et la bibliothèque C, et sa compilation 0.34 est conservée dans `tools/compat/0.34/`.

### Modifié
- Tant qu'un programme a l'écran, seul ce programme lit le clavier ; auparavant, le shell qui avait démarré un programme graphique avec `run` lisait aussi ses touches.
- `tools/prev/` contient l'instantané de la v0.33.0, si bien que l'entrée GRUB « previous release » est la v0.33.0.

### Corrigé
- Un ramfs de plus d'environ 650 Ko était corrompu au démarrage : GRUB le chargeait juste après le noyau, sous l'IDT et le bitmap de l'allocateur de pages, qui écrasaient ensuite sa fin. L'image du noyau réclame maintenant la mémoire jusqu'à 4 Mo, de sorte que les modules sont chargés au-dessus.
- Banc de test : Bochs pouvait s'interrompre au démarrage (« buffer overflow detected » dans le thread de son mixeur, sur les hôtes sans carte son), il reçoit donc maintenant des pilotes son factices ; un écran qui ne change pas ne fait plus expirer le pilote ; les tests `safemode` et `prev_release` sur Bochs ne ratent plus le menu de GRUB (Bochs peut épuiser son compte à rebours de 3 s entre deux lectures d'écran, ces deux-là démarrent donc une copie de l'ISO dont le menu attend une touche, et ils lui laissent 90 s pour apparaître) ; Bochs a 90 s pour ouvrir son affichage ; le test `framebuffer` attend que la bannière de plantage soit dessinée avant de comparer les pixels ; le test `raster` appuie de nouveau sur Esc si `inputmon` a perdu le premier pendant son démarrage ; le test `installer` ne tape plus sa commande suivante pendant que l'installation imprime encore ; les VM Bochs démarrent maintenant une à la fois jusqu'à ce que chaque affichage écoute, car deux démarrant en même temps pouvaient prendre le même port RFB et l'une d'elles mourait au démarrage (4 des 100 démarrages de `stability` sur la CI).

<!-- entry-sha256: 0e0add35b56357df -->
## [0.33.0] - 2026-12-13 - Phase 33: La suite de tests hors de QEMU

La suite de tests automatiques tourne aussi sur Bochs, sans écran, à côté de QEMU, et les premières exécutions ont trouvé deux vrais bogues : une interruption parasite qui faisait planter le noyau et un écran noir sur une carte graphique sans VBE. VirtualBox est laissé pour plus tard : il lui faut une virtualisation matérielle que les hôtes de test n'ont pas.

### Corrigé
- **Une IRQ 7 ou 15 parasite faisait planter le noyau.** Le PIC 8259 lève sa ligne la plus basse quand une demande disparaît avant que le processeur l'acquitte ; l'IDT n'avait des portes que pour les cinq lignes ayant un pilote, si bien qu'une IRQ 7 parasite tombait sur une entrée vide (#GP, code d'erreur 0x13B). Chaque ligne du PIC a maintenant un stub d'entrée et une porte (`arch/x86/isr.asm`, `arch/x86/idt.c`), et `irq_handler()` lit le registre des interruptions en service du PIC : une 7 ou 15 parasite est comptée dans `g_spurious_irqs` et ne reçoit pas d'EOI (une 15 parasite reçoit seulement celui du maître). Trouvé par le pilote Bochs, où cela arrivait juste après le démarrage de la souris PS/2 ; un vrai PC peut faire de même. Nouveau cas `spurious_irq` (docs/arch.md « Spurious interrupts »).
- **Écran noir sur un VGA sans VBE.** Le module vidéo `vga` de GRUB répondait à la demande du noyau d'un framebuffer 1024x768x32 avec du 640x480 en 16 couleurs ; le noyau ne dessine que sur un framebuffer 24 ou 32 bpp, il se rabattait donc sur le texte VGA dans une carte en mode graphique, et seul le port série montrait quelque chose. Le menu GRUB (`tools/grub.cfg.in`) et le `core.img` du système installé chargent maintenant les pilotes vidéo de GRUB sans `vga`, si bien qu'un tel PC reste en mode texte et que la console texte s'affiche. Trouvé par le pilote Bochs ; `boot_ok` exige maintenant la bannière du shell à l'écran.

### Ajouté
- **La suite de tests sur Bochs (Phase 33, docs/testing.md « Test drivers »).** `tools/test/bochs_driver.py` : Bochs 2.7 avec SeaBIOS et son VGA PCI sans VBE, COM1 vers un fichier, les touches en événements KeyEvent RFB, l'écran relu depuis les pixels RFB d'après la police du BIOS VGA, la mémoire invitée par le débogueur de Bochs. `run.py --driver bochs`, `make test DRIVER=bochs`, `make test-bochs`, `make test-stable DRIVER=bochs`. Ce qui manque à Bochs (AHCI, USB, QMP, le stub gdb, la capture d'images) est signalé comme SKIP avec une raison, jamais comme PASS ; un cas peut nommer les pilotes sur lesquels il tourne (`DRIVERS`). `--driver virtualbox` est signalé comme SKIP : VirtualBox a besoin de VT-x ou d'AMD-V, que les hôtes de test n'ont pas.
- Job de CI `bochs` : `make test` sur Bochs sur chaque branche, `make test-stable DRIVER=bochs` sur `stable`.
- Cas `driver_check` : un minuscule noyau Multiboot2 (`tools/test/drivercheck/`) prouve sur chaque pilote que le série, l'écran et les touches fonctionnent, qu'une triple faute est signalée comme un échec et qu'un noyau muet fait expirer une attente.
- `tools/compat/0.33/` : l'`abicheck` de cette release, exécuté par le cas `compat` sur tous les noyaux suivants.

### Modifié
- `kernel/version.h` est à `0.33.0`, phase 33. L'ABI des programmes reste à 0.32 : aucun appel système n'a changé.
- Le banc de test : une VM dont le processus a disparu ou dont QEMU signale un état mort (`query-status`) fait échouer l'attente immédiatement au lieu d'expirer ; `fat32` et `installer` mettent leur disque sur AHCI là où le pilote l'a et sur IDE sinon ; `stability` fait 100 démarrages sans USB sur Bochs ; `prev_release` est un SKIP sur Bochs tant que `tools/prev/` contient une release antérieure à la 0.33.0, puisque ces noyaux ont le plantage de l'IRQ 7 parasite. Bochs tourne avec `clock: sync=slowdown`, si bien qu'un runner de CI lent ne laisse plus le compte à rebours de GRUB s'épuiser avant que le menu soit lu, et un Bochs qui meurt au démarrage montre la fin de son journal dans l'échec.
- Le message de démarrage pour l'IDT indique maintenant `[3] IRQ gates (32-47)`.
- `tools/prev/` contient l'instantané de la v0.32.0 (noyau et ramfs compilés depuis l'arbre `v0.32.0` dans un worktree propre), si bien que l'entrée GRUB « previous release » de la version suivante est la v0.32.0.

<!-- entry-sha256: 5e22976e565662a6 -->
## [0.32.0] - 2026-12-12 - Phase 32: FAT32 et un installateur

Le pilote FAT lit et écrit le FAT32 à côté du FAT16, trouve son volume dans une partition MBR, et un installateur met BooleOS sur un disque vierge qui démarre ensuite seul, avec GRUB et sans ISO.

### Ajouté
- **FAT32 (Phase 32-A, `docs/filesystem.md`).** Le pilote FAT (`kernel/fs/fat16.c`, nom conservé) monte le FAT16 et le FAT32, choisis d'après le nombre de clusters comme le dit la spécification FAT : entrées FAT de 28 bits, le répertoire racine comme une chaîne de clusters qui grandit quand elle est pleine, la moitié haute du premier cluster dans les entrées de répertoire, le compte de clusters libres et l'indication du prochain libre de FSInfo tenus à jour, et seuls les secteurs de FAT modifiés réécrits (auparavant, chaque vidage écrivait toute la FAT dans chaque copie). Sur FAT32, le secteur de configuration de démarrage passe au secteur 2, parce que le secteur 1 est FSInfo. `tools/make_disk.sh` crée un disque FAT32 de 64 Mo et un disque creux de 3 Go ; le nouveau cas `fat32` exécute le selftest sur FAT32, fait grandir la racine, vérifie l'image avec `fsck.vfat` et monte le volume de 3 Go. Les disques FAT16 fonctionnent comme avant.
- **Disques partitionnés (Phase 32-B, première étape).** `kernel/fs/volume.c` trouve le volume FAT : au secteur 0 comme avant (un « superfloppy »), ou, quand le secteur 0 est un MBR, dans la première partition FAT de sa table (types 0x04, 0x06, 0x0E, 0x0B, 0x0C) dont le premier secteur est un secteur de démarrage FAT. Le pilote FAT, le secteur de configuration de démarrage et l'écran disque du Safe Mode comptent à partir de ce début. `tools/make_disk.sh` crée un disque `fat32-mbr` (une partition FAT32 au secteur 2048, comme l'installateur en créera), et le cas `fat32` le démarre sur AHCI, vérifie le fichier qu'il écrit avec mtools et `fsck.vfat`, et vérifie que le MBR et l'espace avant la partition sont laissés intacts.
- **L'installateur (Phase 32-B, `docs/install.md`).** `run install` sur l'ISO met BooleOS sur un disque vierge : le `boot.img` de GRUB dans le MBR avec une partition FAT32 active à partir du secteur 2048, le `core.img` de GRUB (créé à la compilation par `grub-mkimage`) dans l'espace qui la précède, puis le noyau, l'image ramfs et le menu GRUB sur le nouveau volume ; le disque démarre ensuite seul, sans ISO. Il refuse un disque avec un volume monté ou avec des données dans le secteur 0 (`--force` efface ce second cas). Nouveaux appels système 46 à 49 (`SYS_DISK_INFO`, `SYS_DISK_IO`, `SYS_DISK_FORMAT`, `SYS_BOOT_IMAGE`) avec des enveloppes libnos et des structures 64 bits dans `kernel/disk_api.h` ; le noyau formate lui-même en FAT32 (`kernel/fs/fat_format.c`). Nouveau cas `installer` : installe sur un disque AHCI vierge, le vérifie avec `fsck.vfat` et mtools, le démarre sans CD et y exécute le selftest. Selftest à 49 tests : le nouveau vérifie `disk_info` et que les E/S brutes et un formatage sont refusés tant que le volume est monté.
- `tools/compat/0.32/` : l'`abicheck` de cette release, exécuté par le cas `compat` sur tous les noyaux suivants.

### Modifié
- `kernel/version.h` est à `0.32.0`, phase 32. L'ABI des programmes dans `kernel/abi_note.h` est à 0.32, pour les appels système 46 à 49.
- `tools/prev/` contient l'instantané de la v0.31.0 (noyau et ramfs compilés depuis l'arbre `v0.31.0` dans un worktree propre), si bien que l'entrée GRUB « previous release » de la 0.32.0 est la v0.31.0.
- Les Makefiles du noyau et de `user/` suivent les dépendances d'en-têtes (`-MMD -MP`) : modifier un en-tête tel que `kernel/abi_note.h` recompile désormais chaque objet qui l'inclut. Auparavant, une compilation incrémentale gardait des objets périmés (un noyau encore sur l'ancienne ABI avec des programmes sur la nouvelle refusait de démarrer le shell) ; `make test` et `make test-stable` n'étaient pas touchés, puisqu'ils compilent de zéro.
- Le SDK s'appelle Anode (`docs/sdk.md`, `README.md`) ; `ROADMAP.md` prévoit son déplacement dans un dépôt à lui après la 1.0, sous forme de paquet avec le compilateur croisé, libnos et Balun.
- `ROADMAP.md` : nouvelle Phase 35 entre le portage de DOOM et la 1.0 : une revue complète de chaque appel système et structure avant le gel de l'ABI (règles R1 à R13, erreurs, drapeaux, tailles, préparation au 64 bits, nommage, documentation), la correction de ce que DOOM a montré, le gel avec les programmes `compat` 1.0 comme la suite que chaque 1.x réussit, un guide pour écrire des applications, et une version candidate (`v1.0.0-rc.N`) que le propriétaire teste avec DOOM avant que `v1.0.0` soit taguée. `docs/compatibility.md` suit.
- `ROADMAP.md` : nouvelle sous-phase 34-A0, la bibliothèque C dont le moteur DOOM a besoin (stdio sur fichiers, string, ctype, stdlib, `malloc` sur la réservation de 34-B, un sleep), avec la liste tirée du code source du moteur ; la base du moteur est doomgeneric ; la ligne qui disait que le moteur n'a pas besoin de `malloc` est corrigée.

### Corrigé
- Le selftest 47 (état de départ) lisait EFLAGS avec `__builtin_ia32_readeflags_u32()`, que certaines compilations de GCC 13 (le GCC 13.3 d'Ubuntu 24.04 à `-O2`, trouvé par le fil de Balun) traduisent par un `pop` vers un emplacement relatif à `esp` décalé de 4 octets par rapport à celui où le test le lit ensuite, si bien que le test échouait sur un noyau correct. Il appelle maintenant le nouvel assistant de libnos `nos_debug_flags()`, dont le code machine est dans `user/lib/arch/<arch>/nos_arch.h` et renvoie la valeur dans un registre. Le GCC 13.2 i686-elf qui compile les releases n'était pas touché.

<!-- entry-sha256: e2996da84bd16f52 -->
## [0.31.0] - 2026-12-12 - Phase 31: Peaufinage général

Les programmes peuvent utiliser la virgule flottante, démarrent dans un état connu avec leurs arguments et se déplacent dans un fichier, ce dont le portage de DOOM a besoin. Le shell reçoit les commandes de fichiers qui lui manquaient et des erreurs plus claires, une souris PS/2 fonctionne à côté de la souris USB, et `exec()` ne perd plus la trace d'un programme qui se termine aussitôt.

### Ajouté

- La virgule flottante pour les programmes (Phase 31, docs/scheduler.md « Floating point ») : le noyau active l'unité x87 (et SSE là où le processeur l'a) au démarrage et sauvegarde les registres de chaque processus à chaque changement. Les programmes et le SDK ne se compilent plus avec `-mno-sse -mno-mmx -mno-80387` ; `float` et `double` utilisent x87 par défaut, `-msse2 -mfpmath=sse` pour SSE.
- `argc`, `argv` et un `envp` vide sur la pile d'un nouveau programme, comme si `_start(int argc, char **argv, char **envp)` avait été appelé (docs/sdk.md « Starting a program »). `void _start(void)` continue de fonctionner. `run prog a b` passe les mots après le nom du programme.
- `SYS_SEEK` (45), libnos `nos_seek()` : déplace la position d'un fichier ouvert, avec le décalage en `int64_t` dans la mémoire utilisateur ; `NOS_ESPIPE` (29) pour un tube ou l'écran. `kernel/file_seek.h` a `NOS_SEEK_SET`, `NOS_SEEK_CUR`, `NOS_SEEK_END`.
- Commandes du shell `rm`, `rmdir`, `cp` et `mv` (docs/shell.md « File commands and error messages »). `cp` refuse de copier un fichier sur lui-même ou sur un fichier en cours d'utilisation ; `mv` copie puis supprime la source, et garde la source si cette suppression échoue.
- `[BOOT] Kernel ready in N ms` avant le démarrage du shell, depuis le démarrage du minuteur ; `boot_ok` le note à côté du temps mural de l'hôte (à titre d'information, sans seuil).
- Cas du banc `shell_files` : les nouvelles commandes de fichiers, un long `echo` et une ligne de 300 caractères.
- Souris PS/2 (`kernel/drivers/ps2_mouse.c`, docs/input.md) : le second port de l'i8042 sur IRQ 12, paquets standard de 3 octets, qui alimente Deflection avec l'identifiant de périphérique 2 (`INPUT_DEV_PS2_MOUSE`), de sorte que Raster et `SYS_INPUT_EVENT` la lisent comme la souris USB. Le journal de démarrage indique `[MOUSE] PS/2 mouse... OK` ou `none`. v86, qui fait tourner le Try It du site, n'a qu'une souris PS/2.
- Plusieurs commandes du shell sur une ligne avec `;` (docs/shell.md).
- Cas du banc `ps2_mouse` : un démarrage sans USB, des mouvements de souris, un clic gauche et un clic droit et une touche enfoncée entre-temps, lus via `inputmon`.
- `tools/compat/0.31/` : l'`abicheck` de cette release, exécuté par le cas `compat` sur tous les noyaux suivants.
- Selftests 46 (la virgule flottante survit à un changement), 47 (état de départ et argc/argv) et 48 (seek) ; 48 tests au total.

### Modifié

- `kernel/version.h` est à `0.31.0`, phase 31. L'ABI des programmes dans `kernel/abi_note.h` est à 0.31, pour `SYS_SEEK`.
- `tools/prev/` contient l'instantané de la v0.30.0 (noyau et ramfs compilés depuis l'arbre `v0.30.0` dans un worktree propre), si bien que l'entrée GRUB « previous release » de la 0.31.0 est la v0.30.0.
- Un programme démarre avec EFLAGS 0x202 et `eax`, `ebx`, `ecx`, `edx`, `esi`, `edi`, `ebp` à zéro, au lieu des drapeaux et registres restants du noyau (docs/compatibility.md R11).
- Les messages d'erreur du shell disent ce qui s'est mal passé en une phrase simple, chacun commençant par le nom de la commande (`kill: no such process`, `shell: command not found: x`).

### Corrigé

- La réécriture d'un fichier ouvert laissait son descripteur pointer sur les anciens clusters libérés du fichier : `vfs_write_all` actualise maintenant le premier cluster et la taille du descripteur.
- L'argument de `SYS_GETARG` était une seule variable globale que le `exec()` suivant écrasait, de sorte qu'un programme qui le demandait tard pouvait obtenir l'argument d'un autre programme. Chaque processus garde maintenant sa propre copie.
- `exec()` pouvait renvoyer 0 pour un programme qui avait démarré : un programme court pouvait s'exécuter, se terminer et libérer son emplacement avant que le noyau lise son pid, et l'écriture du groupe de focus touchait alors l'utilisateur suivant de l'emplacement. Le programme est maintenant créé bloqué et rendu prêt seulement après la lecture de son pid ; `exec_pipe()` et le lanceur de la touche Super font de même.

<!-- entry-sha256: 73079f4311ae451b -->
## [0.30.0] - 2026-12-12 - Phase 30: Deuxième passe de correctifs d'audit

Un plantage dans un programme ne termine plus que ce programme, deux programmes écrivant des fichiers en même temps ne peuvent plus corrompre le disque, et le noyau énonce ses hypothèses sur la machine pour pouvoir être porté. Une touche enfoncée pendant le démarrage de la machine ne laisse plus le clavier mort.

### Ajouté
- Selftest 44, « a fault in a program ends only that program », et 45, « two processes writing files at once do not mix them up » (45 tests).
- `portable_build` vérifie aussi chaque fichier C du noyau pour x86-64 avec les avertissements R8 en erreurs (`-fsyntax-only`, en-têtes d'arch x86 ; il n'y a pas encore d'`arch/x86_64`).
- Cas de test `kbd_early` : arrête le processeur avant la réinitialisation du PIC avec le stub gdb de QEMU (un petit client dans `tools/test/qemu_driver.py`, pas besoin de gdb), met l'octet d'une touche dans le contrôleur PS/2 et vérifie que le clavier fonctionne toujours (docs/testing.md).
- `tools/compat/0.30/` : l'`abicheck` de cette release, exécuté par le cas `compat` sur tous les noyaux suivants.
- `include/arch/page.h` (`ARCH_PAGE_SIZE`, 4096 sur x86) et les assistants de barrière `cpu_wmb()`, `cpu_rmb()` et `cpu_mb()` dans `include/arch/cpu.h`.

### Modifié
- `kernel/version.h` est à `0.30.0`, phase 30.
- `tools/prev/` contient l'instantané de la v0.29.0 (noyau et ramfs compilés depuis l'arbre `v0.29.0` dans un worktree propre), si bien que l'entrée GRUB « previous release » de la 0.30.0 est la v0.29.0.
- **Un plantage dans un programme n'arrête plus la machine** (Phase 30) : une erreur de division, une mauvaise adresse, une faute de protection ou toute autre exception levée en ring 3 ne termine que ce programme. Ses fichiers sont fermés, ses fils récupérés, quiconque l'attend est réveillé, et le journal série et l'écran reçoivent `[FAULT] stopped NAME (pid N): <exception> at 0x..., address 0x...`. Le shell de démarrage est l'exception : rien ne le redémarrerait, une faute à cet endroit mène donc toujours la chaîne de plantage jusqu'au Safe Mode, et c'est ce que teste la commande `crash` du shell. Une NMI, une double faute ou un machine check arrête toujours la machine, où qu'il survienne.
- **FAT16 fait une opération à la fois** (Phase 30) : chaque appel public FAT16 prend un verrou pour toute l'opération, et pas seulement par secteur, si bien que deux programmes écrivant des fichiers en même temps ne peuvent plus tous deux choisir le même cluster libre ou le même emplacement de répertoire. Le verrou endort au lieu de tourner en boucle, est récursif, et est libéré si son propriétaire meurt en le détenant ; avant que l'ordonnanceur tourne (démarrage, Safe Mode), il n'est pas pris.
- **Hypothèses sur la machine dans le noyau** (docs/compatibility.md R8) : la taille de page vient partout de `PAGE_SIZE` au lieu de `0x1000`/`0xFFF` ; les pilotes AHCI, xHCI et e1000 mettent une barrière d'écriture avant de prévenir le périphérique et une barrière de lecture après avoir lu ce qu'il a écrit ; les gestionnaires d'appels système gardent les adresses utilisateur en `uaddr_t` (de la taille d'un pointeur) et les adresses MMIO en `uintptr_t` ; `arch_enter_user()` prend des `uintptr_t`. Les endroits où un pilote s'appuie sur la correspondance 1:1 de la mémoire basse d'i686 le disent dans un commentaire.
- Le ramfs lit son nombre d'entrées octet par octet, et ne garde aucun ramfs si l'image n'est pas alignée sur 4 octets ou si sa table dépasse la fin. `ramfs_count()` et `ramfs_entry()` remplacent la lecture de la table via `ramfs_base` depuis l'extérieur de `ramfs.c`.

### Corrigé
- **Une touche enfoncée pendant le démarrage du noyau ne tue plus le clavier** (trouvé sur la page « Try BooleOS » du site) : Entrée pour quitter le menu GRUB, relâchée pendant que le noyau configurait ses interruptions, laissait son octet dans le contrôleur PS/2 et la réinitialisation du PIC perdait son IRQ1, si bien que le clavier restait muet jusqu'au redémarrage sur v86 et de vrais PC. `keyboard_init()` jette désormais ces octets (l'écran de démarrage dit combien, sur une ligne `[KB]`) et le gestionnaire IRQ1 ignore une interruption sans rien à lire.
- `kmalloc()` arrondissait les tailles avec `& ~3U`, qui ne fait que 32 bits de large : sur une compilation 64 bits, il aurait tronqué toutes les tailles. Les tailles sont maintenant arrondies à la taille d'un pointeur (4 octets sur i686, donc rien ne change ici).
- `release_checklist` comparait la première ligne d'un `ABICHECK.out` stocké avec le numéro de release ; il la compare maintenant avec l'ABI des programmes de `kernel/abi_note.h`, que la 0.30 laisse à 0.29 (aucun appel système n'a changé).
- La situation de concurrence FAT16 documentée depuis la 0.22 (deux processus écrivant le même secteur de répertoire) est fermée par le verrou ci-dessus.

<!-- entry-sha256: 2c787f3f8c77b35f -->
## [0.29.0] - 2026-12-12 - Phase 29: Compatibilité des appels système

Les programmes reçoivent des codes d'erreur nommés, une horloge qui ne reboucle pas, et des appels qui refusent ce qu'ils ne connaissent pas. Désormais, chaque release conserve un programme de test que les noyaux suivants doivent continuer à exécuter sans modification, et une application peut livrer une compilation par architecture dans un seul répertoire.

### Ajouté
- Codes d'erreur (Phase 29, docs/compatibility.md R6) : `kernel/nos_errno.h` les nomme avec les numéros de Linux (`NOS_ENOENT` 2, `NOS_EBADF` 9, `NOS_EINVAL` 22, ...), et un appel système qui échoue renvoie maintenant le code négatif qui dit pourquoi au lieu d'un -1 nu. `docs/syscalls.md` a une section « Errors » avec le sens de chaque code ici. Un programme qui teste `< 0` continue de fonctionner ; un programme qui teste `== -1` ne voit plus la plupart des échecs.
- `SYS_CLOCK` (43) : le temps écoulé depuis le démarrage en nanosecondes, sous forme de `uint64_t` que le programme fournit (R4). L'identifiant d'horloge temps réel est réservé et renvoie `-ENODEV` tant qu'il n'y a pas de pilote RTC. Le noyau garde un compteur de tics 64 bits, si bien que l'horloge ne reboucle pas après 497 jours comme `SYS_UPTIME`.
- `SYS_ICMP_ECHO` (44) : `SYS_PING` avec le délai d'expiration en millisecondes, l'aller-retour en nanosecondes, un champ de taille dans `nos_echo_t` (R5) et des codes d'erreur. Le `ping` du shell l'utilise ; sa sortie est la même.
- libnos : `nos_clock()` et `nos_icmp_echo()`. `nos_setcolor()` et `nos_set_raw_mode()` renvoient maintenant le résultat du noyau.
- Selftest 43, « error codes and the nanosecond clock » (43 tests). Le cas `ahci_disk` lit le total attendu depuis le cas `selftest` au lieu d'un nombre fixe.
- `docs/syscalls.md` a des colonnes *since* et *status* (R12), et `release_checklist` les vérifie : chaque appel a les deux, *since* n'est pas plus récent que la release, et rien n'est `stable` avant la 1.0.
- **Test de compatibilité binaire** (cas `compat` de `make test`, la vérification derrière la promesse de la 1.0) : `tools/compat/X.Y/` conserve des programmes compilés de releases antérieures avec les lignes que chacun doit afficher (`*.out`, une expression régulière par ligne), et le cas exécute chacun d'eux sur le noyau actuel. Il commence avec le `hello` du SDK de la 0.27 (compilé avant que les programmes portent la note ABI) et de la 0.28. Chaque release à partir de la 0.29 ajoute `ABICHECK.ELF`, compilé par le nouveau `user/abicheck.c` : il fait les appels de processus, de fichiers, de tubes et d'horloge et affiche les codes d'erreur reçus, si bien qu'un changement de l'un d'eux dans un noyau ultérieur fait échouer la compilation. `release_checklist` vérifie que les fichiers `ABICHECK` de la release elle-même sont là. Format dans `tools/compat/README.md`.
- `docs/syscalls.md` est découpé : la liste des appels, leurs arguments et résultats est la même sur toutes les architectures, et la section « x86 32-bit binding » dit comment un programme entre dans le noyau sur celle-ci (`int 0x80`, registres). Elle dit aussi quels appels affichent du texte destiné aux humains (`SYS_PS`, `SYS_READDIR`, `SYS_PCI_LIST`, `SYS_USB_LIST`) et ne constituent pas un format à analyser (R11).

### Modifié
- `kernel/version.h` est à `0.29.0`, phase 29.
- L'ABI des programmes est 0.29 (`kernel/abi_note.h`), puisque les valeurs d'erreur et deux nouveaux appels l'ont changée. Un programme 0.28 se charge toujours (politique d'avant la 1.0, R10).
- `SYS_UPTIME` et `SYS_PING` sont obsolètes : ils continuent de fonctionner sans changement jusqu'à ce que la 1.0 les supprime. `fetch` et `sdk/hello.c` lisent le temps avec `nos_clock()`.
- `SYS_SET_RAW_MODE` n'accepte que 0 et 1, et `SYS_SETCOLOR` seulement les couleurs 0 à 15 ; tout le reste donne `-EINVAL` (R5).
- **Des applications avec plus d'une architecture** (`docs/compatibility.md`) : une application peut être un répertoire `NAME.APP` avec un ELF par architecture (`I686.ELF` aujourd'hui) et un `MANIFEST` en `key=value` (nom, version, arches, abi). `run name.app` charge le fichier pour cette machine ; une application sans compilation pour elle échoue avec `-ENOEXEC` et le dit. Le noyau ne lit rien du manifeste : c'est la note ABI de l'ELF qui décide, comme pour tout programme. `tools/mkapp.py` crée le répertoire ; cas `app_dir` de `make test`. Le banc de test peut maintenant mettre des fichiers dans des répertoires sur le disque de test.
- `CLAUDE.md` : deux points de la Definition of Done : une release à partir de la 0.29 stocke ses fichiers `ABICHECK`, et un nouvel appel système reçoit *since*/*status* dans `docs/syscalls.md` et des codes d'erreur nommés.
- Les programmes utilisateur et les exemples du SDK sont liés avec libgcc (`-lgcc`), les assistants entiers du compilateur pour la division 64 bits sur un processeur 32 bits. Un programme qui divisait un `uint64_t` ne passait pas l'édition de liens auparavant.
- `tools/prev/` contient l'instantané de la v0.28.0 (noyau et ramfs compilés depuis le tag `v0.28.0` dans un worktree propre), si bien que l'entrée GRUB « previous release » de la version suivante est la v0.28.0.
- La CI a un second job, `newest-gcc` : `source_rules` et `portable_build` avec la release GCC la plus récente (`gcc:latest`), pour qu'un avertissement que seul un compilateur plus récent donne échoue aussi en CI (docs/testing.md, « CI »).

### Corrigé
- `edit` construisait une ligne de 32 espaces dans un `char[32]` sans place pour le 0 de fin de chaîne. GCC 15 et suivants avertissent à ce sujet (`-Wunterminated-string-initialization`), si bien que `portable_build` échouait sur une machine avec GCC 16 alors que le compilateur plus ancien de la CI passait. Le tableau a maintenant la place pour le 0, et `source_rules` échoue sur tout tableau de `char` qu'une chaîne remplit exactement.

<!-- entry-sha256: b93c6851ffe7fe13 -->
## [0.28.0] - 2026-12-12 - Phase 28: Framebuffer et l'interface graphique Raster

BooleOS démarre par défaut sur un lanceur graphique. La console dessine sur le framebuffer avec la propre police de BooleOS, Raster montre les programmes sous forme de tuiles que vous ouvrez au clavier ou à la souris, et la touche Windows ouvre Raster depuis n'importe où. Les programmes portent maintenant la version d'ABI pour laquelle ils ont été compilés, et le code source suit des règles qui le gardent portable vers les architectures prévues après la 1.0.

### Modifié
- `kernel/version.h` est à `0.28.0`, phase 28.
- `tools/prev/` contient l'instantané de la v0.27.0 (noyau et ramfs compilés depuis le tag `v0.27.0` dans un worktree propre), si bien que l'entrée GRUB « previous release » de la version suivante est la v0.27.0.
- **Les appels système refusent ce qu'ils ne connaissent pas** (`docs/compatibility.md` R5) : `SYS_INPUT_EVENT` renvoie -1 sur un bit de drapeau inconnu, `SYS_FB_TAKE` n'accepte que 0 ou 1, et `SYS_FB_BLIT` vérifie le nouveau champ `reserved` de `fb_rect_t` (24 octets maintenant). Un numéro d'appel système inconnu n'est journalisé que sur le port série ; il affichait aussi une ligne à l'écran auparavant, si bien que n'importe quel programme pouvait y écrire par ce biais.
- Le noyau, les programmes et le SDK se compilent avec `-mno-sse -mno-mmx -mno-80387` : le noyau ne sauvegarde pas encore les registres FPU entre processus (Phase 31), la virgule flottante est donc une erreur de compilation au lieu d'une corruption silencieuse.
- `portable_build` compile aussi avec `-funsigned-char`, `-Wcast-align=strict` et les avertissements de conversion de taille de pointeur en erreurs.
- Les cas de test choisissent les entrées GRUB par leur titre (`grub_boot()` dans `tools/test/qemu_driver.py`), jamais par leur position, puisque le menu diffère entre les compilations nightly, stable et instantanés.
- `sdk/Makefile` et `user/Makefile` acceptent `ARCH` (`x86`) et ajoutent `user/lib/arch/$(ARCH)` au chemin d'inclusion.
- La CI sur `nightly` et `current` exécute les cas de test en trois jobs parallèles (`make test SHARD=k/3`, des groupes équilibrés d'après le `COST` de chaque cas), environ 3,5 minutes au lieu de 7 ; chaque cas tourne toujours une fois. La porte de release sur `stable` est inchangée.
- `run` dit « could not start the program (reason above) » au lieu de « program not found » quand `exec()` échoue, puisque la ligne du noyau au-dessus donne déjà la raison.
- Les lignes de démarrage et de `exec` affichaient les adresses comme `0x0x...` (le message et `console_put_hex()` ajoutaient tous deux `0x`) ; maintenant `0x...` une seule fois.

### Ajouté
- `docs/compatibility.md` : le plan de compatibilité à long terme. Ce que l'ABI promet à partir de la 1.0 (l'interface des appels système du noyau, puisque libnos est liée statiquement), treize règles qui s'appliquent dès maintenant avec la vérification qui fait respecter chacune (structures à disposition fixe, temps et décalages 64 bits, drapeaux inconnus rejetés, appels uniquement via libnos, une compilation de CI pour une seconde architecture), le travail de chaque phase jusqu'à la 1.0, le plan de portage après la 1.0, ce sur quoi d'autres systèmes ont buté et ce qui ne sera pas pris en charge. Lié depuis `README.md` et la Phase 29 dans `ROADMAP.md`.
- **Cathode, une console framebuffer (Phase 28-A).** GRUB configure maintenant un framebuffer linéaire 1024x768x32 (un tag Multiboot2 optionnel, de sorte qu'une machine qui n'en a pas démarre en mode texte comme avant) et `kernel/drivers/cathode.c` y dessine : des pixels, des rectangles et les glyphes de la propre police 5x8 de BooleOS (`tools/font/booleos-5x8.txt`, transformée en `kernel/drivers/font_data.c` par `tools/gen_font.py`). La console 80x25 y est dessinée à l'échelle 2 avec la palette VGA, centrée, de sorte que tout ce qui s'affichait avant a la même apparence. Le framebuffer est mappé dans la fenêtre MMIO du noyau après la pagination. Nouvelle entrée GRUB `BooleOS (text mode)` ; le Safe Mode et l'entrée de la release précédente restent en mode texte. Détails dans `docs/graphics.md`.
- **Raster, le lanceur graphique (Phase 28-B).** `raster` dans le shell : une grille de tuiles choisies avec les flèches et Entrée ou avec la souris USB. Une tuile exécute son programme sur la console et revient après une touche. Les tuiles viennent de `raster.apps` dans le ramfs et de `/apps.txt` sur le disque (`program|label|description`, jusqu'à 64), si bien qu'un nouveau programme apparaît en ajoutant une ligne ; la grille s'adapte à l'écran et se répartit en pages avec PgUp/PgDn, Home/End et des boutons `<` `>` quand il y a plus de tuiles qu'il n'en tient.
- `SYS_FB_INFO` (40), `SYS_FB_TAKE` (41) et `SYS_FB_BLIT` (42) : un programme lit la taille de l'écran, prend l'écran à la console et y copie des pixels. Un processus qui se termine rend l'écran. Enveloppes libnos `nos_fb_info()`, `nos_fb_take()`, `nos_fb_blit()`.
- Le gestionnaire de plantage reprend l'écran avant d'afficher, pour que le texte du plantage apparaisse par-dessus l'image d'un programme. `crash fb` dans le shell le teste.
- **Règles de portabilité pour les programmes (Phase 28-C, `docs/compatibility.md`).** Les programmes n'atteignent le noyau que par libnos ; l'instruction qui entre dans le noyau et l'autre code machine dont libnos a besoin vivent dans `user/lib/arch/x86/nos_arch.h`. `nos_syscall()` et `nos_debug_fault()` remplacent l'assembleur en ligne qu'avaient `selftest` et la commande `crash` du shell. Les structures de l'ABI (`input_event_t`, `fb_info_t`, `fb_rect_t`) ont leurs tailles et décalages vérifiés à la compilation (`kernel/abi.h`). `CLAUDE.md` contient les règles.
- Cas de test `framebuffer` (chaque cellule de la console comparée aux pixels de l'écran, `crash fb`, l'entrée en mode texte), `raster` (les touches et la souris USB dans Raster, vérifiées sur les pixels, plus 27 tuiles sur trois pages depuis un `/apps.txt`) et `portable_build` (libnos, tous les programmes et les exemples du SDK compilés pour x86-64 avec `-Werror`, sans QEMU). `source_rules` échoue aussi sur de l'assembleur dans `user/` ou `sdk/` en dehors de `user/lib/arch/`, et sur un `font_data.c` qui ne correspond pas au fichier de police.
- Le pilote de test lit l'écran depuis le framebuffer aussi bien que depuis le mode texte.
- Selftest 42 : les bits de drapeau inconnus et un champ réservé non nul sont refusés (42 tests au total).
- **Note ABI de BooleOS dans chaque programme** (docs/compatibility.md R10) : libnos ajoute une note ELF de 28 octets (`PT_NOTE`, propriétaire `BooleOS`) avec la version d'ABI pour laquelle le programme a été compilé (`kernel/abi_note.h`, 0.28). `exec()` la lit avant le chargement : un programme compilé pour une ABI plus récente est refusé avec « this program needs BooleOS X.Y or later » ; un programme sans note ou avec une note plus ancienne s'exécute quand même, avec un avertissement sur le journal série seulement. À partir de la 1.0, la note est obligatoire et les programmes compilés avant la 1.0 sont refusés avec « recompile it ».
- Cas de test `abi_note` (une copie marquée 255.0 est refusée, une copie sans note s'exécute) ; `elf_load` vérifie que chaque programme compilé porte la note actuelle et applique la politique à des notes fabriquées à la main.
- **La touche Super (Windows)** ouvre Raster depuis n'importe où : à l'invite du shell, par-dessus un programme démarré depuis le shell, ou par-dessus un programme démarré depuis Raster. Le programme en dessous attend et garde sa place (le shell garde une ligne à moitié tapée), et ne reçoit aucune des touches tapées dans Raster. Super dans Raster le ferme. Nouveau `kernel/launcher.c`, docs/input.md « Super key », cas de test `super_key`.
- Le texte qu'un programme écrit dans la console pendant qu'il possède le framebuffer ne va que dans le journal série, il n'apparaît donc plus dans la console quand celle-ci revient.
- ROADMAP : les fenêtres et Alt+Tab passent dans « After 1.0: windows ».
- **Menu de démarrage :** l'entrée par défaut démarre avec `gui` et le shell ouvre Raster avant sa première invite (Esc, Super ou la tuile de sortie donnent l'invite). « BooleOS (GUI debug) » (compilations nightly uniquement) remplace le « serial debug mode » : le détail série `debug`, le shell, sans Raster. « BooleOS (text mode) » est le shell texte VGA.
- Sous-menu Reboot du Safe Mode : « 3. GUI debug (reset boot failure counter) » écrit une clé `next_boot=guidebug` à usage unique ; le démarrage suivant est un démarrage GUI debug (`[BOOT] GUI debug (asked for in Safe Mode)`), celui d'après est normal. docs/safemode.md « Boot menu », cas de test `boot_menu`.

### Corrigé
- Le compteur d'échecs de démarrage ne revenait à 0 qu'à la première lecture du clavier sur le fd 0. Avec l'entrée par défaut qui ouvre Raster, qui lit des événements d'entrée, un démarrage resté dans Raster comptait comme un démarrage raté, et trois d'entre eux auraient envoyé le démarrage suivant en Safe Mode. La première lecture d'un événement d'entrée compte maintenant aussi (`boot_menu` vérifie le compteur avec Raster affiché).
- Le pilote de test pouvait lire le menu de GRUB pendant que GRUB le dessinait encore (une entrée coupée à « (previous rel ») ; il attend maintenant la ligne du compte à rebours, dessinée en dernier.
- Les entrées de démarrage `BooleOS (text mode)` et Safe Mode s'affichaient sur le framebuffer : le chargeur multiboot2 de GRUB réglait le mode graphique d'après la demande de framebuffer du noyau après `gfxpayload=text`. `gfxpayload=text` vient maintenant après les lignes `multiboot2` et `module2`.

<!-- entry-sha256: 0ed9500109020fb2 -->
## [0.27.0] - 2026-12-12 - Phase 27: Mémoire du noyau et arch/x86

Le noyau peut maintenant utiliser la mémoire au-dessus de 8 Mo et exécuter des programmes jusqu'à 16 Mo, et le code propre au x86 vit dans son propre répertoire, prêt pour d'autres architectures après la 1.0.

### Ajouté
- **Mémoire du noyau au-dessus de 8 Mo (Phase 27-A).** Le noyau a maintenant une correspondance directe de la RAM physique à `0xC0000000` (pages de 4 Mo, jusqu'à 512 Mo), un tas de 64 Mo à `0xE0000000` et une fenêtre MMIO à `0xE4000000` (`vmm_map_mmio()`). Le PMM gère jusqu'à 512 Mo et distribue d'abord les cadres hauts ; `pmm_alloc_page_low()` donne des cadres sous 16 Mo aux pilotes qui en ont besoin (anneaux e1000). Le tableau de l'espace d'adressage est dans `docs/memory.md`.
- `exec()` accepte des programmes jusqu'à 16 Mo (il s'arrêtait à 192 Ko). Cas de test `bigprog` : un programme avec 1 Mo de données initialisées et 4 Mo de `.bss` est copié sur le disque et exécuté quatre fois ; chaque octet est vérifié et `Heap`/`PMM` ne doivent pas bouger après la première exécution. Cas de test `heap` : après une telle exécution, le libre de `Heap` est au-dessus de 1 Mo, et des séries de programmes courts plus un autre gros laissent `Heap` et `PMM` inchangés.
- `LICENSES/GPL-3.0-or-later.txt`, une copie de `COPYING` sous son nom SPDX, pour que l'arbre suive la disposition REUSE (`reuse lint`). Le cas `release_checklist` vérifie que chaque licence a son fichier dans `LICENSES/` et que la copie correspond.
- `docs/arch.md` : ce qui est propre au x86 et les interfaces qu'un portage implémente.
- Tests du selftest 35-41 (Phase 27), 41 au total : un programme de 12 Mo (`bigmem`, nouveau dans le ramfs) s'exécute au-dessus de la marque des 8 Mo et rend ses pages ; 200 tours de `fork()`+`exec()`+exit ne font fuir aucune page, aucun octet du tas ni aucun emplacement de processus ; les numéros d'appel système invalides renvoient -1 ; les appels système refusent les adresses du noyau et les tampons qui débordent dans l'espace du noyau ; `exec()` d'un programme manquant échoue proprement ; une attente de minuteur de 50 tics, aussi chronométrée par l'horloge de l'hôte dans le banc ; et un test de disque plein qui remplit le disque deux fois et vérifie que les écritures échouent proprement, que les fichiers restent intacts et que la place revient. Le test de disque plein ne tourne que sur un disque avec le fichier marqueur `FULLTEST.OK`, que le banc met sur son disque de test.
- Cas de test `input_queue` : `make test-input` compile le vrai `kernel/input.c` sur l'hôte avec `tools/test_input_queue.c` (ordre des événements, identifiants de périphérique, modificateurs, le texte que donne une touche, une file pleine, le rebouclage). Il n'y a aucun moyen d'injecter un événement d'entrée depuis l'espace utilisateur, et cela évite un appel système réservé aux tests.
- Cas de test `mem_sizes` : démarre avec 32 Mo et avec 1 Go de RAM ; le PMM gère ce qui est là jusqu'à sa limite de 512 Mo et `bigprog` tourne sur les deux.
- `Vm(disk_files=...)` dans le pilote de test copie des fichiers de l'hôte sur le disque FAT16 de la VM avant le démarrage, et `Vm(mem=...)` règle la taille de la RAM.

### Modifié
- **`user/lib/` (libnos : les enveloppes d'appels système, la famille printf, la table des messages) est sous MIT à partir de cette version**, comme `sdk/` ; il était sous LGPL-3.0-or-later dans la 0.25.0 et la 0.26.0, et ces releases gardent cette licence. Les programmes lient ces bibliothèques statiquement, et sous la LGPL un programme fermé aurait dû livrer ses fichiers objets pour que la bibliothèque puisse être reliée ; sous MIT, il ne livre que la mention. Le noyau, les outils et les programmes utilisateur restent sous GPL-3.0-or-later avec l'exception d'appel système. `COPYING.LESSER` a disparu, puisque plus aucun fichier n'est sous LGPL ; `LICENSE`, le texte de l'exception d'appel système, `README.md`, `CONTRIBUTING.md`, `CLAUDE.md`, `PROGRESS.md`, `docs/quickstart.md`, le modèle du `README.txt` de release et `release_checklist` suivent.
- `kernel/version.h` est à `0.27.0`, phase 27.
- `tools/prev/` contient l'instantané de la v0.26.0 (noyau et ramfs compilés depuis le tag `v0.26.0` dans un worktree propre), si bien que l'entrée GRUB « previous release » de la version suivante est la v0.26.0.
- `tools/verify_release.sh` lit la Release et télécharge son zip via l'API REST de GitHub (`gh api`) au lieu de `gh release view`/`gh release download`, il fonctionne donc aussi là où l'API GraphQL n'est pas disponible.
- `CLAUDE.md` : après la publication de la Release, la liste de vérification de release lance le workflow `update.yml` du site web pour que le site montre la nouvelle version.
- Les tables de pages, les cadres utilisateur, les anneaux AHCI et xHCI et le chargeur ELF atteignent la mémoire physique via `phys_to_virt()` au lieu de compter sur des cadres mappés à l'identique. La correspondance identité ne couvre plus que les 8 premiers Mo, qu'utilisent le code de démarrage et les anciens pilotes.
- **Code x86 déplacé vers `arch/x86/` (Phase 27-B).** Le code de démarrage, GDT/IDT/PIC/TSS/PIT, le changement de contexte, l'entrée en mode utilisateur, l'analyse de Multiboot2 et le code de pagination vivent maintenant dans `arch/x86/`. Le reste du noyau utilise de petites interfaces neutres dans `include/arch/` (`cpu.h`, `io.h`, `interrupts.h`, `timer.h`, `context.h`) au lieu de `cli`/`sti`/`hlt` en ligne, d'assistants d'E/S de port recopiés et d'un cadre de pile x86 construit à la main dans `process.c`. Aucun changement de comportement. Le cas de test `source_rules` échoue maintenant sur de l'assembleur ou un en-tête `arch/` utilisé en dehors de `arch/`.
- `make test-elf` vérifie les gros programmes (par taille de fichier ou par taille mémoire) avec des pas de troncature plus grossiers et moins de tours de fuzz, il tourne donc toujours en quelques secondes.

### Corrigé
- La réécriture d'un fichier sur un disque FAT16 plein (`SYS_WRITE_FILE`) le corrompait et perdait de la place : `fat16_write_file()` libérait les anciens clusters, écrivait par-dessus puis échouait quand le nouveau contenu ne tenait pas. Il vérifie maintenant d'abord la place, écrit dans des clusters neufs quand il le peut et ne libère l'ancienne chaîne qu'ensuite, et renvoie -1 sans rien changer quand le contenu ne peut pas tenir. Trouvé par le nouveau selftest de disque plein.
- Le pilote de test lisait la table des processus avec la mauvaise taille d'enregistrement, si bien que chaque emplacement après le premier était du charabia dans ses vidages d'état.
- La pile utilisateur d'un nouveau programme n'était pas effacée, il pouvait donc démarrer avec des octets qu'un processus précédent avait laissés dans les mêmes cadres. `exec()` met maintenant les cadres de pile à zéro, comme le chargeur ELF le faisait déjà pour le code et les données.
- La ligne d'accueil du shell affichait trois mauvais caractères à la place d'un tiret : le message contenait un tiret cadratin UTF-8, que le mode texte VGA (page de codes 437) dessine comme trois autres caractères. Cette ligne, le texte de `help` et la ligne de démarrage « no module » du noyau utilisent maintenant de l'ASCII simple, et le nouveau cas côté hôte `source_rules` échoue si une chaîne littérale dans `kernel/`, `user/` ou `sdk/` contient un caractère non ASCII.

<!-- entry-sha256: d341cb8bd71ae3a6 -->
## [0.26.0] - 2026-12-12 - Phase 26: USB HID via xHCI

BooleOS pilote maintenant un clavier et une souris USB via un contrôleur xHCI, et chaque périphérique d'entrée alimente une seule file d'événements que les programmes peuvent lire.

### Ajouté
- **Clavier et souris USB via xHCI (Phase 26-A à 26-E).** `kernel/drivers/xhci.c` : trouve le contrôleur par sa classe PCI, le prend au BIOS, le réinitialise, met en place l'anneau de commandes, l'anneau d'événements et le tableau des contextes de périphériques (mémoire statique sous 8 Mo), réinitialise les ports du hub racine qui ont un périphérique, et énumère chacun (Enable Slot, Address Device, descripteurs, SET_CONFIGURATION, et pour un clavier ou une souris HID de démarrage SET_PROTOCOL, SET_IDLE et Configure Endpoint pour son point de terminaison d'interruption). Après l'énumération au démarrage, l'anneau d'événements est vidé depuis l'interruption du minuteur. `kernel/drivers/usb_hid.c` transforme les rapports de démarrage en événements d'entrée, avec une répétition des touches côté hôte (500 ms, puis toutes les 40 ms). Pas encore de branchement à chaud, de hubs ni d'interruptions ; le Safe Mode reste PS/2 uniquement. Détails dans `docs/usb.md`.
- **Deflection, une file d'entrée pour tous les périphériques (Phase 26-F).** `kernel/input.c` avec `input_event_t` et les codes de touche de BooleOS dans `kernel/input_event.h`. Le pilote PS/2 et le pilote USB HID y poussent les événements de touche, de mouvement et de bouton ; `SYS_READ`, `SYS_READ_RAW` (l'éditeur), l'écran de plantage et le Safe Mode la lisent, si bien qu'un clavier USB fonctionne partout où le PS/2 fonctionnait. Détails dans `docs/input.md`.
- `SYS_USB_LIST` (38) avec la commande du shell `lsusb`, et `SYS_INPUT_EVENT` (39) avec le programme `inputmon`, qui affiche les événements jusqu'à Esc. Enveloppes libnos `nos_usb_list()` et `nos_input_event()`.
- Cas de test `usb_hid` : démarre avec `qemu-xhci`, `usb-kbd` et `usb-mouse` ; vérifie l'énumération, `lsusb`, une commande du shell tapée sur le clavier USB, les identifiants de périphérique dans `inputmon`, la répétition des touches, le mouvement de la souris et un clic, et que les touches lues par `inputmon` n'atteignent pas le shell. `Vm(usb=True)`, `press(..., device=USB)` et `mouse_move()`/`mouse_button()` dans le pilote de test.
- `pci_find_class()` dans `kernel/drivers/pci.c`.

### Modifié
- `kernel/keyboard.c` ne garde plus de tampon de caractères : il traduit les codes de balayage en codes de touche et les pousse dans la file d'entrée.
- `kernel/version.h` est à `0.26.0`, phase 26.
- `tools/prev/` contient l'instantané de la v0.25.0 (noyau et ramfs compilés depuis le tag `v0.25.0` dans un worktree propre), si bien que l'entrée GRUB « previous release » de la version suivante est la v0.25.0.
- Le cas `stability` de la porte de release démarre chaque VM jusqu'à l'invite du shell, et non seulement jusqu'à la ligne FAT16, et un démarrage sur deux a le contrôleur USB, le clavier et la souris.

### Corrigé
- **Triple faute juste après « Shell started! », environ 1 démarrage sur 200 en charge.** `scheduler_run_once()` marque un processus comme courant et en cours d'exécution quelques instructions avant que `context_switch()` sauvegarde le pointeur de pile de l'ordonnanceur. Un tic de minuteur dans cet intervalle qui trouvait la tranche de temps épuisée revenait à l'ordonnanceur via un pointeur de pile pas encore sauvegardé (0 au premier changement). La tranche peut y paraître épuisée parce que QEMU livre les tics en retard par rafale quand l'hôte est occupé. Le minuteur ne préempte maintenant un processus que quand le tic a interrompu ce processus, c'est-à-dire que le gestionnaire tourne sur la pile noyau du processus lui-même. Trouvé par la porte de release (`usb_hid` s'est bloqué une fois) ; une compilation qui maintient l'intervalle ouvert pendant 12 tics se bloquait à chaque démarrage avant le correctif et démarre après. Détails dans `docs/scheduler.md`.

<!-- entry-sha256: 5467e74dc718f5ad -->
## [0.25.0] - 2026-12-12 - Phase 25: Pilote de disque AHCI

BooleOS peut maintenant utiliser un disque SATA derrière un contrôleur AHCI. La release ajoute aussi les vérifications qu'une release `stable` doit réussir, une nouvelle licence pour le code à partir de cette version, et une feuille de route plus longue.

### Ajouté
- **Pilote de disque AHCI (SATA) (Phase 25).** `kernel/drivers/ahci.c` : trouve le contrôleur par sa classe PCI, démarre le premier port SATA, lit IDENTIFY (LBA48 et taille), et fait `READ DMA EXT`/`WRITE DMA EXT` un secteur à la fois, par scrutation, avec les interruptions coupées pendant la durée d'une commande, des tampons statiques uniquement (il fonctionne donc en Safe Mode et avant le PMM/le tas/l'ordonnanceur), et chaque attente bornée avec une réinitialisation du port en cas d'échec. La HAL choisit le backend : `block_init()` utilise le disque IDE s'il y en a un et le disque AHCI sinon ; `block_vmm_ready()` mappe les registres du contrôleur après `vmm_init()` (dans `kmain` et dans l'initialisation propre au Safe Mode). Le même noyau démarre maintenant sur `-machine q35` de QEMU. Détails dans `docs/ahci.md`. Nouveau cas `ahci_disk` (démarrage AHCI seul, le selftest 34/34 et une vérification de persistance dessus, IDE préféré quand les deux existent, `-machine q35`) et `safemode` parcourt maintenant aussi le Safe Mode sur une machine AHCI seule.
- **Porte de release pour `stable` : `make test-stable`.** Elle construit le zip de release avec le nouveau `tools/make_release.sh` (ISO, disque vierge, `README.txt` tiré de `tools/release_readme.txt`) et exécute chaque cas de `make test` contre l'ISO et le disque du zip lui-même (`BOOLEOS_TEST_ISO`, `TEST_DISK`), de sorte que le Safe Mode, l'entrée GRUB de la release précédente, le selftest et les cas réseau testent l'artefact qui sera publié. Quatre nouveaux cas, marqués `STAGE = "stable"` et ignorés par `make test` seul : `zip_artifact` (contenu du zip, disque vierge, entrées BIOS et UEFI, commande du README), `zip_uefi` (l'ISO démarre sous OVMF), `stability` (300 démarrages, un seul sans le disque fait échouer) et `release_checklist` (version, CHANGELOG, bannière, `SECURITY.md`, `PROGRESS.md`, table des appels système, `tools/prev`, liens de documentation, texte en anglais, en-têtes SPDX, arbre propre ; il tourne aussi dans le conteneur de CI, qui n'a pas de checkout git).
- `tools/verify_release.sh vX.Y.Z` : vérifie un tag et une Release publiés (tag annoté sur `stable`, pas un brouillon, format du titre et du corps, contenu du zip).
- **Nouvelle licence à partir des compilations de développement de la 0.25.0.** Noyau, outils et programmes utilisateur : GPL-3.0-or-later avec une exception d'appel système (un programme qui n'utilise que les appels système n'est pas couvert par la GPL, comme la note sur les appels système de Linux). `user/lib/` (les bibliothèques auxquelles les programmes sont liés) : LGPL-3.0-or-later. `sdk/` (le modèle de nouveau programme) : MIT. Les versions jusqu'à la 0.24.2 incluse ont été publiées sous MIT et restent sous MIT. Nouveaux fichiers : `COPYING` (GPLv3), `COPYING.LESSER` (LGPLv3), `LICENSES/MIT.txt`, `LICENSES/LicenseRef-BooleOS-syscall-exception.txt` ; `LICENSE` est maintenant la vue d'ensemble. Chaque fichier source a reçu une ligne `SPDX-License-Identifier:` (119 fichiers) ; `README.md`, `CONTRIBUTING.md`, `docs/quickstart.md`, le modèle du `README.txt` de release et `CLAUDE.md` (nouvelle section « License ») suivent, et `release_checklist` fait échouer un fichier source sans cette ligne.
- `Vm(ahci=True)` dans le pilote de test met le disque derrière un contrôleur AHCI ICH9 (`ahci="both"` : IDE plus un second disque AHCI).

### Modifié
- **Trois branches au lieu de deux.** `nightly` prend tout, testé ou non. La nouvelle `current` ne prend que les commits qui ont réussi `make test` et ont eu une exécution de CI verte sur `nightly`, avancée en fast-forward jusqu'à ce commit exact. `main` est renommée `stable` (la branche par défaut) : uniquement les versions publiées, chaque tag et chaque zip en sort, et elle ne reçoit que des merges depuis `current`. Rien n'a été supprimé, et les tags de release sont inchangés. `CLAUDE.md` (stratégie de branches, la liste de vérification de release, la règle de push, la note sur le repli du Safe Mode), `docs/setup.md` et `SECURITY.md` suivent.
- La CI exécute `make test` sur les push vers `nightly` et `current` et `make test-stable` sur `stable` (`tools/ci_test.sh` accepte `STAGE=stable`, installe `grub-efi-amd64-bin`, `ovmf`, `zip`, `unzip` ; le délai du job est de 60 minutes). Les exécutions sur `current` et `stable` confirment une promotion.
- `CLAUDE.md` : une section « Promotion gates » (ce qu'il faut pour `current` et pour `stable`), la liste de vérification de release demande `make test-stable` et la publication du zip qu'elle a construit, et une règle permanente : avant de clore toute version, lire CLAUDE.md en entier, faire toute la liste de vérification et la vérifier point par point contre les fichiers.
- **ROADMAP.md : nouvelle Phase 27, refonte du tas et de la correspondance identité + séparation de l'architecture (`arch/x86`).** Les anciennes Phases 27 à 31 sont maintenant 28 à 31 et 34 (interface graphique, compatibilité des appels système, correctifs d'audit, peaufinage, DOOM) ; les références dans `README.md`, `PROGRESS.md`, `SECURITY.md`, `docs/` et les commentaires du code source suivent, les anciennes entrées du CHANGELOG sont laissées telles quelles. La Phase 29 (compatibilité des appels système) reçoit un point pour rendre l'ABI des appels système indépendante de l'architecture avant qu'elle soit figée, et une courte section « After 1.0 » expose les portages (x86-64, ARM, LoongArch, RISC-V), le test de démarrage x86-64 minimal vers la fin de la 0.x et la LTS 32 bits figée. La Phase 25 dans la feuille de route ne dit plus que `-machine q35` est nécessaire (voir `docs/ahci.md`). Aussi dans la feuille de route : la Phase 29 reçoit un test de compatibilité binaire (les programmes compilés de chaque release tournent à chaque changement en CI) ; nouvelle Phase 32 (FAT32, FAT16 continue de fonctionner, plus un installateur qui met le système sur un disque et démarre dessus) et nouvelle Phase 33 (la suite de tests sur Bochs et VirtualBox, sans écran, en plus de QEMU), toutes deux avant le portage de DOOM, qui est maintenant la Phase 34.
- `tools/prev/` contient l'instantané de la v0.24.2 (noyau et ramfs compilés depuis le tag `v0.24.2` dans un worktree propre), si bien que l'entrée GRUB « previous release » de cette version est la v0.24.2.
- `kernel/version.h` est à `0.25.0`, phase 25.

### Corrigé
- `boot/linker.ld` avait encore des commentaires en portugais après la 0.24.1 (trouvés par `release_checklist` exécuté sur l'arbre `v0.24.2`) ; traduits, et l'en-tête dit maintenant `i686-elf` au lieu de `x86_64-elf`.

<!-- entry-sha256: b593d52c9ad548fe -->
## [0.24.2] - 2026-12-12 - Patch: bogues connus de la 0.24.0 corrigés

Les bogues laissés ouverts dans `docs/TODO.md` par la 0.24.0, chacun reproduit ou tracé d'abord, corrigé à la cause, et couvert par un cas de `make test` là où un test peut l'atteindre.

### Corrigé
- **Le `probe()` ATA annonçait « no disk » sur environ 1 démarrage sur 100** (`kernel/drivers/ata.c`). La trace du démarrage raté a montré la cause : après la réinitialisation logicielle, BSY retombe immédiatement, mais le maître lit encore le statut `0x00` (les bons démarrages lisent `0x50`), et l'IDENTIFY envoyé alors est ignoré, si bien que les quatre emplacements revenaient vides. `probe()` maintient maintenant SRST pendant un vrai délai, attend 2 ms (un tic) après, et scrute le statut jusqu'à DRDY (jusqu'à 300 ms) avant IDENTIFY ; `ata_init()` recommence le balayage, jusqu'à 3 passes, si rien n'a répondu. Mesuré : 1 échec en 120 démarrages avant, 0 en 300 démarrages après (4 VM en parallèle). La trace `TEMP-DEBUG(ata-probe)` est supprimée, le cas `boot_flake` ne porte plus XFAIL, et `booted_vm()` et le cas `safemode` ne relancent plus un démarrage sans disque. Détails dans `docs/filesystem.md`, « Disk detection ».
- **Un processus tué à l'intérieur d'une commande ATA laissait le disque mort ou réveillait le mauvais processus** (`kernel/drivers/ata.c`, `kernel/process.c`). `process_exit()` appelle maintenant `ata_process_exited()` : il retire le processus de la comptabilité de celui qui attend l'IRQ et de ceux qui attendent la porte, et si le processus possédait la porte, il réinitialise le canal et libère la porte. Auparavant, la porte restait détenue et tout accès disque ultérieur se bloquait pour de bon, et un emplacement réutilisé pouvait être réveillé par une IRQ qui ne lui était pas destinée. Le nouveau cas `ata_kill` tue `selftest` 12 fois, chaque fois à l'intérieur d'une opération disque, et exige que `ls` fonctionne après chaque kill : il échoue sur l'ancien noyau (le `ls` après le kill ne revient jamais) et réussit maintenant.
- **Le tas du noyau perdait 44 octets quand `selftest` était tué pendant « file create »** (`kernel/syscall.c`, `kernel/exec.c`, `kernel/process.c`). Les 44 octets étaient la copie par `sys_write_file()` des données utilisateur (27 octets plus l'en-tête de l'allocateur), détenue pendant que le processus bloque sur le disque ; un processus tué ne la libère jamais. `sys_write_file()` et `exec()` enregistrent maintenant leur tampon avec `process_track_kbuf()` et `process_exit()` libère ce qui est encore enregistré. `pmm_leak` exige maintenant que Heap et PMM soient les mêmes après le kill (il échouait avec `Heap -44 B` sur l'ancien noyau). `exec()` faisait aussi fuir sa copie du programme quand `vmm_create_directory()` échouait ; corrigé.
- **Un fils réservé par `SYS_EXEC_PIPE` restait bloqué pour toujours si son parent mourait d'abord** (`kernel/syscall.c`, `kernel/process.c`). `process_t.reserved_by` enregistre le parent tant que le fils est réservé ; `reap_reserved_children()` récupère ces fils quand le parent se termine ou est tué. La fenêtre fait quelques instructions, si bien qu'aucun cas du banc ne l'atteint ; celui-ci est corrigé par lecture du code, pas prouvé par un test (`docs/scheduler.md`).
- **`elf_load()` faisait fuir un cadre quand deux segments `PT_LOAD` partageaient une page** (`kernel/elf.c`) : il allouait un nouveau cadre pour chaque page de chaque segment et le mappait par-dessus le premier. Une page déjà mappée est maintenant réutilisée. Le test hôte (`tools/test_elf_load.c`) a une image fabriquée à la main avec deux segments sur une page et compte les cadres vivants ; il échoue sur l'ancien chargeur et réussit maintenant. Aucun programme de l'arbre n'avait de tels segments.

### Ajouté
- Cas du banc `ata_kill` et `elf_load` (12 cas en tout). `elf_load` exécute `make test-elf` dans le répertoire de compilation propre au banc.

### Modifié
- `kernel/version.h` est à `0.24.2` ; la phase reste 24. La bannière du README et `SECURITY.md` suivent.
- `tools/prev/` contient toujours l'instantané de la v0.24.1, si bien que l'entrée GRUB « previous release » de cette version est la v0.24.1.
- `docs/TODO.md` ne garde que les blocages du selftest, qui ne se reproduisent pas (0 sur 280 exécutions depuis le correctif de la boucle d'inactivité, et aucun dans les exécutions de `make test` après), avec la raison pour laquelle ils n'ont pas été corrigés.
- `PROGRESS.md` : la dette du probe ATA a disparu, et deux notes d'architecture ont été ajoutées (l'état détenu à travers un appel système bloquant doit être libéré par `process_exit()` ; `probe()` attend que le disque soit prêt).

### Modifié
- `kernel/version.h` est à `0.25.0-nightly`.
- `tools/prev/` contient maintenant l'instantané de la v0.24.1 (noyau + ramfs compilés depuis le tag `v0.24.1` dans un worktree propre), si bien que l'entrée GRUB « previous release » de la version suivante est la v0.24.1.

<!-- entry-sha256: 114776b9c71a0545 -->
## [0.24.1] - 2026-12-12 - Patch: audit de la 0.24.0, CLAUDE.md en anglais

Aucun comportement du noyau ou de l'espace utilisateur n'a changé. Ce patch corrige la documentation que la 0.24.0 (et dans deux cas des releases plus anciennes) avait laissée dépassée, et rafraîchit l'instantané de la release précédente.

### Modifié
- Le développement est passé de Claude Code à Claude Duet, et le projet est en transition. `PROGRESS.md` le dit pour la prochaine session.
- `tools/prev/` contient l'instantané de la v0.24.0 (noyau + ramfs compilés depuis le tag `v0.24.0` dans un worktree propre), si bien que l'entrée GRUB « previous release » de cette version est la v0.24.0. Le paquet 0.24.0 y avait la v0.23.0.
- `CLAUDE.md` est maintenant en anglais, puisque la règle du projet depuis la v0.10.1 dit que tout ce qui est commité doit l'être. C'était le seul gros fichier encore en portugais. Mêmes sections et règles, seule la langue a changé ; les noms de sections que d'autres fichiers citent ont changé avec (`docs/syscalls.md` pointe maintenant vers « End-of-phase conventions (syscall numbers) »). La règle elle-même dit maintenant que la documentation et ce fichier sont aussi en anglais.
- Audit du reste du dépôt à la recherche de portugais : `boot/linker.ld` (deux commentaires) et `tools/readme.txt`, le `readme.txt` avec lequel démarre chaque disque vierge (il ne listait aussi que les commandes de la Phase 7, et liste maintenant les actuelles), sont traduits. Il ne reste rien d'autre : le texte accentué qui reste dans `CHANGELOG.md` cite les anciens noms de sections en portugais de `CLAUDE.md` dans des entrées passées, et `.claude/skills/de-ai-writing/` n'utilise les accents que dans ses exemples.
- `kernel/version.h` est à `0.24.1` ; la phase reste 24. La bannière du README suit.

### Corrigé
- `SECURITY.md` désignait `v0.21.0` comme la version prise en charge ; il n'avait pas été mis à jour depuis la 0.21.0. Il dit maintenant `v0.24.1`.
- `README.md` : la section de compilation ne listait pas `make test`, `make test-fast` ni `make run-net`, et la liste de la structure n'avait pas `.github/workflows/test.yml`, `tools/ci_test.sh` ni `tools/prev/`. Tous ajoutés.
- `README.md` et `docs/setup.md` disaient que le noyau ne peut pas faire `exec()` depuis FAT16 avant la Phase 19. La Phase 19 est close ; le texte dit maintenant ce qui fonctionne.
- `docs/setup.md` n'avait pas de section sur `make test`, `make test-fast` ni `make run-net`.
- `docs/testing.md` disait que le workflow de CI n'avait pas encore tourné sur GitHub. Il tourne à chaque push vers `nightly` depuis la 0.24.0.

<!-- entry-sha256: 197d217e2e68f67f -->
## [0.24.0] - 2026-12-12 - Phase 24: Pilote réseau e1000 et ping

### Ajouté
- **Réseau : un pilote Intel e1000 et une pile IPv4 minimale, suffisants pour répondre au ping et pour pinguer (Phase 24).** Validé dans QEMU par les cas du banc `net_ping_out`, `net_ping_in` et `net_malformed`. Adressage fixe, les valeurs par défaut du mode utilisateur de QEMU : 10.0.2.15/24, passerelle 10.0.2.2. Description complète dans `docs/network.md`.
  - **Pilote (24-A), `kernel/drivers/e1000.c/h`.** Trouve le 82540EM (`8086:100E`, dans une table d'identifiants acceptés), active Memory Space et Bus Master, mappe sa fenêtre de registres de 128 Ko sans cache dans le noyau, le réinitialise avec toutes les interruptions masquées, lit la MAC (depuis `RAL0`/`RAH0`, ou l'EEPROM via `EERD`), monte le lien et met en place des anneaux RX et TX de 16 descripteurs dans des pages du PMM. `e1000_send()` et `e1000_poll_rx()` déplacent des trames brutes par scrutation. Chaque attente a un délai d'expiration, et un échec d'initialisation libère ce qu'il avait pris, registre de commande PCI compris, et laisse le démarrage continuer sans réseau. Le pilote garde 11 pages du PMM (44 Ko).
  - **ARP (24-B), `kernel/net/arp.c/h`.** Un cache de 8 entrées avec une durée de vie de 60 s (l'entrée la plus ancienne est remplacée quand il est plein), `arp_lookup()` (cache uniquement), `arp_request()` (un who-has) et `arp_input()`, qui vérifie les 28 octets ARP, répond à une demande pour notre IP par une réponse unicast et apprend l'émetteur.
  - **IPv4 (24-C), `kernel/net/ip.c/h`.** `ip_input()` rejette, dans l'ordre, une trame de moins de 34 octets, une version autre que 4, un IHL inférieur à 5 (les options sont sautées), une longueur totale inférieure à l'en-tête ou dépassant la trame, une somme de contrôle d'en-tête incorrecte, tout fragment, et toute destination autre que 10.0.2.15. `ip_next_hop()` (dans 10.0.2.0/24 ou la passerelle) et `ip_send_to()` (TTL 64, sans fragmentation, charge utile jusqu'à 1480 octets).
  - **ICMP (24-C), `kernel/net/icmp.c/h`.** Une demande d'écho qui nous est adressée reçoit une réponse d'écho avec les mêmes id, seq et données (0 à 1472 octets de données vérifiés). Une réponse d'écho ne termine le ping en attente que si la source, l'id `0x424F`, le seq et les 32 octets de données correspondent tous ; tout le reste est rejeté.
  - `kernel/net/net.c` : l'adressage, les assistants big-endian, `net_checksum()` (RFC 1071), `net_is_local()` et `net_service()`, qui vide les trames reçues, les répartit par ethertype et fait avancer le ping en attente.
- `SYS_PING` (37), libnos `nos_ping(ip, seq, timeout_ticks)` : une demande d'écho, renvoie le RTT en tics ou -1 (pas de carte), -2 (pas de réponse ARP après 3 who-has espacés de 500 ms), -3 (délai expiré), -4 (un autre ping en attente), -5 (envoi échoué).
- Commande du shell `ping <a.b.c.d>` : quatre demandes, `Reply from A: seq=N time=T ms` ou `Request timed out: seq=N`, puis `Packets: S sent, R received`. Listée dans `help`, docs/shell.md et docs/quickstart.md.
- `pci_config_write32()`/`pci_config_write16()` (l'écriture 16 bits laisse le registre de statut intact) et `pci_bar_size()` dans `kernel/drivers/pci.c`.
- `make run-net` dans `tools/Makefile` : `make run` plus un e1000 explicite sur un backend en mode utilisateur et une capture de paquets dans `build/net.pcap`. `make run` est inchangé et reçoit déjà l'e1000 par défaut de QEMU.
- Banc de test QEMU sans écran, `make test` (docs/testing.md). `tools/test/qemu_driver.py` (Python 3, bibliothèque standard seulement) démarre QEMU avec les drapeaux de `make run` mais `-display none`, un socket QMP, le port série dans un fichier et un pcap de l'e1000. Il tape dans le shell avec `send-key` de QMP, lit l'écran à 0xB8000, met un délai d'expiration strict sur chaque attente et conserve les journaux d'un cas en échec. `tools/test/netpkt.py` construit et analyse des trames Ethernet, ARP, IPv4 et ICMP et permet à un cas d'injecter des trames brutes via le netdev `dgram` de QEMU. Dix cas : `boot_ok`, `selftest`, `pmm_leak`, `net_ping_out`, `net_ping_in`, `net_malformed`, `ata_timeout`, `boot_flake` (une panne intermittente connue, ci-dessous), `safemode` (l'entrée Safe Mode de GRUB, puis chaque écran du Safe Mode et le shell restreint conduits touche par touche) et `prev_release` (l'entrée de la release précédente de GRUB démarre la v0.23.0 jusqu'à son shell). `make test` compile dans son propre `build-test/` et ne touche jamais à `build/` ; `make test-fast` ajoute `-icount` (rapide, pas fidèle) ; `make test CASE=selftest RUNS=N` exécute le selftest dans N VM neuves et sauvegarde l'état invité des exécutions lentes.
- CI : `.github/workflows/test.yml` exécute `make test` sur les push vers `nightly` (`tools/ci_test.sh`, dans l'image `randomdude/gcc-cross-i686-elf`). Ce n'est pas une vérification obligatoire.
- Filet de sécurité `ata_wait_irq()` (`kernel/drivers/ata.c`) : l'attente abandonne après 500 tics (5 s), journalise `[ATA] IRQ timeout: <read|write|flush> after N ticks` sur le port série, réinitialise le canal par logiciel (un disque resté en BSY ou DRQ ignore toute nouvelle commande, si bien qu'une IRQ perdue laisserait sinon le disque mort jusqu'au redémarrage) et renvoie une erreur. Le processus en attente dort avec le délai comme tic de réveil, le minuteur le réveille donc si l'IRQ ne le fait pas. Vérifié par le cas `ata_timeout`, qui masque IRQ14 via le moniteur de QEMU.
- `tools/Makefile` : la cible `user` passe `BUILD` à `user/`, de sorte que tout l'arbre peut être compilé ailleurs avec `make BUILD=...`. `.gitignore` ignore `*.img` et `*.iso` (`tools/prev/ramfs.img` reste suivi).
- Documentation : `docs/network.md` ; nouvelles sections dans `docs/pci.md`, `docs/memory.md` (mappages du noyau au-dessus de 8 Mo), `docs/scheduler.md` (« Idle loop »), `docs/filesystem.md` (le délai d'expiration ATA) et `docs/testing.md` (le banc). CLAUDE.md fait de `make test` une partie de la Definition of Done.

### Modifié
- La pile réseau tourne depuis la boucle d'inactivité de kmain (`net_service()` après `scheduler_run_once()`), que le minuteur ne préempte jamais vers un processus, si bien que rien n'y est verrouillé. Un processus dans `SYS_PING` ne fait que poster une demande dans un bloc d'état et lire le résultat, sous `irq_save()`/`irq_restore()`, en dormant un tic entre les lectures. L'IRQ de l'e1000 reste masquée.
- `vmm_create_directory()` copie chaque PDE du noyau présente à ce moment-là, et pas seulement les PDE 0/1, si bien que les mappages du noyau au-dessus de 8 Mo faits au démarrage (les registres de l'e1000) atteignent tous les processus. `process_fork()` saute les PDE sans `VMM_USER`, et `vmm_map_user_page_flags()` refuse une adresse dont la PDE est celle du noyau.
- Le PMM libre après le démarrage est de 3756 Ko : les 11 pages du pilote, et une quatrième page pour le shell, dont le code de `ping` a fait passer `shell.elf` de 10642 à 12290 octets. Pinguer n'alloue rien.
- `tools/prev/` contient maintenant l'instantané de la v0.23.0 (noyau + ramfs compilés depuis le tag `v0.23.0` dans un worktree propre), si bien que l'entrée GRUB « previous release » de cette version est la v0.23.0.
- `kernel/version.h` est à `0.24.0`, phase `24` « e1000 network driver and ping » ; la bannière du README, le tableau des phases et la liste de documentation suivent, et ROADMAP.md marque la Phase 24 et 24-A à 24-C comme faites.

### Corrigé
- La boucle d'inactivité perdait des réveils (`kernel/main.c`, `kernel/scheduler.c`) : elle ne vérifiait rien et s'arrêtait avec les interruptions actives, si bien qu'un processus réveillé par une IRQ entre son blocage et le `hlt` (une fin de transfert ATA, presque à chaque fois) attendait le tic PIT suivant, et la boucle s'arrêtait aussi après avoir exécuté un processus alors que d'autres étaient READY. Maintenant, elle vérifie `scheduler_has_ready()` avec les interruptions coupées et exécute `sti; hlt` en une seule instruction asm seulement quand rien n'est READY. Selftest sans écran : de ~120 s à ~7 s. La même fenêtre entre vérification et `hlt` est fermée dans les `read_key()` du Safe Mode, `keyboard_getchar()` et `timer_sleep()` (ceux-là ne pouvaient ajouter qu'un tic de latence au plus).
- `kernel/drivers/ata.c` : `g_irq_fired` est maintenant remis à zéro avant `outb(REG_CMD)` pour la lecture, l'écriture et le vidage (il l'était après, pour la lecture et le vidage), si bien qu'une IRQ de fin levée juste après l'écriture de la commande ne peut plus être effacée et laisser `ata_wait_irq()` bloqué pour de bon. `ata_wait_irq()` utilise `irq_save()`/`irq_restore()` au lieu d'un `cli`/`sti` nu.
- `timer_poll_delay_ms()` attendait deux fois moins que demandé : le canal 0 tourne en mode 3 (onde carrée), où le compteur reboucle deux fois par période de 10 ms, et il ne comptait qu'un rebouclage. Il en compte maintenant deux. L'écran rouge et l'attente de réinitialisation du gestionnaire de plantage (`kernel/crashdump.c`) l'utilisent, et durent maintenant ce qui est documenté.
- `pt_next` dans `kernel/memory/vmm.c` commençait par-dessus les deux tables de pages de la correspondance identité, de sorte que la première nouvelle table de pages du noyau aurait écrasé le mappage 0–4 Mo. Rien ne l'a atteint avant le mappage de l'e1000, le premier mappage du noyau hors de 0–8 Mo.

### Problèmes connus
- `probe()` dans `kernel/drivers/ata.c` annonce parfois « no disk » au démarrage : environ 3 % des démarrages sans écran, davantage quand l'hôte est occupé, aussi sur la v0.23.0. Le cas `boot_flake` est marqué comme échec attendu jusqu'à sa correction (`docs/TODO.md`).
- Le réseau fait un ping à la fois (un second appelant reçoit -4), le RTT a la résolution de 10 ms du PIT, aucune erreur ICMP n'est envoyée, et les fragments sont rejetés. L'e1000 de QEMU retient les trames reçues pendant environ 1 s après l'activation du récepteur, si bien qu'un ping tapé juste après le démarrage peut nécessiter un second who-has. Détails dans `docs/network.md`, « Limits ».
- Les problèmes plus anciens listés dans `docs/TODO.md` sont toujours ouverts : des blocages du selftest vus seulement avant le correctif de la boucle d'inactivité (aucun depuis, sur 280 exécutions), une attente ATA périmée après qu'un processus est tué en pleine commande, un fils réservé qui reste bloqué si son parent meurt d'abord, une possible fuite de cadre dans `elf_load()`, et 44 octets de tas du noyau perdus quand `selftest` est tué pendant « file create ».

<!-- entry-sha256: c5f888aa2eea2dbd -->
## [0.23.0] - 2026-10-02 - Phase 23: libération de la mémoire des processus

### Ajouté
- **Le répertoire de pages et les tables de pages d'un processus sont libérés quand il se termine (Phase 23-B).** Jusqu'ici, `process_exit()` libérait les pages de données utilisateur (depuis la Phase 21) mais gardait le répertoire de pages et chaque table de pages propre au processus, 3 à 4 pages par processus, si bien que chaque `run`, `fork()` et `exec()` terminé retirait de la mémoire de la réserve pour de bon. Le nouveau `vmm_destroy_directory()` dans `kernel/memory/vmm.c` fait tout le démontage en une seule section sans interruptions :
  1. Si le répertoire à libérer est celui chargé dans CR3, il charge d'abord le répertoire du noyau. Ce répertoire a les mêmes PDE 0 et 1 (la correspondance identité de 0–8 Mo), si bien qu'un processus qui se termine lui-même continue de tourner sur sa pile noyau statique jusqu'à `scheduler_yield()`, et ne perd que son mappage utilisateur.
  2. Pour chaque PDE à partir de 2 avec `VMM_USER`, il retire une référence à chaque page utilisateur présente et libère la table de pages. Une page encore partagée en copie à l'écriture avec un autre processus reste allouée jusqu'à ce que son dernier détenteur la lâche.
  3. Il libère la page du répertoire.
  - Les PDE 0 et 1 pointent vers les deux tables de pages statiques du noyau, que tous les répertoires partagent ; elles ne sont jamais touchées, et une PDE sans `VMM_USER` est sautée. Le répertoire du noyau lui-même et 0 sont refusés.
  - Il n'y a pas d'état zombie ni de récupérateur différé, parce que la pile noyau est un tableau statique par emplacement et que rien d'autre n'a besoin de survivre à la sortie. `process_exit()` copie et met à zéro `cr3`, libère le répertoire et marque l'emplacement inutilisé dans la même section, de sorte qu'une seconde sortie du même processus trouve l'emplacement inutilisé et ne fait rien.
  - Un processus tué pendant qu'il est bloqué sur `waitpid`, un tube ou une commande ATA n'est plus jamais ordonnancé, si bien que rien ne parcourt son répertoire libéré.
- Tests 33 et 34 du selftest (34 au total, contre 32) : 30 cycles de `fork()`+exit (chaque fils force une copie à l'écriture) et 20 cycles de `exec()`+exit de `cat` doivent laisser le compte de pages libres du PMM exactement là où il était.
- `pmm_free_page()` d'une page non allouée (déjà libre, ou hors limites) affiche `pmm: ERROR free of a page that is not allocated (double free?): 0x...` sur le port série. Il revenait auparavant sans un mot. Rien d'autre ne change dans ce cas.
- Documentation : « Freeing a process's address space » et « Double frees » dans `docs/memory.md`, « Exit and the CR3 in use » dans `docs/scheduler.md`, tests 33 et 34 dans `docs/testing.md`.

### Modifié
- Les chemins d'échec de `fork()` et `exec()` (chargement ELF, pile utilisateur, aucun emplacement libre) libèrent le répertoire à moitié construit, ses tables de pages et les pages déjà mappées. Ils les laissaient fuir auparavant.
- `sys_kill()` sur le pid de l'appelant quitte maintenant le processeur comme `sys_exit()`. Il revenait auparavant en mode utilisateur, ce qui ne marchait que parce que le répertoire fuyait.
- ROADMAP.md : la Phase 23 et les sous-phases 23-A à 23-C sont marquées comme faites. La note précédente selon laquelle la Phase 23 corrigerait la conception du tas et de la correspondance identité était fausse : le tas noyau fixe de 256 Ko, la limite de 192 Ko sur les programmes FAT16 qui en découle, et la façon dont le noyau n'atteint les cadres physiques que par la correspondance identité 0–8 Mo n'ont pas été touchés. Aucune phase n'est programmée pour ce travail et il doit avoir lieu avant le portage de DOOM (Phase 31). ROADMAP.md, `PROGRESS.md` et `docs/memory.md` le disent maintenant.
- `docs/kernel.md`, `docs/testing.md`, `docs/security.md` et `docs/pipes.md` ne décrivent plus la fuite du répertoire comme présente, et `docs/kernel.md` renvoie à la Phase 28 (et non 23) pour la dépréciation des appels système.
- `tools/prev/` contient maintenant l'instantané de la v0.22.1 (noyau + ramfs compilés depuis le tag `v0.22.1` dans un worktree propre), si bien que l'entrée GRUB « previous release » de cette version est la v0.22.1.
- `kernel/version.h` est à `0.23.0`, phase `23` « process memory release » ; la bannière du README et le tableau des phases suivent.

### Problèmes connus
- Quatre problèmes plus anciens sont consignés dans `docs/TODO.md` et non corrigés. Le premier, vu en validant cette release : après avoir tué `selftest` avec Ctrl+C pendant son test « file create », le tas du noyau a rétréci de 44 octets (229344 B à 229300 B) et y est resté ; la cause n'est pas connue. Les trois autres ont été trouvés en faisant ce travail : un processus tué en pleine commande ATA laisse un pointeur d'attente périmé dans `kernel/drivers/ata.c` (il peut réveiller le mauvais processus si l'emplacement est réutilisé, et la porte ATA n'est jamais libérée si le processus la détenait) ; un fils réservé par `fork()` ou `SYS_EXEC_PIPE` reste bloqué pour toujours si son parent est tué avant de le rendre prêt ; `elf_load()` ferait fuir un cadre si deux segments d'un programme partageaient une page, ce qu'aucun programme de l'arbre ne fait.

<!-- entry-sha256: 8e835caeb0778a2c -->
## [0.22.1] - 2026-10-02 - Patch: situation de concurrence dans la sortie console corrigée

### Corrigé
- **Situation de concurrence dans la sortie console, trouvée en validant la Phase 22.** Taper dans le shell pendant qu'un programme lancé en arrière-plan avec `run` continuait d'afficher corrompait l'écran : caractères perdus ou doublés, nom de commande brouillé, et dans le pire des cas ce qui ressemblait à une commande qui se relançait toute seule.
  - Cause : `vga_putchar()`, `vga_clear()` et `vga_set_cursor()` dans `kernel/drivers/vga.c` lisaient et écrivaient `term_col`, `term_row` et le tampon VGA sans rien pour empêcher une préemption. Tout processus les atteint par `SYS_WRITE` (l'écho des touches du shell compris), `SYS_CLEAR` et `SYS_GOTOXY`. Un tic de minuteur tombant en pleine écriture laissait cet état partagé à moitié mis à jour pour le processus exécuté ensuite. Un tic au milieu de la boucle de copie d'environ 2000 cellules de `vga_scroll()` pouvait déchirer tout un défilement, en dupliquant ou en supprimant une ligne ; c'était le symptôme de la « commande relancée toute seule ».
  - Le tampon de ligne du shell et le tampon circulaire du clavier ont été vérifiés et ne sont pas en cause : le premier est privé à chaque processus et le second a un producteur et un consommateur.
  - Correctif : tout le corps de chacune des trois fonctions s'exécute maintenant entre `irq_save()` et `irq_restore()`, le même schéma que celui de `fat16.c`. C'est sans danger ici parce que rien dans `vga.c` n'attend une IRQ, contrairement aux E/S disque.
  - Inchangé : deux processus qui affichent en même temps entrelacent toujours leur sortie ligne par ligne, et l'écho de ce que vous tapez se mélange avec la sortie d'un autre processus. C'est ainsi que se comporte un terminal partagé. Les tampons FAT16 conservés à travers des écritures disque bloquantes (verrou prévu pour la Phase 29) sont un problème distinct et n'ont pas été touchés.

### Ajouté
- Test 32 du selftest (32 tests au total, contre 31) : quatre fils et le parent écrivent chacun environ 4000 octets à la fois, ce qui force la situation de concurrence ci-dessus. Aucun appel système ne relit l'écran, le test vérifie donc ce qu'il peut : chaque fils est récupéré et un appel système sans rapport se comporte toujours normalement ensuite.
- Un test manuel dans `docs/testing.md` : taper une commande pendant que `run selftest` affiche encore et vérifier à l'œil qu'aucune ligne n'est dupliquée ni perdue et qu'aucune commande ne s'exécute deux fois.

### Modifié
- `kernel/version.h` passé à `0.22.1` (PATCH : pas de nouvelle phase, `BOOLEOS_PHASE` reste `22`) ; la bannière du README suit.
- `docs/hal.md` et `PROGRESS.md` décrivent la section sans interruptions dans `vga.c` ; le problème connu de la frappe pendant qu'un programme affiche a disparu de `docs/TODO.md`.

<!-- entry-sha256: 49211af4fe9065fc -->
## [0.22.0] - 2026-09-28 - Phase 22: unlink()/rmdir()

### Ajouté
- **`unlink()`/`rmdir()` (Phase 22).** `fat16_unlink()`/`fat16_rmdir()` marquent l'entrée de répertoire `0xE5` et libèrent la chaîne de clusters dans chaque copie de la FAT, l'entrée d'abord puis la FAT (un plantage entre les deux perd de la place, mais ne laisse jamais une entrée vivante pointant vers des clusters libérés). `rmdir` refuse un répertoire non vide (pas récursif) et les deux refusent un fichier ouvert dans un processus vivant ou un répertoire qui est le cwd d'un processus, ce qui est vérifié via un rappel `fat16_busy_fn` pour que `fat16.c` reste sans connaissance des processus. `SYS_UNLINK` (35) et `SYS_RMDIR` (36) ; enveloppes libnos `nos_unlink()`/`nos_rmdir()`. La libération et l'allocation des clusters FAT se font maintenant avec les interruptions coupées (pas les E/S disque : `ata_wait_irq()` bloque sur l'IRQ avec les interruptions actives).
- Tests 25–31 du selftest (31 au total, contre 24) : `unlink()` d'un fichier et un second `unlink()` qui échoue, `unlink()` qui refuse un fichier ouvert puis réussit après fermeture, `rmdir()` d'un répertoire vide et un second `rmdir()` qui échoue, `rmdir()` qui refuse un répertoire non vide puis réussit une fois vidé, `unlink()`/`rmdir()` qui refusent le mauvais type et la racine/`.`/`..`, `rmdir()` qui refuse un répertoire qui est le cwd d'un processus vivant (le sien compris), et un nettoyage compté qui supprime chaque fichier et répertoire créé par la suite. L'ancienne note `[INFO]` sur les fichiers laissés sur le disque a disparu.
- Documentation de la phase : une section « Deleting files and directories » dans `docs/filesystem.md` (les étapes de suppression, pourquoi l'entrée de répertoire est écrite avant la FAT, les vérifications d'utilisation, et la situation de concurrence sur le secteur de répertoire laissée ouverte comme dette de la Phase 29, avec un cas reproduit : deux `run selftest` à la fois peuvent faire échouer le nettoyage, mais des noms de test partagés et le refus lié au cwd peuvent le provoquer à eux seuls, ce n'est donc pas à soi seul une preuve de la concurrence) ; lignes 35/36 de `docs/syscalls.md` ; `docs/sdk.md` liste les nouvelles enveloppes.
- `SECURITY.md` (racine du dépôt, le fichier que montre l'onglet Security de GitHub) : versions prises en charge (seulement le dernier tag, `v0.21.0` à l'époque), comment signaler une vulnérabilité (email `theshannondev@gmail.com`, au mieux, sans SLA, sans prime, la réception du rapport est confirmée), et une section « Phase 21: Copy-on-write fork() hardening » (compteur de références par page, `user_kptr_write()` qui casse la copie à l'écriture avant les écritures du noyau, `CR0.WP`, limites connues). La matière des Phases 14 et 19 reste dans `docs/security.md` et est liée, pas copiée.

### Modifié
- `sys_kill()` ferme maintenant les fd et les extrémités de tube du processus tué avant `process_exit()` (seul `sys_exit()` le faisait auparavant), si bien que `unlink()` ne refuse plus un fichier pour toujours juste parce que le processus qui l'avait ouvert a été tué au lieu de se terminer.
- Deux problèmes connus trouvés en validant cette phase, consignés et non corrigés : deux `run selftest` simultanés peuvent faire échouer le test de nettoyage (30/31, cause non isolée, voir `docs/filesystem.md`) ; taper dans le shell pendant qu'un programme lancé avec `run` affiche encore brouille la saisie (caractères perdus ou doublés, une commande qui se relance toute seule ; `run` n'attend pas le programme, si bien que la lecture de ligne du shell et la sortie du programme ont lieu en même temps), consigné dans `docs/TODO.md`.
- `CLAUDE.md`, « Regra de push » : une ligne de portée précise que la section (exception documentation seule comprise) ne décide que de ce qui justifie un push vers `main` ; `nightly` accepte toujours un push à la fin d'une unité de travail ou d'une session terminée, documentation seule comprise. La seule puce qui désignait `nightly` entre parenthèses dit maintenant correctement `main`.
- `docs/security.md` : la courte note de la Phase 21 est devenue une section complète, « Copy-on-write fork() and memory safety (Phase 21) », et le bloc « Relevant files » liste les fichiers de la Phase 21.
- La ligne 25 de `docs/syscalls.md` ne décrit plus `fork()` comme « not copy-on-write » (périmé depuis la Phase 21).
- `tools/prev/` contient maintenant l'instantané de la v0.21.0 (noyau + ramfs compilés depuis le tag `v0.21.0` dans un worktree propre), si bien que l'entrée GRUB « previous release » de cette version est la v0.21.0.

<!-- entry-sha256: 13f10396c6ac04ac -->
## [0.21.0] - 2026-09-27 - Phase 21: fork() en copie à l'écriture

### Ajouté
- **`fork()` en copie à l'écriture (Phase 21).** `process_fork()` ne copie plus les pages du parent. Chaque page utilisateur est mappée dans le fils sur le même cadre physique, une page inscriptible devient en lecture seule avec le nouveau bit PTE `VMM_COW` (bit 9, l'un des bits que le processeur laisse à l'OS) dans les deux processus, et le compteur de références du cadre augmente de un. L'entrée TLB du parent est invalidée avec `invlpg` juste après le changement de sa PTE. Tout le passage s'exécute avec les interruptions coupées. Une page déjà en lecture seule sans `VMM_COW` reste en lecture seule dans les deux, et une écriture dessus reste une vraie faute.
- Compteur de références par page dans le PMM (`pmm_refcount[]`, un `uint16_t` par page, 4 Ko dans `.bss` ; `PROCESS_MAX` vaut 16, et une vérification à la compilation fait échouer le build s'il atteint un jour la limite du type). Chaque allocation commence à 1 ; `pmm_page_ref()` en ajoute une, et `pmm_free_page()` en retire maintenant une et ne rend la page à la réserve qu'à 0. Une page mappée sans compteur (réservée avec `pmm_mark_used()`) compte comme ayant un propriétaire, si bien que la partager ne peut jamais la faire paraître libre. L'allocation, la prise de référence et la libération s'exécutent avec les interruptions coupées.
- `vmm_cow_break()` : rend une page en copie à l'écriture inscriptible en privé. Le dernier propriétaire récupère la page inscriptible sur place sans copie ; tout autre propriétaire reçoit une copie neuve et lâche sa référence sur la page partagée. Le gestionnaire de défaut de page l'appelle pour une écriture sur une page présente (`exception_handler()`, bits 0 et 1 du code d'erreur) et revient pour que le processeur retente l'écriture ; s'il n'y a pas de mémoire pour la copie, la faute suit le chemin fatal comme avant.
- Les écritures du noyau dans la mémoire utilisateur (`copy_to_user()`, `SYS_GETARG`) passent par un nouveau `user_kptr_write()` qui casse d'abord la copie à l'écriture. Le noyau écrit via des adresses physiques, la PTE en lecture seule seule ne l'empêcherait donc pas d'écrire dans un cadre qu'un autre processus mappe encore.
- `SYS_PAGEREF` (34) / `nos_pageref(addr)` : compteur de références de la page derrière une adresse utilisateur (1 = privée, N = partagée par N processus), pour les tests.
- `kernel/irq.h` : `irq_save()`/`irq_restore()`, sortis de `process.c` et partagés avec `pmm.c`/`vmm.c`.
- Tests 22–24 du selftest (24 tests au total) : les écritures du parent et du fils restent privées dans les deux ordres, avec le compteur à 2 après `fork()` et à 1 après la première écriture ; trois générations partagent une page et le compteur passe de 3 → 2 → 1 quand le plus jeune puis celui du milieu se terminent sans écrire, avec le contenu de la page intact ; quatre fils réécrivent quatre pages partagées pendant ~300 ms chacun sous préemption du minuteur, et le parent finit avec son propre contenu et un compteur de 1 sur chaque page.
- Documentation de la phase : une section « Copy-on-write fork() » dans `docs/memory.md` (le bit `VMM_COW`, le compteur de références, ce que font `fork()` et le gestionnaire de défaut de page, `CR0.WP`, ce que `process_exit()` libère et ce qui fuit encore), `SYS_PAGEREF` dans `docs/syscalls.md`, et des mises à jour de `docs/scheduler.md`, `docs/security.md` et `docs/testing.md` (tests 22 à 24, 24 tests au total).
- `.claude/skills/de-ai-writing/` : skill de projet pour réécrire un texte sans les signes d'écriture par IA catalogués dans le guide « Signs of AI writing » de Wikipédia (`SKILL.md` avec le déroulement, `references/signs.md` avec le catalogue complet et un correctif pour chaque signe). `CLAUDE.md` gagne une section exigeant que les textes publics (README, CHANGELOG, CONTRIBUTING, commentaires de code, publications sur les réseaux, modèles d'issue) passent par là ; les faits, chiffres et affirmations restent inchangés. Le scanner optionnel `scripts/check_ai_signs.py` n'a pas été ajouté ; la relecture manuelle avec `references/signs.md` est le repli. Pas encore appliqué à la documentation existante.
- Modèles d'issue GitHub dans `.github/ISSUE_TEMPLATE/` (rapport de bogue, demande de fonctionnalité, rapport de démarrage/compatibilité).
- `CONTRIBUTING.md` : guide de contribution avec la politique des pull requests. Les PR doivent être générées par IA, et le commit doit le prouver avec un trailer `Co-Authored-By` nommant l'outil d'IA (Claude Code l'ajoute automatiquement) ; les PR sans le trailer sont fermées, et le code qui se lit comme écrit à la main malgré lui est renvoyé pour être refait. Il liste aussi quoi lire avant d'ouvrir une PR (`CLAUDE.md`, `ROADMAP.md`), l'attente de compiler et démarrer en local, et les types de contributions bienvenus.

### Modifié
- `process_exit()` retire maintenant la référence du processus qui se termine sur chacune de ses pages utilisateur, si bien qu'une page est libérée quand plus aucun processus ne la mappe (la partie pages de données de ROADMAP 23-A/23-C, ramenée dans la Phase 21). Le répertoire de pages et les tables de pages fuient toujours (23-B). La libération, la mise à zéro de `cr3` et le marquage de l'emplacement comme inutilisé ont lieu dans une seule section sans interruptions, et un emplacement réclamé par `fork()`/spawn commence avec `cr3 = 0`, de sorte que tuer un processus à moitié construit ne parcourt jamais le répertoire de l'occupant précédent.
- CR0.WP est positionné en même temps que la pagination, si bien qu'une écriture en ring 0 à travers une PTE utilisateur en lecture seule provoque une faute (et est résolue si elle est en copie à l'écriture) au lieu d'écrire dans le cadre partagé.
- `vmm_map_user_page()` est maintenant une enveloppe de `vmm_map_user_page_flags()` ; nouveau `vmm_get_user_pte()`.
- ROADMAP.md : la Phase 26 gagne la sous-phase 26-E (pilote de clavier USB HID) et l'événement d'entrée canonique, qui était 26-E, devient 26-F et s'appelle **Deflection** ; la Phase 27 est découpée en 27-A **Cathode** (API graphique / pilote framebuffer) et 27-B **Raster** (lanceur/grille, l'interface graphique livrée dans la phase, au-dessus de Cathode).
- `tools/prev/` contient maintenant l'instantané de la v0.20.1 (noyau + ramfs compilés depuis le tag `v0.20.1`), si bien que l'entrée GRUB « previous release » de la version suivante est une vraie release.
- ROADMAP.md : la Phase 21 est marquée comme close ; les parties pages de données de 23-A et 23-C sont marquées comme faites dans le travail de la Phase 21.
- `kernel/version.h` passé à `0.21.0`, phase `21` « Copy-on-write fork() ».

### Corrigé
- `make test-elf` échouait sur le programme qu'il chargeait en dernier une fois que `selftest.elf` a grossi (ses nouveaux tampons de test alignés sur les pages) : `tools/test_elf_load.c` ne démappait jamais les pages et tampons d'image des chargements précédents, et ses milliers de chargements de fuzz épuisaient l'espace `mmap` 32 bits de l'hôte. Chaque chargement est maintenant libéré avant le suivant. Le chargeur ELF du noyau n'était pas en cause.
- `CONTRIBUTING.md` : suppression d'une référence à un composant (`cathode_host`, SDL2) qui n'existe pas dans le noyau de BooleOS.
- Les liens vers le dépôt dans `README.md`, `docs/quickstart.md` et `docs/setup.md` (page des releases, lien vers les sources, URL de `git clone`) pointent maintenant vers `github.com/BooleSystems/BooleOS` ; ils avaient encore l'ancien chemin d'avant le déménagement.

<!-- entry-sha256: bb97f4bb4eff5345 -->
## [0.20.1] - 2026-09-25 - Patch: l'argument de démarrage `debug` fonctionne ; renommage en BooleOS et déménagement du dépôt

### Ajouté
- ROADMAP.md : nouvelle sous-phase 26-E (`input_event_t` canonique unifiant les entrées PS/2 et USB HID), qui clôt la Phase 26.
- Tags de release pour chaque version de ce journal : `v0.2.0` à `v0.16.0` ont été créés rétroactivement (annotés, au commit qui a clos chaque version, avec la date du commit d'origine), rejoignant les `v0.0.1`, `v0.1.0` et `v0.17.0`–`v0.20.0` existants. Les 26 tags `v0.0.1`–`v0.20.0` existent maintenant tous.
- Paquets de release rétroactifs pour `v0.0.1`–`v0.20.0`, chacun construit depuis un checkout propre de son tag : l'ISO amorçable (nommée comme la compilation la produisait, `nullos.iso`), un `disk.img` FAT16 vierge pour les versions qui en ont un (0.10.0 et suivantes), un `README.txt` par version qui décrit ce que fait cette ISO précise et comment la lancer dans QEMU, la documentation d'origine de cette version laissée intacte, et une traduction anglaise de la documentation des versions en portugais (0.0.1–0.10.0).

### Modifié
- **Projet renommé de NullOS en BooleOS.** L'ancien nom était trop générique et déjà saturé sur GitHub (plusieurs projets sans rapport appelés « NullOS »). Le nouveau nom fait référence à George Boole et à l'algèbre de Boole, la base mathématique de tout circuit numérique.
  - La prose et les textes de l'interface (bannière de démarrage, logo ASCII, `fetch`, entrées GRUB, README, ROADMAP, `docs/*.md`, `CLAUDE.md`) disent maintenant « BooleOS ».
  - Macros/préfixes `NULLOS_*` -> `BOOLEOS_*` (`kernel/version.h`, variables d'environnement de compilation, `@BOOLEOS_VERSION@` dans `tools/grub.cfg.in`).
  - Artefacts de compilation : `nullos.elf` -> `booleos.elf`, `nullos.iso` -> `booleos.iso`, `/boot/prev-booleos.elf`, zip de release `booleos-X.Y.Z.zip`, étiquette de volume FAT `BOOLEOS` ; `user/lib/nullos.{c,h}` -> `user/lib/booleos.{c,h}` ; `tools/prev/nullos.elf` seulement renommé (le contenu de l'instantané v0.20.0 est intact).
  - Volontairement inchangés : le préfixe d'API `nos_*`/`libnos`/`nosstdio`, les liens vers le dépôt dans la documentation (il reste à les pointer vers le nouvel emplacement), la terminologie C `NULL` et « null-terminated », et les entrées historiques de ce journal.
- Dépôt déplacé dans l'organisation BooleSystems (`github.com/BooleSystems/BooleOS`) ; l'historique du projet et les tags ont été repris.
- Attribution du copyright et de la licence mise à jour pour refléter le mainteneur actuel.
- Historique git réécrit pour le déménagement : l'identité de l'auteur, du committer et du tagger, le détenteur du copyright dans `LICENSE` et les liens vers le dépôt dans la documentation historique ont été normalisés. Chaque hash de commit a changé, les hashes cités dans d'anciennes notes ou issues ne mènent donc plus nulle part ; les messages de commit, les dates et les noms de tags sont inchangés sur le fond.
- `.gitignore` gagne `*.log` (les journaux série capturés à la main avec `make run ... | tee boot_serial.log` ne devraient pas être suivis, voir Supprimé).
- `kernel/version.h` passé à `0.20.1` (PATCH : pas de nouvelle phase, seulement le correctif de l'argument de démarrage `debug` ci-dessous) ; la bannière du README suit.

### Corrigé
- **L'argument de démarrage `debug` de l'entrée GRUB « serial debug mode » ne faisait rien.** GRUB le passait et le noyau pouvait lire la ligne de commande, mais aucun code ne le cherchait, si bien que cette entrée démarrait exactement comme celle par défaut. `hal_boot_init()` positionne maintenant un drapeau global, `g_debug_boot`, quand le mot `debug` est sur la ligne de commande. Tant qu'il est positionné, `kmain` écrit des détails `[DEBUG]` en plus sur le port série uniquement (rien ne change à l'écran) : la ligne de commande et la carte mémoire du chargeur région par région, les valeurs de configuration de démarrage qui décident du Safe Mode (`fail_count`, seuil, drapeau `safemode`, plantage en attente), et une ligne par étape de démarrage (ATA, configuration de démarrage, PMM, pagination, tas, ordonnanceur, FAT16, PCI, ramfs/shell) avec le compteur de tics du PIT. Aucun nouveau sous-système, aucune allocation. Sans l'argument, la sortie de démarrage est inchangée. Documentation : `docs/setup.md` (« Debug via serial »), `docs/quickstart.md`, `docs/safemode.md`.

### Supprimé
- `kernel/main.c.save` : un fichier de sauvegarde d'éditeur commité par erreur.
- `tools/boot_serial.log` : une transcription série de 491 lignes capturée à la main en testant le gestionnaire de plantage de la v0.20.0, commitée par erreur dans le peaufinage de cette version ; plus suivie maintenant que `.gitignore` exclut `*.log`.
- Un tag `Untagged` égaré (reste d'un brouillon de release) qui ne correspondait à aucune version.

<!-- entry-sha256: 5ecea46838deda15 -->
## [0.20.0] - 2026-09-20 - Phase 20: Le gestionnaire de plantage mène au Safe Mode

### Ajouté

- **Un plantage redémarre en Safe Mode.** Une exception processeur non gérée se terminait auparavant par un écran rouge et une boucle `hlt` ; maintenant, `exception_handler()` enregistre un rapport de plantage dans le secteur de configuration de démarrage (LBA 1, le même que `boot_fail_count`), montre l'écran rouge pendant ~3 s et réinitialise la machine (l'impulsion du 8042, puis une triple faute s'il ne répond pas en ~0,5 s compté sur le PIT brut). Le démarrage suivant va directement en Safe Mode avec une bannière de plantage (`system crashed: #PF Page Fault at EIP 0x...`) et une nouvelle entrée de menu « 6. View last crash details » (exception, EIP, code d'erreur, CR2 et drapeaux décodés pour un défaut de page, durée de fonctionnement). L'enregistrement (clés `crash_pending`, `crash_type`, `crash_eip`, `crash_err`, `crash_cr2`, `crash_ticks`) est acquitté par « Reboot normally » et supprimé après le prochain démarrage normal complet, de sorte qu'entrer en Safe Mode et en sortir ne le perd jamais. Un plantage qui n'a pas pu être enregistré (pas encore de disque, pas de secteur de configuration) s'arrête avec l'écran lisible, comme avant, au lieu de redémarrer. Une seconde exception pendant le traitement saute le vidage et va directement à la réinitialisation. Les nouveaux `kernel/crashdump.c/h` contiennent le format d'enregistrement et la logique de sauvegarde, de chargement et d'effacement.
- Le chemin de sauvegarde ne dépend de rien qui puisse être cassé : des E/S ATA par scrutation uniquement (`ata_crash_read_sector`/`ata_crash_write_sector`, `block_*_polled()` dans la HAL : pas de verrou, pas d'IRQ, pas d'ordonnanceur, des attentes bornées, une réinitialisation logicielle d'un canal resté en pleine commande), un tampon statique, pas de tas. Nouvelles fonctions `bootcfg_buf_*` (le magasin de texte sur un tampon explicite, des nombres hexadécimaux, `bootcfg_remove()`), `timer_poll_delay_ms()` (nouveaux `kernel/timer.c/h`), `power_reboot_request()` (détaché de `power_reboot()`), `exception_name()`.
- Une trace temporaire, uniquement sur le port série, de chaque étape du `probe()` ATA (`[ATADBG]`, marquée `TEMP-DEBUG(ata-probe)` dans `kernel/drivers/ata.c`) reste dans le noyau pour attraper le rare « no disk » intermittent au démarrage (voir `PROGRESS.md`) ; elle n'écrit que sur le port série.
- **Commande du shell `crash <de|pf|gpf>`**, un outil de débogage qui provoque une faute exprès (#DE, une lecture de `0xDEADBEEF`, #GP) pour que toute la chaîne puisse être testée de façon répétable avec `make run-reboot-test`. Documentée dans `docs/safemode.md`.
- `tools/boot_serial.log` : une transcription série capturée à la main de la commande `crash` exerçant les trois types de faute, ajoutée à l'arbre pendant les tests de cette phase et dont on a découvert plus tard qu'elle avait été commitée par erreur (supprimée dans la 0.20.1).

### Modifié

- **Feuille de route renumérotée :** la phase du gestionnaire de plantage a pris le numéro 20, toutes les phases prévues après elle ont donc avancé d'un (le `fork()` en copie à l'écriture est maintenant la 21, `unlink()` la 22, la libération de mémoire la 23, `e1000` la 24, AHCI la 25, xHCI la 26, framebuffer/interface graphique la 27, la dépréciation des appels système la 28, la deuxième passe d'audit la 29, le peaufinage la 30, le portage de DOOM la 31). Les références dans `ROADMAP.md`, `PROGRESS.md`, la documentation et les commentaires du code ont été mises à jour ; les anciennes entrées du CHANGELOG gardent les numéros de leur époque.
- `power_reboot()` a été scindé : `power_reboot_request()` ne fait qu'envoyer une impulsion sur la ligne de réinitialisation.
- Documentation : `docs/safemode.md` (le gestionnaire de plantage, le format d'enregistrement, le déroulement, comment tester), `docs/kernel.md`, `docs/hal.md` (les E/S bloc par scrutation), `docs/shell.md` (`crash`), `docs/testing.md` (le test de plantage manuel), `docs/setup.md` (`make run-reboot-test` pour le test de plantage) et le README.

<!-- entry-sha256: 0420fa271fe0f626 -->
## [0.19.0] - 2026-09-20 - Phase 19: SDK / expérience de développement d'applications

### Ajouté

- **`exec()` exécute des programmes depuis FAT16**, et pas seulement depuis le ramfs intégré à l'ISO. Le programme est trouvé avec `vfs_open()`, la recherche qu'utilise toute ouverture de fichier : le ramfs d'abord (de sorte qu'un fichier du disque ne peut jamais masquer un programme système), puis FAT16 résolu par rapport au cwd de l'appelant, si bien que `run dir/prog.elf` fonctionne. Un programme FAT16 est lu en entier depuis le disque d'après la taille de son entrée de répertoire (192 Ko au plus) dans un tampon temporaire du tas, chargé et libéré ; le chemin du ramfs reste sans copie. Aucun changement au format sur disque.
- **SDK pour écrire des programmes en dehors de l'arbre du noyau :** `sdk/hello.c` (le modèle) et `sdk/Makefile`, qui compile chaque `*.c` en `build/<name>.elf` en réutilisant les drapeaux de compilation, le script d'édition de liens (`user/link.ld`) et les sources de bibliothèque du système, et `make inject PROG=<name>` pour copier le résultat dans `build/disk.img` sans reconstruire l'ISO. Nouveau guide `docs/sdk.md` pour quelqu'un qui écrit un programme (règles, compilation, exécution, la bibliothèque, `printf`).
- **Famille `printf` dans libnos** (`user/lib/nosstdio.c`, 253 lignes nouvelles) : `printf`, `vprintf`, `sprintf`, `snprintf`, `vsnprintf` avec les noms standard de la libc (`%d %i %u %x %X %c %s %p %%`, les drapeaux `- 0 + space`, largeur et précision (aussi `*`), `h`/`hh`/`l`). Pas de virgule flottante, pas de 64 bits, pas de `#`. Un objet séparé lié uniquement aux programmes qui l'utilisent.
- **`make test-elf`** (`tools/test_elf_load.c`, 151 lignes nouvelles) : un test côté hôte du vrai `kernel/elf.c` sur chaque programme utilisateur compilé, plus des troncatures, du fuzzing d'en-têtes et des en-têtes hostiles fabriqués.
- selftest : trois nouveaux tests (exec d'un programme qui n'existe que sur FAT16 ; programmes mal formés, tronqués et manquants rejetés ; la famille printf), 154 lignes nouvelles dans `user/selftest.c`, 21 tests au total.
- `docs/quickstart.md` (124 lignes nouvelles) et `docs/sdk.md` (103 lignes nouvelles).

### Modifié

- `elf_load()` (`kernel/elf.c`/`elf.h`) prend la taille du fichier et ne fait plus confiance à l'image : la table des en-têtes de programme et les données de fichier de chaque segment sont vérifiées par rapport à elle, les segments doivent se trouver dans `[0x00800000, 0x02000000)`, et toutes les vérifications utilisent une arithmétique 64 bits pour qu'un champ 32 bits ne puisse pas déborder. Tous les en-têtes sont validés avant que quoi que ce soit soit mappé. Cela clôt aussi le point « `elf_load` never receives the file size / `page_end` overflow » du plan de la Phase 28. `exec()`/`exec.h` transmettent la taille.
- Le tas du noyau est porté à 256 Ko à son initialisation, et `heap_expand()` prend exactement la page physique à `heap_end` (`pmm_alloc_page_at()`, nouveau dans `kernel/memory/pmm.c/h`) au lieu de la plus basse libre : les adresses virtuelles du tas sont les adresses physiques mappées à l'identique (voir Corrigé). Le tas ne peut plus grandir une fois qu'il existe des processus, une limite consignée dans `PROGRESS.md` pour la Phase 22.
- `tools/Makefile` : les ELF utilisateur ont la cible `user` comme prérequis d'ordre uniquement, de sorte que toute cible qui en a besoin compile d'abord `user/`.
- `tools/prev/` contient la compilation v0.18.0 (l'entrée GRUB « previous release » de cette version).
- Documentation mise à jour pour cette phase : `docs/testing.md` (le selftest à 21 tests et `make test-elf`), `docs/filesystem.md` (`exec()` comme consommateur de `vfs_open()` et le risque du tampon partagé), `docs/syscalls.md` (résolution des noms de `SYS_EXEC` / `SYS_EXEC_PIPE`), `docs/security.md` (le chargeur ELF ne fait pas confiance au fichier), `docs/shell.md` (`run` d'un programme FAT16), `docs/setup.md` (`make test-elf`, la règle d'ordre uniquement) et le README (liste des fichiers, liste de la documentation, `make test-elf`).
- `CLAUDE.md` : une liste de vérification « Definition of Done » (littérale, pas en prose) en tête : ce qui doit être fait dans chaque commit de sous-tâche (une trace dans `docs/TODO.md`, une entrée `[Unreleased]` du CHANGELOG) et dans le commit de clôture d'une phase (l'entrée CHANGELOG consolidée comme point bloquant, README, ROADMAP, `version.h`, TODO résolus en vraie documentation, PROGRESS, table des appels système, selftest), se terminant par « lire cette liste point par point contre l'état réel des fichiers » ; plus les conventions de release : chaque version fusionnée dans `main` reçoit un tag annoté `vX.Y.Z`, `make snapshot` est lancé sur l'arbre tagué et `tools/prev/` commité de retour sur `nightly`, et une Release GitHub avec un zip prêt à lancer (ISO amorçable, image de disque vierge, un README avec la commande QEMU) est publiée : une version n'est pas publiée avec le seul tag.
- `ROADMAP.md` : une phase proposée « Crash handler leads into Safe Mode » est consignée (non numérotée, hors de l'ordre de priorité tant qu'elle n'a pas de place) : un plantage du noyau enregistre son vidage dans le secteur de configuration de démarrage, réinitialise tout seul et arrive en Safe Mode avec la raison et une entrée « view last crash ».
- Documentation séparée par public : le nouveau `docs/quickstart.md` couvre seulement « télécharger un zip de release, installer QEMU, lancer une commande » (pas de chaîne de compilation, pas de Docker, pas de compilation), et `docs/setup.md` est maintenant réservé aux développeurs. `setup.md` a été revérifié contre `tools/Makefile` et les scripts : il indique désormais que le Makefile lance `grub2-mkrescue` (le nom de Fedora) et que le script Docker n'installe ni `dosfstools` ni `python3` (les deux non vérifiés), documente `make disk`, `make snapshot`, les drapeaux exacts de `make run` (dont `-display sdl`), le menu GRUB à quatre entrées, le fait que l'argument de démarrage `debug` est analysé mais n'a pas encore d'effet, et ajoute une section « Branches and versions » (`main` = dernière release avec un tag annoté, `nightly` = travail quotidien, le suffixe `-nightly`, `tools/prev/`). `README.md` et `docs/kernel.md` renvoient maintenant au bon document dans chaque cas. Suite : les numéros de version dans le texte explicatif du quickstart sont maintenant les marqueurs `vX.Y.Z` (actuelle) et `vA.B.C` (release précédente) au lieu de valeurs codées en dur ; la section d'installation de QEMU couvre Linux, macOS (Homebrew, MacPorts) et Windows de façon égale ; une nouvelle section explique comment lancer l'ISO et l'image disque dans d'autres machines virtuelles (exigences générales, plus VirtualBox et VMware Workstation/Player pas à pas, y compris la conversion unique du raw en VDI/VMDK : des indications générales, non vérifiées par le projet) ; et `setup.md` explique maintenant comment passer sur la branche `nightly` pour compiler la version de développement.

### Corrigé

- Un défaut de page du noyau (`#PF` à l'intérieur de `vmm_get_user_phys_from_dir`) quand le tas devait grandir après qu'un processus existait. `heap_expand()` mappait `heap_end`, une adresse dans la plage 4–8 Mo mappée à l'identique, sur la page physique libre la plus basse, ce qui redirigeait la vue qu'avait le noyau de la page physique à cette adresse ; si elle contenait le répertoire de pages ou une table de pages d'un processus, le noyau lisait le contenu d'une autre page à travers. Latent depuis que le tas et les processus partageaient cette plage ; le premier `kmalloc` assez grand pour faire grandir le tas après le démarrage (un `exec()` depuis FAT16) l'a révélé.
- `make run` (ou toute cible qui a besoin des programmes utilisateur) juste après `make clean` échouait avec « No rule to make target ../build/user/init.elf » ; il compile maintenant d'abord `user/`.

<!-- entry-sha256: 00a50fed56a209d9 -->
## [0.18.0] - Phase 18: Fondations de sûreté et de portabilité (HAL, msg(ID), Safe Mode)

### Ajouté
- **Couche d'abstraction matérielle** (`kernel/hal.h`, `kernel/hal.c`, `docs/hal.md`) : une interface neutre vis-à-vis de l'architecture au-dessus des pilotes existants, sous forme de fines enveloppes de renvoi (les pilotes n'ont pas été réécrits).
  - Console : `console_putc`, `console_puts`, `console_put_hex`, `console_put_dec`, `console_set_color`, `console_clear`, `console_set_cursor`, `console_color_t` (`CONSOLE_*`).
  - Entrée : `input_poll_key`, `input_poll_raw`, `input_flush`.
  - Périphérique bloc : `block_read_sector`, `block_write_sector`.
  - Alimentation : `power_reboot`, `power_shutdown` (accessibles via `hal.h`).
  - Informations de démarrage : `hal_boot_init`, `boot_get_memory_map`, `boot_get_module`, `boot_get_info_region`, `boot_get_cmdline`, `boot_has_flag`, appuyés sur de nouveaux analyseurs Multiboot2 (carte mémoire, ligne de commande) dans `kernel/multiboot2.h`. Le noyau ignorait complètement la ligne de commande auparavant (le mot `debug` de l'entrée GRUB « serial debug mode » n'était jamais lu).
- **`msg(ID)`**, une table centrale pour tout le texte visible par l'utilisateur (une seule colonne en anglais ; ce n'est pas un système de traduction) : `kernel/messages.h/.c` (279/288 lignes nouvelles) pour le noyau (journal de démarrage, erreurs, vidages, noms d'exceptions, états de `ps`) et `user/lib/messages.h/.c` (85/98 lignes nouvelles) pour le shell, l'éditeur et `cat` (`umsg_id_t`, `UMSG_*`, liés uniquement à ces programmes). `msg()` ne renvoie jamais NULL (`"(?)"` pour un mauvais ID) et fonctionne depuis le gestionnaire d'exceptions. La sortie est inchangée. `selftest`/`forktest` et `init`/`spintest` ne sont pas migrés.
- **Safe Mode** (`docs/safemode.md`), un environnement de récupération à l'intérieur du même binaire du noyau, qui tourne en ring 0 avant que le PMM, le VMM, le tas, l'ordonnanceur, `exec` et les appels système existent :
  - un magasin de configuration de démarrage dans un secteur brut (LBA 1, dans la région réservée de FAT16, lu et écrit uniquement par les E/S bloc de la HAL, ligne magique `# nullos-config v1`, valeurs par défaut vides quand le secteur est invalide, protégé par `reserved_sectors` du secteur de démarrage) : `kernel/bootcfg.h/.c` (64/175 lignes nouvelles) ;
  - un compteur d'échecs de démarrage (`boot_fail_count`) : incrémenté juste après la mise en route du disque, remis à zéro à la première lecture du clavier ; à `BOOTCFG_FAIL_THRESHOLD` (3) démarrages ratés d'affilée, ou avec `safemode` sur la ligne de commande de démarrage, le noyau entre en Safe Mode au lieu de démarrer ;
  - une interface texte (`kernel/safemode.c`, 392 lignes nouvelles, tampons statiques, pas de tas) : redémarrage normal (remet le compteur à zéro), un sous-menu de redémarrage, des infos disque tirées du secteur de démarrage brut et un hexdump de secteur ; on ne quitte le Safe Mode qu'en redémarrant ;
  - un shell restreint en lecture seule (entrée de menu 5, `kernel/safeshell.c`, 180 lignes nouvelles) qui initialise le PMM, le VMM, le tas et FAT16 à la demande, une fois par session, et propose `help`, `ls`, `cat`, `pwd`, `cd`, `back` en appelant FAT16 directement : pas de processus, pas de `exec` ;
  - des entrées GRUB « NullOS (Safe Mode) » (drapeau `safemode`) et « NullOS v<version> (previous release) », qui démarre le noyau et le ramfs de la dernière release conservés ensemble dans le `tools/prev/` suivi ; `make snapshot` y enregistre la compilation actuelle (lancé à la main après avoir tagué une release, jamais automatiquement). `tools/prev/` contient la compilation v0.17.1.

### Modifié
- Tout ce qui est hors des pilotes passe par la HAL : `kmain`, `syscall.c`, `process.c`, `scheduler.c`, `exec.c`, `power.c`, `memory/{pmm,vmm,heap}.c`, `drivers/pci.c`, tous les accès disque de `fs/fat16.c`, ainsi que le gestionnaire d'exceptions et les lignes de progression de `idt.c` (la console de la HAL n'a pas d'état propre, cela n'ajoute donc aucun risque à cet endroit). Les appels de mise en route des pilotes restent directs. La vérification du nombre magique Multiboot de `kmain` passe par `hal_boot_init()`.
- `ata_init()` s'exécute juste après l'activation des interruptions, avant le PMM (il n'est toujours appelé qu'une fois), de sorte que le journal de démarrage montre `[ATA]` avant `[PMM]`.
- `pmm_init()` consomme la vraie carte mémoire du chargeur d'amorçage au lieu d'un seul bloc contigu fixe : seules les régions utilisables sont libérées (arrondies vers l'intérieur à des pages, les cartes fragmentées sont prises en charge), le premier Mo et la plage 1–4 Mo restent réservés, et `kmain` marque le module ramfs et le bloc d'informations Multiboot2 comme utilisés à leurs vraies adresses. Le plafond d'allocation est explicitement de 8 Mo (`PMM_LIMIT_ADDR`, 2048 pages) : le noyau touche les pages physiques via sa correspondance identité 0–8 Mo, rien au-dessus n'est donc distribué. C'est une atténuation d'un bogue préexistant consigné dans `PROGRESS.md` (correctif : Phase 22) ; `[PMM] Total` dans le journal de démarrage montre maintenant les 8192 Ko allouables (il montrait auparavant l'ancien plafond de 32768 Ko fixé à la compilation).
- `tools/make_disk.sh` passe `-R 8` à `mkfs.vfat` pour que le secteur 1 soit explicitement en dehors de FAT16 (les disques existants l'ont déjà : 4 secteurs réservés).
- `PROGRESS.md` consigne deux problèmes préexistants trouvés pendant cette phase : le noyau écrit dans des pages physiques via la correspondance identité sans vérification (`elf.c`, `process.c` ; Phase 22), et `edit` sans nom de fichier ne peut pas enregistrer (Ctrl+S annonce de façon trompeuse « saved (no disk) »).
- `kernel/version.h` : `0.18.0`, phase `18`, « Safety/portability foundation ».

### Corrigé
- `pmm_free_pages()` surévaluait du nombre total de pages depuis la Phase 2 : `pmm_used` commençait à 0 alors que le bitmap commençait tout occupé, si bien que libérer une région le rendait négatif (l'ancien journal de démarrage montrait `Free: 61440KB` pour `Total: 32768KB`). Il commence maintenant au total ; le libre au démarrage est de 1024 pages (4096 Ko), le vrai chiffre.

<!-- entry-sha256: 88390aa5d6f86d15 -->
## [0.17.1] - Patch de documentation : comblement des manques à la clôture de la v0.17.0 et restructuration de ROADMAP

### Corrigé
- README.md/PROGRESS.md : « For planned Phases 17–31 » corrigé en « 17–30 » (ROADMAP a été restructurée pour se terminer à la Phase 30, le portage de DOOM, avec la v1.0.0 qui se clôt juste après).
- README.md : `make run` documenté comme conservant `-no-reboot` ; les nouvelles cibles `make run-reboot-test`/`make inject` de la `[0.17.0]` documentées dans la section « Build and run ».
- docs/testing.md : le bloc de sortie attendue du selftest mis à jour avec la vraie sortie à 18/18 tests introduite dans la `[0.17.0]` (il montrait encore l'ancien bloc 13/13).

### Modifié
- PROGRESS.md : noté que l'entrée de repli GRUB permanente « NullOS vX.Y.Z (anterior) » que CLAUDE.md exige à chaque merge dans `main` n'a en réalité jamais été mise en place pour les merges de `v0.16.0`/`v0.17.0`, et qu'elle est due à la Phase 18-B de ROADMAP.

<!-- entry-sha256: 0fb74f1393701226 -->
## [0.17.0] - Phase 17: Nettoyage A (correctifs d'audit, outils libnos/shell, infrastructure de test et de compilation)

### Ajouté
- **Gestion de l'alimentation** (`kernel/power.c/h`) : `power_reboot()` envoie une impulsion au contrôleur 8042 (`0xFE` → port `0x64`) après avoir vidé son tampon d'entrée, et affiche un message d'échec si la machine tourne encore ensuite ; `power_shutdown()` trouve la fonction de gestion d'énergie PIIX4 (8086:7113) via `pci_find_device()` et écrit SLP_EN/SLP_TYP=0 dans son registre d'E/S `PM1a_CNT` (ACPI S5, fonctionne sous QEMU). `SYS_REBOOT (31)`/`SYS_SHUTDOWN (32)` et les commandes du shell `reboot`/`shutdown`.
- `pci_find_device(vendor, device, &bus, &dev, &fn)` et `SYS_PCI_FIND (33)` / `nos_pci_find()`, pour que `selftest` puisse chercher un périphérique précis (Intel 440FX, 8086:1237) au lieu de seulement « trouvé ≥ 1 » ; noté comme devant casser quand la Phase 24 passera QEMU à `-machine q35`. Les lectures de BAR PCI se font maintenant par type d'en-tête (type 0 : 6 BAR, pont de type 1 : 2, CardBus de type 2 : 1).
- `fat16_get_path(cluster, out, size)` / `SYS_GETCWD (30)` / `nos_getcwd()` / `pwd` du shell : reconstruit le chemin absolu d'un répertoire en remontant les entrées `..` et en cherchant le nom de chaque fils dans son parent, plafonné à `FAT16_PATH_MAX_DEPTH` (16) contre une chaîne corrompue.
- `vfs_write_all()` (remplacement d'un fichier entier, qui sous-tend `SYS_WRITE_FILE`) est maintenant distinct de `vfs_write()` (écriture en flux à `fd->pos`, qui sous-tend `SYS_WRITE`) ; `fat16_write_at(parent_cluster, name, pos, ...)` fait l'écriture positionnelle, en faisant grandir la chaîne de clusters au besoin, en recherchant l'entrée de répertoire à neuf à chaque appel, en écrivant données → FAT → entrée de répertoire dans cet ordre pour qu'un échec d'E/S ne puisse pas laisser une entrée annonçant plus que ce qui a été écrit.
- Shell : `cat [file]` (`user/cat.c` étendu pour afficher un fichier nommé, ou copier l'entrée standard sans argument), `cmd < file` / `cmd > file` (`run_redirected()`) : le fichier est ouvert par le shell et passé comme fd par le même `SYS_EXEC_PIPE` qu'utilise l'opérateur de tube (programmes externes uniquement, non combinable avec `|`, les commandes intégrées ne peuvent pas être redirigées).
- `user/lib/nullos.c/h` gagne des assistants de chaînes et de mémoire aux noms standard (`memcpy`/`memset`/`memmove`/`memcmp`/`strlen`/`strcmp`/`strncmp`, plus `nos_uitoa`) : nécessaires parce que GCC lui-même peut émettre des appels à `memcpy`/`memset`/`memmove` (copies de structures, reconnaissance d'idiomes de boucle) ; ceux de la famille `mem*` utilisent `rep movsb`/`rep stosb` pour que GCC ne puisse pas transformer l'implémentation en un appel à elle-même. Les copies de ces assistants propres à chaque programme ont été supprimées.
- `tools/Makefile` : `make run-reboot-test` (comme `make run` mais sans `-no-reboot`, pour que `reboot` redémarre réellement l'invité au lieu de ressembler à un arrêt) ; `make inject FILE=... [NAME=...]` copie un fichier sur `build/disk.img` via `mcopy` sans reconstruire l'ISO (côté hôte uniquement : `exec()` ne peut toujours pas charger depuis FAT16, c'est la Phase 19).
- `docs/TODO.md` : un fichier d'ébauches tenu à jour pour la documentation due mais pas encore écrite, à vider au peaufinage de chaque version (selon la nouvelle convention « Definition of Done » de CLAUDE.md).
- `user/selftest.c` : 6 tests de plus (18 au total) : accumulation de `SYS_WRITE` au-delà de 128 octets à travers une limite de cluster, la vérification PCI du 440FX, un vrai pipeline à deux processus (`fork()` + `SYS_EXEC_PIPE` cat), la justesse de `waitpid` avec 3 fils se terminant en même temps, et `mkdir`/`cd`/`pwd` sur 3 niveaux.

### Corrigé
- **`vmm_map_page()`/`vmm_map_user_page()` renvoyaient `void`, avalant en silence une adresse hors limites ou une réserve de tables de pages épuisée.** Elles renvoient maintenant `int` (0 en cas de succès, `VMM_ERR_RANGE`/`VMM_ERR_NOMEM`) ; chaque appelant (`heap_expand()`, la boucle de pile utilisateur d'`exec()`, `elf_load()`, `process_fork()`) vérifie le résultat, et les trois sites d'appel de `vmm_map_user_page` libèrent maintenant la page physique déjà allouée au lieu de la laisser fuir en cas d'échec.
- `vmm_map_user_page()` rejette maintenant `virt < 0x800000` : les 8 premiers Mo sont la correspondance identité du noyau partagée par le répertoire de pages de chaque processus, un mappage utilisateur à cet endroit l'aurait donc modifiée pour tous les processus.
- **La formule du nombre de pages de `pmm_init(mem_upper)`, `(1024 + mem_upper) * 1024 / PAGE_SIZE`, débordait `uint32_t` pour un grand `mem_upper` et bouclait vers un tout petit nombre de pages.** Remplacée par `256 + mem_upper / 4` ; la libération de la mémoire au-dessus de 1 Mo est maintenant sautée avec un avertissement si `total_pages <= 256`.
- `alloc_pid()` utilisait un `cli`/`sti` nu, qui réactivait les interruptions trop tôt quand il était appelé depuis la propre section `cli` de `process_fork()` ; passé à `irq_save()`/`irq_restore()` (sauvegarde et restaure EFLAGS).
- `process_spawn_user()` réserve maintenant son emplacement dans la table des processus de façon atomique (`cli`/sauvegarde d'EFLAGS, choix de l'emplacement, marquage `PROCESS_BLOCKED`, attribution du pid) de la même façon que `process_fork()` le faisait déjà, ce qui ferme la situation de concurrence documentée auparavant entre deux créations simultanées et l'ordonnanceur exécutant un emplacement dont `esp`/`cr3` n'étaient pas encore construits.
- `fat16_init()` rejette maintenant un BPB avec `sectors_per_cluster == 0` avant de l'utiliser comme diviseur.
- `fat16_write_file()` refuse une entrée de répertoire et ne relit plus le secteur de l'entrée que `dir_lookup()` vient de laisser dans `dir_buf`.
- `sys_read()` ne renvoie plus l'écho d'un retour arrière sur une ligne vide, ce qui effaçait l'invite `> ` du shell lui-même.
- `SYS_READ_RAW` empaquette maintenant un bit Shift (bit 9) à côté de celui de Ctrl (bit 8), puisque le noyau consomme lui-même les codes de balayage d'enfoncement et de relâchement de Shift avant que `user/edit.c` ne les voie ; `edit.c` gagne sa propre table `sc_map_shift[]`.
- `sys_exec_pipe()` efface la variable globale `exec_arg`, puisqu'il ne porte pas d'argument propre : sans cela, un `arg` resté d'un `exec()` simple antérieur pouvait atteindre le `SYS_GETARG` du nouveau processus (par exemple un `cat` en tube voyant un nom de fichier périmé au lieu de simplement lire son entrée redirigée).

### Supprimé
- Le chemin mort de création de tâche noyau, `process_spawn()`/`scheduler_spawn()` et `scheduler_task_bootstrap()` (inutilisé depuis que les vrais processus utilisateur l'ont remplacé), a été supprimé.
- `tools/run_qemu.sh`, l'ancien script autonome qui démarrait l'ISO sans attacher le disque, a été supprimé au profit de `cd tools && make run` ; les prochaines étapes affichées par `tools/setup_env.sh` mises à jour en conséquence.
- `-no-reboot` a été retiré des `QEMU_FLAGS` de base (gardé seulement dans le nouveau `QEMU_FLAGS_RUN` utilisé par `run`/`debug`) pour que `run-reboot-test` puisse l'omettre.

### Modifié
- `docs/setup.md`/`docs/kernel.md`/`docs/pipes.md`/`docs/filesystem.md`/`docs/scheduler.md`/`docs/syscalls.md`/`docs/shell.md`/`docs/testing.md`/`docs/pci.md`/`docs/memory.md` tous mis à jour pour ce qui précède ; `PROGRESS.md` réorganisé et condensé selon sa propre règle d'entretien au-delà de 200-300 lignes (le détail des phases closes réduit à une ligne chacune, avec renvoi à CHANGELOG.md/README.md).

<!-- entry-sha256: 51454f500582513a -->
## [0.16.0] - Phase 16: tubes et vrai waitpid

### Ajouté
- **Tubes entre processus** (`kernel/pipe.c/h`) : une réserve statique fixe, `pipe_table[PIPE_MAX]` (`PIPE_MAX=8`, `PIPE_BUF_SIZE=512` octets chacun), jamais obtenue par `kmalloc()`, suivant le même style de tableau fixe que `process_table`/`g_gate_waiters`, et évitant délibérément une seconde allocation du tas non récupérée en plus de la fuite connue de `process_exit()`. Un seul lecteur et un seul écrivain par tube, à l'image du précédent `g_irq_waiter` d'`ata.c`.
- `vfs_fd_t` gagne deux étiquettes de backend, `VFS_PIPE_READ`/`VFS_PIPE_WRITE`, et un nouveau `vfs_dup()` qui augmente le compteur de références d'un tube lors d'une duplication (`fork()`, `SYS_EXEC_PIPE`), nécessaire parce qu'une copie brute de structure sans lui laisserait le `close()` d'un détenteur faire tomber le compteur du tube sous le nombre de copies réellement encore ouvertes.
- Lecture et écriture bloquantes sur les tubes, en réutilisant `PROCESS_BLOCKED`/`scheduler_block_current()` : une écriture sur un tampon plein bloque sur `pipe->write_waiter`, une lecture sur un tampon vide bloque sur `pipe->read_waiter` (sauf si `write_refs == 0`, auquel cas elle renvoie EOF immédiatement) ; chaque côté réveille l'autre sous `cli`/`sti` quand il libère de la place ou produit des données. La sortie de l'écrivain propage EOF à un lecteur bloqué ; la sortie du lecteur propage une erreur de tube cassé (-1) à un écrivain bloqué.
- `SYS_PIPE (28)` / `nos_pipe(fds)` : crée un tube, renvoie un fd de lecture et un fd d'écriture utilisables avec `SYS_READ`/`SYS_WRITE` comme tout autre fd.
- `SYS_EXEC_PIPE (29)` / `nos_exec_pipe(name, stdin_fd, stdout_fd)` : lance un étage de pipeline sans `fork()`+`dup2()`+`exec()` (qui ne s'applique pas ici : l'`exec()` de NullOS crée un processus tout neuf au lieu de remplacer l'image de l'appelant, la même raison pour laquelle le bogue `cwd_cluster` de la Phase 15 existait). `process_spawn_user()` gagne un paramètre `start_blocked`, transmis à travers `scheduler_spawn_user()`/`exec()` de la même façon que `cwd_cluster` l'a été en Phase 15 : le nouveau processus reste `PROCESS_BLOCKED` jusqu'à ce que `sys_exec_pipe()` remplisse sa `fd_table` avec les extrémités redirigées et positionne `stdin_redirect`/`stdout_redirect` (nouveaux champs de `process_t`, par défaut `-1`), puis appelle le nouveau `process_make_ready()` pour le passer à `PROCESS_READY`.
- `sys_read()`/`sys_write()` résolvent de façon transparente les fd 0/1/2 à travers `stdin_redirect`/`stdout_redirect` quand ils sont positionnés, de sorte qu'un programme (par exemple `user/cat.c`, un puits de tube minimal qui lit l'entrée standard et écrit la sortie standard) n'a besoin d'aucune connaissance des tubes.
- Shell : `cmd1 | cmd2` (`run_pipeline()` dans `user/shell.c`) : les deux côtés doivent être de vrais programmes du ramfs, pas des commandes intégrées (les commandes intégrées écrivent directement sur le VGA, jamais par le fd 1). Le shell ferme ses propres copies des fd de lecture et d'écriture du tube après avoir lancé les deux étages (l'omettre laisserait le compteur de l'extrémité d'écriture au-dessus de 0 même après la sortie du vrai écrivain, ce qui bloquerait le lecteur pour toujours) et appelle `nos_wait()` sur les deux pids.
- Vrai `waitpid` bloquant : `process_t.waiting_for_pid` positionné juste avant de bloquer et effacé juste après le réveil (à l'intérieur d'une seule section `cli`/`sti`, la même discipline qu'`ata_wait_irq()`) ; `process_exit()` cherche tout processus `PROCESS_BLOCKED` dont `waiting_for_pid` correspond et ne réveille que ceux-là. L'interface de `SYS_WAIT` (déjà un pid précis, pas « n'importe quel fils ») est inchangée ; seule l'ancienne implémentation par scrutation toutes les 100 ms (`scheduler_sleep_current(10)`) est remplacée.
- `docs/pipes.md` : nouveau fichier avec la conception complète des tubes (stockage, protocole de blocage, comptage de références et EOF, `SYS_EXEC_PIPE`, test manuel).
- `user/cat.c` : puits de tube minimal, ajouté précisément pour avoir une vraie seconde extrémité contre laquelle tester `forktest | cat` (les commandes intégrées existantes comme `ps`/`echo` contournent entièrement le fd 1).

### Corrigé
- **`kernel/keyboard.c` ne gérait pas du tout Shift** : découvert parce que cela empêchait de taper `cmd1 | cmd2` dans le shell (`Shift+\` ne produisait jamais `|`, `Shift+5` ne produisait jamais `%`). Il n'y avait pas de table de codes de balayage avec Shift ni de suivi de l'enfoncement et du relâchement de Shift (seul `ctrl_pressed` existait) ; chaque caractère venait de la seule table `scancode_map` sans Shift. Corrigé en suivant Shift (`0x2A`/`0x36` à l'enfoncement, `0xAA`/`0xB6` au relâchement) et en ajoutant une seconde table `scancode_map_shift` aux index correspondants. Le chemin de codes de balayage bruts qu'utilise la propre table `sc_map` de `user/edit.c` a exactement la même lacune et a été délibérément laissé non corrigé (hors périmètre, voir ci-dessous).
- Le nettoyage des fd de `sys_exit()` mettait directement à zéro `fd_table[slot][j].used`, en contournant `vfs_close()` : sans conséquence pour le ramfs/FAT16 (aucun effet au-delà de ce drapeau), mais pour les tubes c'était le seul endroit où les références d'un processus sur les extrémités de tube étaient libérées à la sortie. `sys_exit()` appelle maintenant `vfs_close()` pour chaque fd utilisé.

### Modifié
- La copie brute existante de `fd_table` dans `SYS_FORK` est maintenant suivie de `vfs_dup()` sur chaque entrée dupliquée, de sorte que la référence d'un fils forké sur une extrémité de tube est correctement comptée (sans effet pour les entrées ramfs/FAT16).
- `process_fork()` copie aussi les nouveaux champs `stdin_redirect`/`stdout_redirect` du parent au fils.

### Supprimé / limites connues
- La saisie par codes de balayage bruts de `user/edit.c` ne prend toujours pas en charge Shift (taper une majuscule ou un symbole avec Shift dans l'éditeur n'est pas touché par le correctif clavier de cette phase) : suivi comme dette technique connue, qui demande son propre correctif dans le chemin brut de `keyboard.c` et dans la table `sc_map` d'`edit.c`.
- `SYS_EXEC_PIPE` n'a pas de paramètre `arg` : les 3 registres d'appel système sont consacrés à `name`+`stdin_fd`+`stdout_fd`, une commande en tube ne peut donc pas prendre un argument de nom de fichier à la `SYS_EXEC` dans cette première version.

<!-- entry-sha256: 87a2359938f551e9 -->
## [0.15.1] - libnos: bibliothèque partagée d'enveloppes d'appels système côté utilisateur

### Ajouté
- `user/lib/nullos.c/h` (« libnos ») : une fine enveloppe `nos_*` par appel système (`nos_write`, `nos_open`, `nos_fork`, `nos_mkdir`, etc.), qui fait `int $0x80` avec le numéro `SYS_*` correspondant inclus directement depuis `kernel/syscall.h` et renvoie ce que le noyau a mis dans `eax` : aucune logique ajoutée, aucune nouvelle tentative. Remplace six copies indépendantes, écrites à la main, des mêmes enveloppes, auparavant dupliquées dans `shell.c`, `edit.c`, `forktest.c`, `selftest.c`, `init.c`, `spintest.c`.
- `user/Makefile` : `lib/nullos.c` est compilé une fois en `$(BUILD)/lib/nullos.o`, que la ligne d'édition de liens de chaque programme inclut maintenant à côté de son propre fichier `.c`.
- `docs/kernel.md` : nouvelle section « User-space syscall library (libnos) » qui documente la conception et les étapes pour ajouter une enveloppe pour un nouvel appel système (une fonction dans `nullos.c`/`nullos.h`, aucun changement aux programmes qui n'en ont pas besoin).

### Modifié
- `nos_write`/`nos_read` prennent un argument `fd` explicite. Les enveloppes qu'elles remplacent avaient `fd` codé en dur (`1` pour l'écriture, `0` pour la lecture) dans certains programmes alors que les vrais appels système `SYS_WRITE`/`SYS_READ` prenaient toujours `(fd, buf, len)` ; `edit.c` et `selftest.c` avaient déjà convergé indépendamment vers la forme explicite, on standardise donc sur celle-là.
- `nos_exec(name, arg)` remplace l'ancienne séparation `sys_exec(name)` / `sys_exec_arg(name, arg)` de `shell.c` par la vraie signature à 2 arguments de l'appel système (`arg` peut être `NULL`).

### Corrigé
- L'ancien asm en ligne à un seul argument `sys_exec(name)` ne contraignait jamais `ecx`, si bien que le `sys_exec` du noyau lisait n'importe quelle saleté dans `ecx` comme pointeur d'argument. Sans conséquence en pratique (une adresse invalide faisait juste échouer `copy_user_str` en silence), mais corrigé par la forme unifiée à 2 arguments de `nos_exec` au lieu d'être conservé.

<!-- entry-sha256: 0cb1dea06eec0fd6 -->
## [0.15.0] - Phase 15: sous-répertoires FAT16

### Ajouté
- **Sous-répertoires FAT16** : `mkdir`/`cd`, et des `touch`/`edit`/`ls` qui comprennent les chemins (par exemple `edit docs/notes.txt`). Un sous-répertoire est une entrée ordinaire avec `ATTR_DIRECTORY` dont le `first_cluster` démarre une chaîne FAT normale (qui grandit comme les données d'un fichier) ; son premier secteur contient les entrées `.`/`..`. La racine reste l'ancienne région de taille fixe, sans chaîne et sans `.`/`..`.
- Cœur partagé de recherche, d'insertion et de parcours de chemin dans `kernel/fs/fat16.c`, qui remplace l'ancien balayage de la seule racine, pour que chaque chemin de code FAT16 passe par la même logique au lieu de la dupliquer : `dir_iter_t`/`dir_iter_next_sector()` (avance dans les secteurs d'un répertoire, racine ou chaîne), `dir_lookup()` (le seul endroit qui construit le nom de 11 octets et le compare), `dir_insert()` (le seul endroit qui trouve un emplacement libre ou supprimé et écrit une entrée, en étendant la chaîne d'un sous-répertoire via `fat16_alloc_cluster()` quand il est plein), `resolve_path()` (parcourt un chemin séparé par `"/"` via `dir_lookup()`, en s'arrêtant juste avant le dernier composant), `fat16_flush_fat()`, `fat16_free_chain()`. `fat16_find`, `fat16_create`, `fat16_mkdir`, `fat16_readdir`, `fat16_resolve_dir` sont maintenant de fines enveloppes de ce cœur.
- `process_t.cwd_cluster` (`kernel/process.h`) : le répertoire courant du processus (0 = racine). Copié du parent au fils dans `process_fork()`. `exec()` a gagné un paramètre `cwd_cluster` explicite (`kernel/exec.c/.h`), transmis à travers `scheduler_spawn_user()`/`process_spawn_user()`, pour que `run`/`edit` (qui créent un processus tout neuf, pas un fork de l'appelant) héritent aussi du cwd du processus qui les lance au lieu de toujours démarrer à la racine.
- `SYS_CHDIR (26)` / `chdir(path)` : change le `cwd_cluster` de l'appelant, seulement en cas de succès confirmé (`fat16_resolve_dir()` renvoyant 1) ; tout chemin d'échec le laisse intact.
- `SYS_MKDIR (27)` / `mkdir(path)` : crée un répertoire ; idempotent si un répertoire de ce nom existe, échoue si un fichier existe.
- La signature de `SYS_READDIR` a changé pour accepter un argument de chemin optionnel (NULL/vide = cwd de l'appelant) ; un chemin donné est résolu via `fat16_resolve_dir()` avant tout affichage, et un chemin impossible à résoudre est signalé sans se rabattre sur le cwd. La sortie de `ls` marque maintenant les répertoires avec `<DIR>` au lieu d'une taille en octets.
- `user/selftest.c` : quatre nouveaux tests (`mkdir`, aller-retour écriture/lecture d'un fichier dans un sous-répertoire, `fork()` héritant de `cwd_cluster`, les fichiers d'un sous-répertoire ne fuyant pas dans la racine), ce qui porte la suite à 11/11. Les noms des fichiers de test ont été délibérément renommés pour avoir des encodages FAT 8.3 distincts (`st_root.txt`/`st_sub.txt`/`st_mark.txt`) après qu'une version antérieure utilisant des noms `selftest_*.txt` est entrée en collision (voir Corrigé).
- `docs/setup.md` : liste des paquets à installer à la main sous Arch Linux, et une section Windows/macOS documentant le chemin `tools/docker_build.sh` (non testé sur les deux plateformes, signalé comme tel).

### Corrigé
- **`to_8_3()` perdait l'extension de tout nom de base de plus de 8 caractères** (par exemple `"selftest_tmp.txt"` → `"SELFTEST"` au lieu de `"SELFTEST.TXT"`) : la boucle du nom de base arrêtait de balayer à la limite de 8 caractères sans chercher plus loin un vrai `.`. Elle continue maintenant à balayer (sans écrire) au-delà de la limite jusqu'à trouver le `.` ou la fin de la chaîne. Cela avait déjà produit une vraie collision : `selftest_tmp.txt`/`selftest_sub.txt`/`selftest_fork_marker.txt` se réduisaient tous au même nom sur disque `SELFTESTTXT`, ce qui causait un faux échec de test dans la vérification d'isolation des sous-répertoires de `user/selftest.c` (corrigé en renommant les fichiers de test, pas en changeant davantage la règle de troncature : une limite inhérente au 8.3).
- `to_8_3(".")`/`to_8_3("..")` sont maintenant traités à part dès le début au lieu de passer par la séparation normale nom/extension, qui traitait le `.` initial comme le séparateur d'extension et produisait les mauvais octets pour les deux ; sans cela, `resolve_path()` ne pouvait jamais trouver les entrées `.`/`..` qu'écrit `fat16_mkdir`, ce qui cassait `cd .`/`cd ..` dans chaque sous-répertoire.
- **`g_irq_fired` (`kernel/drivers/ata.c`) est maintenant remis à zéro dès qu'une nouvelle commande ATA est émise** (`ata_read_sector`/`ata_write_sector`, pour `CMD_READ`/`CMD_WRITE`/`CMD_FLUSH`), et pas seulement quand une attente se termine. Trouvé via un bogue intermittent pendant les tests de cette phase : les ~65 lectures de `fat16_init()` au démarrage passent par le repli en scrutation (pas encore de processus courant) et ne consomment jamais `g_irq_fired`, si bien qu'une vraie IRQ de fin venant de l'une d'elles pouvait rester périmée jusqu'à ce qu'une attente ultérieure, réellement pilotée par IRQ, la prenne pour la fin de sa propre commande et revienne sans avoir réellement attendu.
- `run`/`edit` (`exec()`/`SYS_EXEC`) démarraient auparavant toujours le nouveau processus à la racine quel que soit le cwd de l'appelant, contrairement à `fork()` qui en héritait déjà ; trouvé pendant les tests manuels de cette phase.
- Un cluster de répertoire fraîchement alloué est maintenant explicitement mis à zéro secteur par secteur avant que `.`/`..` y soient écrits, pour que des données restantes d'un cluster réutilisé ne puissent pas être lues comme de vraies entrées au premier balayage.

### Modifié
- `fat16_find`/`fat16_create`/`fat16_mkdir`/`fat16_resolve_dir` prennent tous maintenant un paramètre explicite de cluster de répertoire (cwd) et résolvent les chemins relatifs par rapport à lui ; `vfs_open`/`vfs_create` (`kernel/fs/vfs.c`) transmettent le `cwd_cluster` de l'appelant. `vfs_fd_t` met en cache `parent_cluster` + le dernier composant du chemin à l'ouverture ou à la création plutôt que le chemin complet, pour qu'un `vfs_write()` ultérieur ne dépende pas du cwd du processus au moment de l'écriture (qui a pu changer via `cd` depuis l'ouverture du fichier).
- `fat16_write_file(parent_cluster, name, buf, len)` prend maintenant un cluster parent déjà résolu et un seul composant final de chemin au lieu d'un chemin complet.
- Politique de collision de noms : `fat16_create` échoue si un répertoire existe déjà sous ce nom ; `fat16_mkdir` échoue si un fichier existe déjà sous ce nom (les deux restent idempotents pour une entrée existante du même type).
- Les numéros de phase 15 et plus de ROADMAP.md décalés d'un : les sous-répertoires FAT16 étaient d'abord prévus comme « Phase 17 » mais sont arrivés avant les deux phases liées aux processus (tubes, fork en copie à l'écriture) qui les précédaient dans cette liste, et ont pris le prochain numéro de phase terminée disponible (15) ; ces deux-là sont renumérotées 16/17.

<!-- entry-sha256: 40385bf3e4721035 -->
## [0.14.2] - Correctifs d'audit de la documentation, LICENSE, convention de push, `make debug`

### Ajouté
- `LICENSE` : fichier de licence MIT (auparavant, le README disait juste « MIT » sans aucun fichier de licence réel dans le dépôt).
- `tools/Makefile` : nouvelle cible `make debug` utilisant `qemu-system-i386` (pas `qemu-system-x86_64`) avec `-s -S` pour GDB : le gdbstub du binaire QEMU x86_64 annonce toujours le jeu de registres 64 bits sur le fil quel que soit `-cpu`, ce que GDB rejette avec « g packet reply is too long » ; le binaire i386 annonce du i386 simple comme attendu. `make run` n'est pas touché et continue d'utiliser `qemu-system-x86_64`.
- `.gitignore` : artefacts d'éditeurs et d'IDE (`.vscode/`, `.idea/`, `*.swp`/`*.swo`, `*~`, `.DS_Store`, `Thumbs.db`).
- `CLAUDE.md` : nouvelle section « Regra de push » (un push vers la branche de travail exige au moins un fichier `.c`/`.h`/`.asm` modifié dans la tâche ; les changements de documentation seule ne déclenchent pas de push sauf s'ils corrigent rétroactivement une version déjà poussée) et un flux de CHANGELOG « `[Unreleased]` » affiné : le travail intermédiaire s'accumule sous `[Unreleased]` et `kernel/version.h` n'est augmenté que quand l'utilisateur demande explicitement de clore une version, ce qui remplace l'ancienne règle d'augmenter PATCH immédiatement à chaque petite tâche.

### Corrigé
- `docs/setup.md` : correction de plusieurs affirmations périmées ou inexactes trouvées en auditant contre les vrais scripts : le compilateur croisé doit être `i686-elf-gcc` (32 bits), pas `x86_64-elf-gcc` comme le suggérait l'ancien texte ; la section Docker décrit maintenant le vrai `tools/docker_build.sh` du projet au lieu d'une image générique `ghcr.io/osdev/osdev-env` ; les instructions crosstool-ng visent `i686-unknown-elf` au lieu de `x86_64-unknown-elf`.
- `docs/kernel.md` : la section « Using the ramfs » décrivait auparavant `tools/mkramfs` comme « to be implemented » et donnait des étapes de compilation manuelles ; corrigée pour refléter que `tools/make_ramfs.py` est entièrement implémenté et déjà intégré à `make`/`make all`, et remplacée par les vraies étapes pour ajouter un nouveau programme utilisateur au ramfs.
- `README.md` : la ligne de licence pointe maintenant vers le nouveau fichier `LICENSE` au lieu de seulement nommer « MIT ».

<!-- entry-sha256: d59bcdd63e1fa80c -->
## [0.14.1] - Réorganisation de la documentation + outil selftest

### Ajouté
- `user/selftest.c` : une suite de tests de régression automatisée (`run selftest` depuis le shell) qui couvre la création, l'écriture et la lecture de fichiers via `SYS_CREATE`/`SYS_WRITE_FILE`/`SYS_READ`, `fork()`+`SYS_WAIT`, et le nombre de périphériques de `SYS_PCI_LIST` : un relevé PASS/FAIL au lieu d'essayer à la main `touch`/`edit`/`ls`/`fork` après chaque changement du noyau.
- `docs/kernel.md`, `docs/memory.md`, `docs/scheduler.md`, `docs/syscalls.md`, `docs/filesystem.md`, `docs/security.md`, `docs/pci.md`, `docs/shell.md`, `docs/testing.md` : documentation technique par système, sortie de `README.md`, un fichier par sous-système.
- `kernel/drivers/pci.c`/`pci.h` : `pci_device_count()`, qui renvoie le compte du dernier `pci_scan_bus()` sans rebalayer, pour qu'un appelant puisse vérifier « quelque chose a été trouvé ? » sans analyser la sortie texte VGA.

### Modifié
- `README.md` restructuré en un index concis : courte présentation, bannière de version, un tableau des seules phases *terminées*, des liens vers `ROADMAP.md` (nouveau : la planification des phases futures y a été déplacée) et vers chaque `docs/<subject>.md`, les instructions de compilation, la licence. La section détaillée de planification des Phases 15-21, auparavant dans le README, est passée dans `ROADMAP.md` sans changement de contenu.
- `kernel/syscall.c` : `SYS_PCI_LIST` renvoie maintenant `pci_device_count()` au lieu de toujours `0`.
- `CLAUDE.md` : documente la nouvelle séparation README/ROADMAP/docs et le schéma de version `MAJOR.MINOR.PATCH` (MINOR réservé exclusivement au numéro d'une phase terminée ; PATCH pour le travail intermédiaire, comme une réorganisation de la documentation, des outils de test ou de petites fonctions additives, qui ne touche pas MINOR/`NULLOS_PHASE`).
- Cette release est elle-même un PATCH selon ce nouveau schéma (`0.14.0` → `0.14.1`) : pas de nouvelle phase, juste la séparation de la documentation et `selftest.c`/`pci_device_count()`.

<!-- entry-sha256: b7bb4d22c56fc748 -->
## [0.14.0] - Phase 14: renforcement de la sûreté mémoire du noyau

### Ajouté
- `PROGRESS.md` : nouveau fichier de mémoire de travail pour les sessions futures (état de la phase actuelle, décisions d'architecture non évidentes et dette technique connue), qui évite explicitement de dupliquer le contenu du README.
- `kernel/version.h` : source unique de vérité pour la chaîne de version (`NULLOS_VERSION`/`NULLOS_PHASE`/`NULLOS_PHASE_DESC`, composées en `NULLOS_BANNER`/`NULLOS_SHORT_BANNER`) ; la bannière de démarrage de `kernel/main.c`, le `fetch`/`uname` de `user/shell.c` (inclus directement puisque ce sont des macros en texte brut sans types du noyau) et `tools/grub.cfg` (généré à la compilation depuis un nouveau `tools/grub.cfg.in`) la lisent tous au lieu de coder chacun la chaîne de version en dur.
- `kernel/syscall.c` : `user_ptr_valid()`/`copy_from_user()`/`copy_to_user()` confirment que toute la plage `[addr, addr+len)` est mappée **et** porte `VMM_USER` (via le nouveau `vmm_get_user_phys_from_dir()`, plus strict) avant de toucher un seul octet. `sys_write`, `sys_read`, `sys_write_file` et `sys_meminfo` sont recâblés pour passer par eux, ce qui ferme 4 bogues confirmés de lecture et d'écriture mémoire arbitraires ring 3 → ring 0, où un processus pouvait pointer un appel système vers la mémoire du noyau mappée à l'identique (tas, tables de pages) pour la lire ou la corrompre.
- `kernel/memory/vmm.c`/`vmm.h` : `vmm_get_user_phys_from_dir()`, comme le `vmm_get_phys_from_dir()` existant, mais exige aussi `VMM_USER` sur la PDE et la PTE, et pas seulement « présente » (le répertoire de pages de chaque processus clone les PDE0/PDE1 du noyau, cette région est donc toujours « présente » partout mais jamais `VMM_USER`).
- `kernel/memory/heap.c` : `kmalloc()` rejette maintenant d'emblée toute `size > HEAP_MAX - HEAP_START`, avant l'arithmétique « aligner sur 4 octets » (`size + 3`) qui pouvait sinon déborder en silence pour une taille proche de `UINT32_MAX` et rendre un bloc bien plus petit que demandé.

### Corrigé
- `kernel/syscall.c` : `user_kptr()` (l'assistant de résolution d'octets derrière la copie des noms de fichiers et arguments de `sys_open`/`sys_create`/`sys_exec`/`sys_getarg`) résout maintenant via `vmm_get_user_phys_from_dir()` au lieu du `vmm_get_phys_from_dir()` plus laxiste, ce qui ferme la même fuite de mémoire du noyau dans ces quatre appels système sans aucun changement à leurs sites d'appel.
- `sys_open` : suppression d'une sortie de débogage oubliée.

<!-- entry-sha256: 8f9734d753e2e6cd -->
## [0.13.0] - Phase 13: fork()

### Ajouté
- `process_fork()` (`kernel/process.c`) : duplication complète (pas en copie à l'écriture) de l'espace d'adressage : un répertoire de pages neuf, une page physique neuve pour chaque page réellement mappée dans le parent (code/données/pile), et une entrée de table des fd dupliquée pour chaque fichier ouvert. Réclame atomiquement un emplacement libre de la table des processus sous `cli`/`sti` (pid attribué et état mis à `PROCESS_BLOCKED` en une seule étape ininterruptible), pour que deux `fork()` simultanés ne puissent pas se heurter sur le même emplacement.
- Reprise du fils via une pile noyau fabriquée : la trame de 13 mots capturée à l'entrée de l'appel système du parent (8 registres `pusha` + la trame de trap ring3→ring0 du processeur) est copiée sur la pile du fils avec `eax` forcé à 0, avec l'adresse de retour pointée sur une nouvelle étiquette `isr128_resume` dans `isr.asm` (juste avant le `popa`/`iret` existant) au lieu de la fonction d'amorçage normale. Le premier basculement de l'ordonnanceur vers le fils arrive sur `isr128_resume`, et reprend en ring 3 à l'instruction qui suit l'appel `fork()` du parent avec `eax=0`.
- `g_syscall_frame` (`kernel/syscall.c`) : positionné par `isr128` juste après `pusha` ; `sys_fork()` le copie dans un tampon local comme toute première action (avant tout ce qui est préemptible) pour que l'entrée d'appel système d'un autre processus ne puisse pas l'écraser en pleine copie.
- `SYS_FORK` (25) : `fork() → child pid (parent) / 0 (child) / -1`. Après la réussite de `process_fork()`, duplique `fd_table[parent_slot]` dans `fd_table[child_slot]` (une copie superficielle : chaque fd suit ensuite sa propre position de lecture et d'écriture indépendamment, pas la sémantique POSIX de décalage partagé).
- `user/forktest.c` : appelle `fork()` et affiche s'il est le parent ou le fils.
- `CLAUDE.md` : nouvelle section « Documentação » qui exige que le README soit mis à jour dans la même tâche chaque fois qu'une phase ou une fonctionnalité est terminée et que les tests sont confirmés.

Limites connues, explicitement hors périmètre et documentées dans les commentaires du code : `process_spawn()`/`process_spawn_user()` réclament toujours un emplacement libre sans protection `cli`/`sti` ; `process_exit()` ne libère jamais le `cr3` d'un processus ni ses pages mappées (fils forkés compris) ; la copie de pages suppose que les pages physiques tombent dans les 8 premiers Mo mappés à l'identique, la même hypothèse que fait déjà `elf_load()`.

<!-- entry-sha256: 20d49e23196a0522 -->
## [0.12.0] - Phase 12: ATA piloté par IRQ

### Modifié
- `kernel/drivers/ata.c` : `ata_read_sector`/`ata_write_sector` attendent maintenant la fin de la commande via IRQ14/15 au lieu d'une attente active par scrutation, chaque fois qu'ils sont appelés depuis un processus ordonnancé ; le chemin de scrutation d'origine est gardé comme repli quand il n'y a pas de processus courant (début du démarrage, par exemple `fat16_init()` lisant le BPB avant que l'ordonnanceur exécute quoi que ce soit). `probe()` et le chemin de réinitialisation et de détection sont inchangés : ils ne tournent qu'une fois au démarrage.
- `kernel/isr.asm`/`idt.c` : nouveaux stubs `irq14`/`irq15` (vecteurs 46/47) suivant le schéma existant d'IRQ0/IRQ1 ; `ata_init()` enregistre le gestionnaire et démasque la ligne du canal détecté, plus la ligne de cascade IRQ2 du PIC maître (nécessaire pour qu'une IRQ du PIC esclave atteigne le processeur).
- `ata_irq_handler()` : volontairement minimal : il acquitte l'IRQ du disque (lire Status libère la ligne) et remet un processus en attente à `PROCESS_READY` ; il ne touche jamais à l'ordonnanceur et ne fait jamais de changement de contexte lui-même.
- `ata_wait_irq()` : vérifie un drapeau « IRQ déjà levée ? » et, s'il n'est pas positionné, marque le processus `PROCESS_BLOCKED` et appelle le nouveau `scheduler_block_current()` ; la vérification et la transition d'état ont lieu dans la même section `cli`/`sti`, si bien qu'une IRQ levée avant que le blocage soit complet n'est jamais perdue.
- Nouvelle porte d'exclusion (`ata_gate_acquire`/`ata_gate_release`) qui sérialise l'accès des processus au contrôleur ATA, puisqu'un processus ne garde plus le processeur pendant toute une opération disque ; un second processus qui attend la porte se bloque aussi réellement (sans attente active) et revérifie l'état de la porte après son réveil.

### Ajouté
- `PROCESS_BLOCKED` (`kernel/process.h`) : un nouvel état de processus distinct de `PROCESS_SLEEPING`, pour que le réveil basé sur les tics du minuteur (`process_wake_sleepers`) ne touche jamais un processus qui attend un événement externe comme une IRQ disque.
- `scheduler_block_current()` (`kernel/scheduler.c`) : un frère de `scheduler_yield()` qui quitte le processeur sans forcer l'état du processus à revenir à `READY` ; cette transition est la responsabilité de l'appelant (ou de celui à qui appartient l'attente). Le gestionnaire d'IRQ comme la porte revérifient qu'un processus en attente est toujours `PROCESS_BLOCKED` avant de le réveiller, pour qu'un processus tué pendant son attente ne puisse pas ressusciter un emplacement de la table des processus peut-être réutilisé.

<!-- entry-sha256: 56f108c3679e0540 -->
## [0.11.0] - Phase 11: énumération du bus PCI

### Ajouté
- `kernel/drivers/pci.c`/`pci.h` : accès à l'espace de configuration PCI via l'ancien Configuration Mechanism #1 (`outl`/`inl` 32 bits sur `CONFIG_ADDRESS`/`0xCF8` et `CONFIG_DATA`/`0xCFC`) ; `pci_config_read32/16/8` lisent toujours le double mot contenant la valeur puis décalent et masquent pour les largeurs plus étroites.
- `pci_scan_bus()` : parcourt bus 0-255 × périphérique 0-31 × fonction 0-7 (identifiant de fabricant `0xFFFF` = emplacement vide ; ne sonde les fonctions 1-7 que quand le type d'en-tête de la fonction 0 se déclare multifonction via le bit `0x80`), en stockant identifiants fabricant et périphérique, classe/sous-classe/prog IF, type d'en-tête et les 6 BAR bruts pour jusqu'à 64 périphériques dans une table statique.
- `pci_print_list()` : affiche cette table sur le VGA sous la forme `bus:device.function  vendor=XXXX device=XXXX class=XX/XX progif=XX htype=XX`, plus une ligne `bars:` pour les périphériques avec au moins un BAR non nul.
- `SYS_PCI_LIST` (24) : réaffiche la table capturée au démarrage sans rebalayer ; `user/shell.c` gagne la commande `lspci`.
- `kmain` appelle `pci_scan_bus()` + `pci_print_list()` juste après l'initialisation de FAT16 (`[PCI]` dans le journal de démarrage) : une découverte matérielle indépendante, hors du chemin critique du montage du disque.

<!-- entry-sha256: 2b8d8c4dfb89533d -->
## [0.10.1] - Phase 10: traduction en anglais

Passe de traduction du texte et des commentaires uniquement, sans changement fonctionnel. Chaque fichier source du noyau, de l'espace utilisateur et des outils avec des commentaires, des messages de démarrage, d'erreur et d'aide et des identifiants en portugais les a vus traduits en anglais (`boot/boot.asm`, `docs/setup.md`, tout `kernel/drivers/`, `kernel/fs/`, `kernel/memory/`, `kernel/{gdt,idt,isr,keyboard,main,pic,process,ramfs,scheduler,syscall,timer,usermode}.*`, `tools/{Makefile,grub.cfg,make_disk.sh,make_ramfs.py,setup_env.sh}`, `user/{edit,init,shell,spintest}.c`), soit 46 fichiers touchés. `README.md` a été réécrit entièrement en anglais (auparavant un mélange de portugais et d'anglais).

### Modifié
- `CLAUDE.md` : considérablement développé : nouvelle section « Debug e instrumentação temporária » (affichages de débogage uniquement sur le série, ne jamais dupliquer un appel `serial_putchar` en miroir, retirer l'instrumentation temporaire après l'enquête, toujours reproduire avec un état de disque propre) et section « Convenções técnicas » (C99 strict, pas de libc, pas d'allocation hors de `kmalloc`/`kfree`, prudence avec les tableaux de taille fixe des entrées de répertoire FAT16 et les comportements indéfinis, attention à la logique de recherche et comparaison dupliquée entre `fat16_find` et `fat16_write_file`, distinguer « l'opération d'E/S principale a échoué » de « le vidage ou la confirmation a échoué » dans les fonctions disque de bas niveau). Ajoute une nouvelle règle **« Idioma do código »** : à partir de cette version, tout nouveau code (commentaires, messages de démarrage, chaînes d'erreur, texte d'aide, identifiants) doit être écrit en anglais, et toucher un fichier existant est l'occasion de traduire le texte portugais voisin encore dans le périmètre ; les demandes du chat restent en portugais, seuls le code et la sortie du système passent désormais en anglais.

<!-- entry-sha256: 0ca34a204a15062d -->
## [0.10.0] - Phase 10: disque persistant (ATA PIO + FAT16)

### Ajouté
- `kernel/drivers/ata.c`/`ata.h` : pilote ATA PIO par scrutation uniquement (pas d'IRQ ni de DMA). `ata_init()` sonde les quatre disques possibles (primaire/secondaire × maître/esclave) avec `IDENTIFY` (`0xEC`) et rejette les périphériques ATAPI d'après leur signature `LBA_MID=0x14`/`LBA_HI=0xEB` ; `ata_read_sector`/`ata_write_sector` font des `READ SECTORS`(`0x20`)/`WRITE SECTORS`(`0x30`)+`CACHE FLUSH`(`0xE7`) en LBA28, en scrutant les bits de statut `BSY`/`DRQ` (`wait_not_busy`/`wait_drq`) au lieu d'utiliser un délai fixe.
- `kernel/fs/fat16.c`/`fat16.h` : système de fichiers FAT16 au-dessus du pilote ATA. Lit le BPB depuis le secteur 0, met toute la table FAT en cache dans le tas du noyau ; `fat16_find`/`fat16_readdir` balaient le répertoire racine (noms 8.3 via `to_8_3`) ; `fat16_read_at` suit la chaîne de clusters depuis un décalage en octets arbitraire ; `fat16_write_file` libère l'ancienne chaîne de clusters du fichier, en alloue une neuve (`fat16_alloc_cluster`), écrit les données et réécrit la FAT à jour sur le disque (`fat16_flush_fat`) ; `fat16_create` trouve une entrée libre ou supprimée du répertoire racine et écrit une entrée vide (idempotent : réussit en silence si le fichier existe déjà).
- `kernel/fs/vfs.c`/`vfs.h` : répartiteur unique qu'utilisent les appels système de fichiers : `vfs_open` essaie d'abord le ramfs (en lecture seule), puis FAT16 ; `vfs_create` essaie d'abord `vfs_open` et ne crée une entrée FAT16 que si rien n'a été trouvé ; `vfs_write` refuse d'écrire dans un fd adossé au ramfs.
- Onze nouveaux appels système : `SYS_READ_RAW` (13, lecture bloquante de codes de balayage bruts sans écho, `scancode | (ctrl<<8)`), `SYS_GOTOXY` (14), `SYS_CLEAR` (15), `SYS_GETARG` (16, lit la chaîne d'argument passée par le `SYS_EXEC` étendu), `SYS_KBD_FLUSH` (17), `SYS_SETCOLOR` (18), `SYS_SET_RAW_MODE` (19, désactive l'écho de `SYS_READ`), `SYS_WAIT` (20, bloque jusqu'à la sortie d'un PID), `SYS_READDIR` (21, liste les entrées du ramfs et de FAT16 via le VGA), `SYS_WRITE_FILE` (22, écrit dans un fd adossé à FAT16), `SYS_CREATE` (23, ouvre ou crée sur FAT16).
- `kernel/keyboard.c`/`.h` : un second tampon circulaire parallèle de codes de balayage bruts (`kb_raw_buf`) à côté de celui des caractères traduits, plus `keyboard_raw_nowait()` et `keyboard_flush()` (qui vide les deux tampons) derrière `SYS_READ_RAW`/`SYS_KBD_FLUSH`.
- `user/edit.c` : un éditeur de texte plein écran : il charge un fichier dans un tampon en mémoire (`load_file`, en le créant via `SYS_CREATE` s'il n'existe pas et en gardant le fd ouvert), affiche avec `SYS_GOTOXY`/`SYS_SETCOLOR`/`SYS_CLEAR`, lit les frappes brutes via `SYS_READ_RAW` avec `SYS_SET_RAW_MODE` activé, et enregistre tout le tampon avec `SYS_WRITE_FILE` sur Ctrl+S (la ligne d'état affiche « salvo » ou « salvo (sem disco) » s'il n'y a pas de disque) ; Ctrl+Q ferme le fd et quitte.
- `user/shell.c` : nouvelles commandes `touch <name>` (crée un fichier vide via `SYS_CREATE`+`SYS_CLOSE`) et `ls` (liste séparément les entrées du ramfs et de FAT16 via `SYS_READDIR`) ; `run` passe maintenant aussi une chaîne d'argument par le `SYS_EXEC`/`SYS_GETARG` étendu.
- `tools/make_disk.sh`, `tools/Makefile` (cible `disk`) : génère un `build/disk.img` FAT16 de 32 Mo via `mkfs.vfat` seulement s'il n'existe pas déjà, pour que les données sur disque persistent d'une compilation à l'autre ; `make run` l'attache avec `-drive file=build/disk.img,format=raw,if=ide`.
- `tools/readme.txt` : fichier modèle copié sur l'image disque FAT16 générée.

### Modifié
- `kmain` appelle maintenant `ata_init()` et `fat16_init()` juste après le démarrage de l'ordonnanceur ; si aucun disque n'est présent ou s'il n'est pas un FAT16 valide, le démarrage continue normalement et les opérations de fichiers sur le disque renvoient simplement -1 au lieu de planter.
- `SYS_WRITE` (fd 1/2) n'écrit toujours que sur le VGA ; les écritures de fichiers passent par le nouveau `SYS_WRITE_FILE` dédié, qui passe par `vfs_write`/`fat16_write_file` ; le ramfs reste en lecture seule.

<!-- entry-sha256: a8abbb10570bf610 -->
## [0.9.0] - Phase 9: `SYS_OPEN`/`SYS_CLOSE`/`SYS_READ` pour les fichiers du ramfs

### Ajouté
- `SYS_OPEN` (11) : `open(name) → fd (≥3) or -1`. Copie le nom depuis l'espace utilisateur (même technique `user_kptr` que `SYS_EXEC`), le cherche avec `ramfs_find` et alloue le premier emplacement libre d'une nouvelle table de descripteurs de fichiers par processus.
- `SYS_CLOSE` (12) : `close(fd) → 0 or -1`, libère l'emplacement du fd.
- `kernel/syscall.c` : une table globale `fd_table[PROCESS_MAX][FD_PER_PROC]` (8 descripteurs par processus, fd 0-2 réservés à stdin/stdout/stderr, les fd de fichiers commencent à 3) qui suit `{used, offset, size, pos}` pour chaque fichier ramfs ouvert, indexée par `proc_slot()` (l'index du processus dans la table des processus). `sys_exit()` met maintenant à zéro chaque emplacement de fd du processus qui se termine pour éviter les fuites d'emplacements.
- `kernel/ramfs.h` : expose `ramfs_base` (auparavant local au fichier `ramfs.c`) pour que `syscall.c` puisse lire les octets des fichiers directement dans l'image montée.

### Modifié
- `SYS_READ` est maintenant polymorphe : le fd 0 bloque toujours sur le clavier avec écho et retour arrière comme avant ; un fd ≥ 3 ouvert via `SYS_OPEN` lit jusqu'à `len` octets depuis `ramfs_base + offset + pos`, avance la position sans bloquer et renvoie 0 à la fin du fichier au lieu de bloquer.

<!-- entry-sha256: 091a7c6e79d9c804 -->
## [0.8.0] - Phase 8: `SYS_EXEC`, Ctrl+C, PID au premier plan

### Ajouté
- `SYS_EXEC` (10) : `exec(name) → pid or -1`. `sys_exec()` copie le nom du programme octet par octet depuis l'espace d'adressage virtuel du processus appelant via `vmm_get_phys_from_dir(cur->cr3, vaddr)` (le nouvel assistant `user_kptr()`), puis appelle l'`exec()` du noyau et renvoie le PID du nouveau processus.
- `kernel/keyboard.c` : suit l'enfoncement et le relâchement du Ctrl gauche (codes de balayage `0x1D`/`0x9D`) ; quand Ctrl est tenu et que `C` (`0x2E`) est enfoncé, injecte `0x03` dans le tampon circulaire au lieu d'un caractère normal.
- `kernel/syscall.c` : `sys_read()` revient immédiatement avec `buf[0] = 0x03` et affiche `^C\n` quand il voit cet octet, au lieu de le traiter comme une frappe ordinaire.
- `user/shell.c` : nouvelle commande `run <program>` (appelle `sys_exec`) ; le shell suit le PID créé dans `foreground_pid` et, en recevant Ctrl+C de `sys_read`, appelle `sys_kill(foreground_pid)` et l'efface. `foreground_pid` est remis à zéro dès qu'une commande différente est tapée.

<!-- entry-sha256: 6f08d285118bd613 -->
## [0.7.0] - Phase 7: `SYS_READ` + shell interactif en espace utilisateur

### Ajouté
- Cinq nouveaux appels système : `SYS_READ` (5, `read(fd, buf, len)`, qui lit dans le tampon circulaire du clavier), `SYS_UPTIME` (6, tics du PIT depuis le démarrage), `SYS_MEMINFO` (7, `meminfo(*pmm_pages, *heap_bytes, *nprocs)`), `SYS_PS` (8, affiche la table des processus sur le VGA), `SYS_KILL` (9, `kill(pid)`).
- `kernel/keyboard.c`/`.h` : `keyboard_getchar_nowait()`, une lecture non bloquante du tampon circulaire (renvoie -1 s'il est vide), qu'utilise la boucle de scrutation de `sys_read`.
- `kernel/syscall.c` : `sys_read(fd=0, buf, len)` scrute `keyboard_getchar_nowait()` avec `scheduler_sleep_current(1)` entre les essais (pour ne pas affamer les autres processus), affiche chaque caractère sur le VGA et gère le retour arrière en décrémentant l'index d'écriture sans le mettre en tampon.
- `kernel/memory/heap.c`/`.h` : `heap_free_bytes()`, qui additionne les tailles des blocs libres sans la sortie VGA de `heap_dump()`, pour `SYS_MEMINFO`.
- `user/shell.c` : le premier shell interactif. Il lit une ligne via `SYS_READ` et répartit vers `help`, `uname`, `fetch` (bannière ASCII avec OS/architecture/durée de fonctionnement/PMM libre/tas libre/nombre de processus en cours), `ps`, `mem`, `echo <text>`, `kill <pid>`, `clear`, `exit`. Ses propres `sh_strlen`/`sh_strcmp`/`sh_strncmp`/`sh_uitoa` écrits à la main (pas de libc).
- `tools/Makefile`, `user/Makefile` : compilent et empaquettent `shell.elf`.

### Modifié
- `kernel/keyboard.c` : le gestionnaire IRQ1 n'affiche plus les caractères directement sur le VGA (`vga_putchar(c)` retiré de `keyboard_callback`) ; l'écho est maintenant la responsabilité de `sys_read`, puisqu'un écho aveugle au niveau matériel ferait doublon avec un écho au niveau de l'appel système.
- `kernel/process.c` : `process_exit()` remet maintenant le processus à `PROCESS_UNUSED` (libérant son emplacement dans la table pour le réutiliser) au lieu de `PROCESS_ZOMBIE`, que l'ordonnanceur ne récupérait jamais.
- `kernel/main.c` : les tâches noyau de débogage en arrière-plan `heartbeat_task`/`heap_watch_task` de la Phase 3 sont supprimées, et `kmain` fait maintenant `exec()` de `shell` au lieu d'`init`/`spintest` : le shell possède seul le VGA et le clavier au démarrage.
- `user/init.c` : simplifié en `SYS_WRITE` + `SYS_EXIT` (il bouclait auparavant pour toujours en appelant `SYS_YIELD`).

<!-- entry-sha256: 526359e0cf1ca11a -->
## [0.6.0] - Phase 6: valeurs de retour des appels système + préemption par IRQ0

### Ajouté
- `kernel/timer.c` : le gestionnaire IRQ0 du PIT impose maintenant une tranche de préemption : après `scheduler_tick()`, si le processus en cours a gardé le processeur pendant `PREEMPT_TICKS` (10 tics = 100 ms à 100 Hz), il appelle `scheduler_yield()` à sa place, pour qu'un processus qui n'appelle jamais `yield`/`sleep` ne monopolise plus le processeur.
- `user/spintest.c` : un nouveau programme de test en espace utilisateur avec une boucle active serrée qui ne cède jamais (affiche « spintest: still spinning » toutes les 5 000 000 itérations), ajouté précisément pour exercer le nouveau chemin de préemption.
- `kmain` fait maintenant `exec()` d'`init` et de `spintest` quand un module ramfs est présent.
- `tools/Makefile`, `user/Makefile` : compilent et empaquettent `spintest.elf` dans l'image ramfs à côté d'`init.elf`.

### Corrigé
- `kernel/isr.asm` : `isr128` écrit maintenant la valeur de retour de l'appel système dans l'emplacement `eax` sauvegardé de la trame `pusha` avant `popa`, pour qu'un programme en ring 3 reçoive réellement le résultat de l'appel système dans `eax` après `int 0x80` ; cela avait été mis en place une fois en v0.4.0 puis annulé en v0.5.0.
- `user/init.c` : les blocs en ligne `int $0x80` de `sys_write`/`sys_yield` ont gagné des contraintes de sortie et d'entrée `"=a"`/`"0"` pour que GCC ne suppose pas que `eax` est inchangé après l'appel système (sans cela, `-O2` pouvait réutiliser une valeur d'`eax` périmée pour l'appel système suivant au lieu de recharger son numéro).

<!-- entry-sha256: 851c48f080720cc6 -->
## [0.5.0] - Phase 5: ramfs + chargeur ELF32 + `exec()`

### Ajouté
- `kernel/multiboot2.h` : analyseur minimal des informations Multiboot2 (`multiboot2_find_module()`) qui parcourt la liste de tags du MBI alignés sur 8 octets à la recherche d'un tag de type 3 (module), et renvoie les adresses physiques de début et de fin du module si GRUB en a chargé un.
- `kernel/ramfs.c`/`ramfs.h` : ramfs plat en lecture seule au-dessus d'un module GRUB : `ramfs_init(data, size)` lit un nombre d'entrées en `uint32_t` suivi d'un tableau de `ramfs_entry_t` (nom de 32 octets + décalage + taille), et `ramfs_find(name)` fait un balayage linéaire avec un `strcmp` écrit à la main (pas de libc).
- `kernel/elf.c`/`elf.h` : chargeur ELF32 minimal (`elf_load(cr3, elf_data, &entry_point)`). Valide le nombre magique ELF, la classe (32 bits), le boutisme (petit-boutiste), le type (`ET_EXEC`) et la machine (`EM_386`) ; parcourt les en-têtes de programme `PT_LOAD`, alloue et met à zéro une page physique par page couverte par `[vaddr, vaddr+memsz)`, les mappe dans le répertoire de pages du processus cible via `vmm_map_user_page` et copie `p_filesz` octets de données du fichier dans les pages mappées (en résolvant chaque destination via le nouveau `vmm_get_phys_from_dir()`, puisque le CR3 cible n'est pas encore actif).
- `kernel/exec.c`/`exec.h` : `exec(name)` relie la recherche dans le ramfs, le chargement ELF et la création de processus : il trouve le fichier dans le ramfs, crée un répertoire de pages neuf, y charge l'ELF, mappe une pile utilisateur de 8 Ko (`USER_STACK_PAGES` = 2) à `0x02000000` et le lance avec `scheduler_spawn_user`.
- `tools/make_ramfs.py` : construit l'image ramfs (en-tête `num_entries` + table d'entrées de taille fixe + données des fichiers concaténées) à partir d'arguments `name=path` en ligne de commande.
- `user/Makefile`, `user/link.ld`, `user/init.c` : le premier programme en espace utilisateur. Lié statiquement à `0x01000000` avec `-nostdlib`, il appelle `SYS_WRITE`/`SYS_YIELD` directement via des `int $0x80` en ligne et affiche `"init: hello from userland!\n"` dans une boucle de `sys_yield()`.
- `tools/Makefile` : la nouvelle cible `user` compile `user/init.c` via `user/Makefile` ; une règle `$(RAMFS_IMG)` lance `make_ramfs.py` sur l'`init.elf` compilé, et la règle de l'ISO copie maintenant `ramfs.img` à côté du noyau et l'enregistre avec `module2` dans `tools/grub.cfg` (pour l'entrée GRUB par défaut comme pour celle de débogage série).

### Modifié
- `kernel/main.c` : le bloc de test ring 3 embarqué des Phases 3b/4 (`user_blob`, `spawn_user_test`) et l'assistant inutilisé `test_heap()` sont supprimés ; `kmain` cherche maintenant un module GRUB et, s'il y en a un, appelle `ramfs_init()` dessus puis `exec("init")`. L'absence de module n'est pas fatale : le noyau le journalise et continue sans processus utilisateur.
- `kernel/isr.asm` : `isr128` n'écrit plus la valeur de retour de l'appel système dans l'emplacement `eax` sauvegardé avant `popa` ; un programme en ring 3 récupère maintenant son propre `eax` d'origine après `int 0x80`, pas le résultat de l'appel système. (La valeur de retour de `SYS_GETPID`, par exemple, n'est plus observable en espace utilisateur après ce changement ; aucun appelant n'en dépend actuellement.)

<!-- entry-sha256: 0ac8f8c29783e14b -->
## [0.4.0] - Phase 3b + Phase 4: changement de contexte, gestionnaires d'exceptions, mode utilisateur ring 3, appels système

La propre bannière de version du projet est restée à `v0.4.0` pendant les deux phases de cette entrée : la Phase 4 est sortie sans augmentation de version propre (le diff ci-dessous est combiné au lieu d'être découpé en une version intermédiaire inventée que le projet n'a jamais réellement utilisée).

### Ajouté
- `CLAUDE.md` : première version des règles de vérification du projet (ne jamais démarrer QEMU automatiquement, pas de longs sleeps, toujours indiquer la commande exacte que l'utilisateur doit lancer à la main).
- `kernel/tss.c`/`tss.h` : Task State Segment (`tss_entry_t`, la disposition complète à 26 champs du TSS x86) : `tss_init()` le met à zéro et règle `ss0`/`esp0` (la pile ring 0 que le processeur charge à une transition ring 3 → ring 0) plus les valeurs de segments ring 3 ; `tss_set_stack()` met à jour `ss0`/`esp0` par processus avant chaque changement de contexte ; une nouvelle entrée de la GDT (`GDT_TSS`, sélecteur `0x28`) est chargée avec `ltr` dans `gdt_init()`.
- `kernel/usermode.asm`/`usermode.h` : `jump_to_usermode(entry, user_esp)` construit la trame `iret` de 5 mots (`ss`, `esp`, `eflags` avec `IF` forcé, `cs`, `eip`) visant les sélecteurs ring 3 (`CS=0x1B`, `SS/DS/ES/FS/GS=0x23`) et exécute `iret` pour descendre en ring 3. Ne revient pas.
- `kernel/syscall.c`/`syscall.h` : répartiteur d'appels système (`syscall_handler(num, arg1, arg2, arg3)`) avec quatre appels système : `SYS_WRITE` (écrit seulement sur le VGA, pas encore de vraie table de fd), `SYS_EXIT` (se termine et cède, ne revient jamais), `SYS_YIELD`, `SYS_GETPID`. Les numéros d'appel système inconnus affichent un avertissement et renvoient `-1`.
- `kernel/idt.c`/`kernel/isr.asm` : IDT complète de 256 entrées (au lieu de 48), gestion des exceptions du processeur pour les vecteurs 0-31 via une paire de macros NASM `ISR_NOERRCODE`/`ISR_ERRCODE` qui génère `isr0`-`isr31`, un stub partagé `isr_exc_common` qui appelle le nouveau `exception_handler(int_no, err_code, eip)` en C, lequel affiche le nom de l'exception (une table de 32 noms), EIP, le code d'erreur et (pour `#PF`) `CR2` plus les drapeaux décodés du défaut de page (protection/write/user) avant de s'arrêter. La porte d'appel système (`isr128`, vecteur `0x80`) est installée avec DPL=3 pour que le ring 3 puisse l'invoquer directement via `int 0x80` ; elle copie `eax`/`ebx`/`ecx`/`edx` dans les arguments d'appel cdecl de `syscall_handler` et restaure les registres via `popa` avant `iret`.
- `kernel/serial.c`/`serial.h` : pilote COM1 (`0x3F8`) (`serial_init`, `serial_putchar`) qui reflète toute la sortie VGA sur le port série pour la capture avec `-serial stdio` ; `vga_putchar()` appelle maintenant aussi `serial_putchar()` pour chaque caractère (y compris le `\r` automatique sur `\n`).
- `kernel/memory/vmm.c`/`vmm.h` : `vmm_create_directory()` alloue un nouveau répertoire de pages (qui doit être dans les 8 premiers Mo), y clone les deux entrées de table de pages du noyau (correspondance identité de 0-8 Mo) et laisse le reste à zéro ; `vmm_map_user_page(pd_phys, virt, phys)` mappe une page avec les drapeaux utilisateur et inscriptible dans un répertoire quelconque (non actif) en le parcourant via son adresse physique mappée à l'identique ; `vmm_get_kernel_directory()`, `vmm_switch_directory()`.
- `kernel/process.c`/`process.h` : ajoute les champs `cr3`, `user_stack`, `user_esp` ; `process_spawn()` crée maintenant un répertoire de pages privé par processus (avec repli sur celui du noyau si la création échoue) ; le nouveau `process_spawn_user()` construit un processus dont le champ `arg` contient l'EIP d'entrée ring 3 et `user_esp` le pointeur de pile ring 3.
- `kernel/scheduler.c`/`scheduler.h` : `scheduler_spawn_user()` enveloppe `process_spawn_user` avec un trampoline `user_task_bootstrap` qui met à jour le TSS (`tss_set_stack`) et appelle `jump_to_usermode`. `scheduler_run_once()` appelle aussi maintenant `tss_set_stack()` avant de basculer vers un processus (noyau ou utilisateur), pour qu'un `int 0x80` ou une exception ultérieure revienne sur la bonne pile noyau.
- `kernel/context_switch.asm` : `context_switch()` a gagné un troisième argument, `new_cr3` : s'il est non nul, il est chargé dans `CR3` entre la sauvegarde de l'ancienne pile et le passage à la nouvelle, ce qui donne à chaque processus son propre espace d'adressage à travers un changement de contexte.
- `kernel/main.c` : ajoute un programme de test ring 3 embarqué (`user_blob`, du code machine x86 brut qui fait `SYS_WRITE`, `SYS_GETPID`, puis une boucle de `SYS_YIELD`) et `spawn_user_test()`, qui crée un répertoire de pages isolé, mappe les pages de code et de pile du bloc et le lance via `scheduler_spawn_user`.
- `tools/Makefile` : ajoute `kernel/{serial,syscall,tss}.c` et `kernel/usermode.asm` ; remplace `grub-mkrescue` par `grub2-mkrescue`.

Le chemin de retour d'`isr128` écrit aussi le résultat de `syscall_handler` dans l'emplacement `eax` de la trame `pusha` sauvegardée avant `popa`, de sorte que le ring 3 reçoit la valeur de retour de l'appel système dans `eax` après `int 0x80` (cela a été défait en v0.5.0, voir cette entrée).

<!-- entry-sha256: 6e16088de8d9fef6 -->
## [0.3.0] - Phase 3a: ordonnanceur coopératif

### Ajouté
- `kernel/process.c`/`process.h` : table de processus de taille fixe (`PROCESS_MAX` = 16), chacun avec sa propre pile noyau de 4 Ko (`process_stacks[PROCESS_MAX][PROCESS_STACK_SIZE]`). `process_spawn()` construit une trame de pile initiale via `build_initial_stack()` (empile le point d'entrée d'amorçage plus quatre emplacements sauvegardés par l'appelé mis à zéro, pour que les `pop` de `context_switch` tombent juste à la première exécution) et attribue un nom (`copy_name`, par défaut `"kernel-task"`), un PID strictement croissant et l'état `PROCESS_READY`. États : `UNUSED`/`READY`/`RUNNING`/`SLEEPING`/`ZOMBIE`. `process_sleep`/`process_wake_sleepers` (à base de tics), `process_exit` (marque `ZOMBIE`, pas encore de récupération), `process_dump()` pour un tableau PID/état/exécutions/ESP/nom.
- `kernel/scheduler.c`/`scheduler.h` : ordonnanceur coopératif en tourniquet au-dessus de `process.c`. `scheduler_spawn()` enveloppe `process_spawn` avec un trampoline `scheduler_task_bootstrap` qui appelle le point d'entrée de la tâche, puis `process_exit` et `scheduler_yield()` quand il revient. `scheduler_run_once()` balaie la table des processus à partir de l'index du dernier exécuté et bascule vers le premier `READY` trouvé ; `scheduler_yield()`/`scheduler_sleep_current(ticks)` permettent à une tâche en cours de céder volontairement le processeur. `scheduler_tick()` (appelé depuis l'IRQ du PIT) réveille les processus endormis dont l'échéance est passée.
- `kernel/context_switch.asm` : `context_switch(uint32_t *old_esp, uint32_t new_esp)` sauvegarde `ebp`/`ebx`/`esi`/`edi` sur la pile courante, stocke `esp` dans `*old_esp`, bascule `esp` sur `new_esp` et restaure les quatre registres avant de revenir (désormais sur la nouvelle pile).
- `kernel/timer.c` : le rappel IRQ0 du PIT appelle maintenant aussi `scheduler_tick(ticks)` à chaque tic.
- `kernel/main.c` : lance deux tâches noyau via `scheduler_spawn`, `heartbeat_task` (affiche un compteur de battements tous les 100 tics) et `heap_watch_task` (vide l'état du tas tous les 250 tics), et la boucle principale appelle maintenant `scheduler_run_once()` avant chaque `hlt` au lieu de simplement s'arrêter.
- `tools/docker_build.sh`, `tools/run_qemu.sh` : nouveaux scripts d'aide qui enveloppent l'image Docker de compilation croisée (`randomdude/gcc-cross-i686-elf`) et l'appel à QEMU, en remplacement des instructions manuelles de `tools/setup_env.sh`.
- `tools/Makefile` : compilateur croisé passé de `x86_64-elf-gcc`/`-ld` à `i686-elf-gcc`/`-ld` ; ajoute `kernel/context_switch.asm` à `ASM_SRCS` et `kernel/{process,scheduler}.c` à `C_SRCS`.

### Corrigé
- `kernel/memory/heap.c` : le chemin d'extension du tas de `kmalloc()` ajoute maintenant la région nouvellement agrandie à la liste existante des blocs libres (en allant jusqu'à la fin et en fusionnant avec elle si elle est libre) au lieu d'écraser `heap_start_ptr` avec un bloc ne couvrant que la dernière page ; le comportement de la v0.2.0 faisait en pratique fuir toutes les pages allouées avant la première extension.
- `kernel/memory/pmm.c` : la région marquée comme utilisée pour l'image du noyau dans `pmm_init()` est passée de `0x10000` (64 Ko) à `0x300000` (3 Mo) octets à partir de `0x100000`, maintenant que les piles des processus et d'autres structures placées statiquement ont besoin de réserver plus de mémoire basse.
- `boot/boot.asm` : `MB2_CHECKSUM` est maintenant calculé comme `0x100000000 - (...)` au lieu d'une simple négation, pour ne pas compter sur la façon dont NASM traite un immédiat négatif pour un champ non signé de 32 bits.
- `boot/linker.ld` : la section `.multiboot2` reçoit `ALIGN(8)` et son en-tête est enveloppé dans `KEEP(...)` pour que l'éditeur de liens ne puisse pas l'éliminer comme non référencé.

<!-- entry-sha256: ee60a2fcf36cef4d -->
## [0.2.0] - Phase 2: PMM, VMM, tas du noyau

### Ajouté
- `kernel/memory/pmm.c`/`pmm.h` : gestionnaire de mémoire physique à bitmap. Bitmap fixe à `0x202000` (juste après l'IDT), suit jusqu'à 8192 pages (32 Mo) ; `pmm_init(mem_upper)` marque tout comme utilisé par défaut, libère la mémoire haute au-dessus de 1 Mo, puis marque de nouveau comme utilisés l'image du noyau (`0x100000`, 64 Ko), la région de l'IDT (`0x200000`, 12 Ko) et la mémoire basse (`0x0F0000`, 64 Ko). `pmm_alloc_page`/`pmm_free_page`/`pmm_mark_used`/`pmm_mark_free`/`pmm_free_pages`/`pmm_total_pages`/`pmm_dump`.
- `kernel/memory/vmm.c`/`vmm.h` : gestionnaire de mémoire virtuelle avec un répertoire de pages à l'adresse physique fixe `0x10A000` et des tables de pages à partir de `0x10B000`. `vmm_init()` mappe à l'identique les 8 premiers Mo (deux tables de pages, `pt0`/`pt1`) et active la pagination en réglant `CR3` et le bit `CR0.PG`. `vmm_map_page`/`vmm_unmap_page`/`vmm_get_phys`/`vmm_dump` ; les tables de pages pour les entrées du répertoire pas encore mappées sont allouées à la demande à partir d'un pointeur à incrément (`pt_next`) dans la plage réservée `PAGE_TABLE_START`-`PAGE_TABLE_END`.
- `kernel/memory/heap.c`/`heap.h` : tas du noyau (`kmalloc`/`kfree`) commençant à `0x400000` (4 Mo), qui grandit jusqu'à `0x800000` (8 Mo) via `heap_expand()`, lequel alloue des pages physiques au PMM et les mappe par le VMM. Les blocs forment une liste doublement chaînée de `block_header_t` (magique `MAGIC_FREE`/`MAGIC_USED`, taille, suivant/précédent), allocation au premier bloc qui convient avec découpage des blocs, fusion des blocs libres adjacents au `kfree`, et `heap_dump()` pour le nombre d'octets libres et utilisés. (Un problème connu à ce stade : faire grandir le tas quand aucun bloc libre ne convient recrée un unique bloc ne couvrant que la page nouvellement ajoutée, au lieu de l'ajouter à la liste libre existante ; corrigé en v0.3.0.)
- `kernel/main.c` : ajoute un assistant `test_heap()` qui exerce `kmalloc`/`kfree`/`heap_dump` (alloue des blocs de 64/128/256 octets, libère celui du milieu, réalloue, libère le reste), branche l'initialisation PMM → VMM → tas dans la séquence de démarrage avec une sortie `OK`/vidage pour chacun, et met à jour la bannière d'état de la Phase 2. `test_heap()` lui-même n'est pas appelé depuis le chemin de démarrage normal dans ce commit.
- `tools/Makefile` : ajoute `kernel/memory/{pmm,vmm,heap}.c` à `C_SRCS` et crée `build/kernel/memory/` dans `dirs`.

<!-- entry-sha256: 8a68b95f099faf9f -->
## [0.1.0] - Phase 1: GDT, IDT, PIC, PIT, clavier PS/2

### Ajouté
- `kernel/gdt.c`/`gdt.h` : GDT à 5 entrées (nulle, code noyau, données noyau, code utilisateur, données utilisateur ; les entrées ring 3 sont définies mais encore utilisées par aucun chemin de code), construite avec `gdt_set_entry()` et chargée via le nouveau `kernel/gdt_flush.asm` (`lgdt` + rechargement des registres de segment + saut lointain pour recharger `CS`).
- `kernel/idt.c`/`idt.h`, `kernel/isr.asm` : IDT à 48 entrées placée à l'adresse physique fixe `0x200000`, `idt_flush` (`lidt`), un `isr_handler()` générique qui affiche `*** EXCEPTION N ***` et s'arrête, une table de répartition `irq_handler()` (`idt_register_handler`) qui envoie l'EOI au PIC (`0x20`, plus `0xA0` pour l'esclave) avant d'appeler le rappel enregistré, et des stubs `irq0`/`irq1` écrits à la main en assembleur (`pusha`/`call irq_handler`/`popa`/`iret`).
- `kernel/pic.c`/`pic.h` : pilote du PIC 8259 : `pic_init()` redirige les IRQ0-7 vers les vecteurs d'interruption 32-39 et les IRQ8-15 vers 40-47 (séquence ICW1-ICW4 avec des délais `io_wait()`), plus `pic_mask_irq`/`pic_unmask_irq`.
- `kernel/timer.c`/`timer.h` : pilote du PIT à une fréquence configurable (100 Hz depuis `kmain`) utilisant le canal 0 (`0x40`) et le port de commande (`0x43`), enregistré comme gestionnaire IRQ0 ; `timer_get_ticks()` et un `timer_sleep(ms)` en attente active avec `hlt`.
- `kernel/keyboard.c`/`keyboard.h` : pilote de clavier PS/2 : une table de 128 codes de balayage en disposition US, un tampon circulaire de 256 octets alimenté par le gestionnaire IRQ1 (`keyboard_callback`, port `0x60`), `keyboard_getchar()` (bloque sur `hlt` jusqu'à ce qu'une touche soit en tampon) et `keyboard_haschar()`. Chaque caractère reçu est aussi renvoyé directement à `vga_putchar`.
- `kernel/main.c` : `kmain` enchaîne maintenant GDT → PIC (les 16 IRQ masquées au départ) → IDT → PIT (100 Hz) → initialisation du clavier, puis `sti`, et affiche une ligne d'état `OK`/`FALHOU` par étape (`print_tag`/`print_ok`) au lieu de la sortie de la Phase 0.
- `tools/Makefile` : `CFLAGS`/`ASM_SRCS`/`C_SRCS` étendus pour les cinq nouveaux fichiers ; la cible `debug`/GDB et le drapeau `-nostdinc` de la Phase 0 ont été abandonnés dans cette passe.

### Corrigé
- Rien : c'est la première phase après le squelette de démarrage initial, il n'y a donc encore rien par rapport à quoi régresser.

Note : une sauvegarde d'éditeur égarée `kernel/main.c.save` (une copie accidentelle de `main.c` en pleine session avec quelques fautes de `#include`, par exemple `#include "timer.c"` au lieu de `timer.h`) a été commitée avec cette phase et est restée dans l'arbre jusqu'à sa suppression dans la v0.20.1.

<!-- entry-sha256: 3a47bd382c94f48d -->
## [0.0.1] - Phase 0: démarrage + pilote VGA

Commit initial. État de l'arbre à ce tag :

### Ajouté
- `boot/boot.asm` : en-tête Multiboot2 (`mb2_header`, magique `0xE85250D6`, tag d'architecture i386, somme de contrôle calculée comme une somme négative, un tag de fin obligatoire) et `_start`, qui désactive les interruptions, met en place une pile de 16 Ko en `.bss` (`stack_bottom`/`stack_top`), empile le magique Multiboot et le pointeur d'informations que GRUB laisse dans `eax`/`ebx`, et appelle `kmain`.
- `boot/linker.ld` : lie le noyau à `0x100000` (1 Mo, là où GRUB le charge), avec les sections `.multiboot2`, `.text`, `.rodata`, `.data`, `.bss` dans cet ordre et `.comment`/`.note*`/`.eh_frame*` jetées.
- `kernel/drivers/vga.c`/`vga.h` : pilote VGA en mode texte 80x25 qui écrit directement à `0xB8000`. `vga_init`/`vga_clear`/`vga_set_color`/`vga_set_cursor`/`vga_putchar`/`vga_puts`/`vga_puthex`/`vga_putdec` ; `vga_putchar` gère `\n`/`\r`/`\t`/`\b`, fait défiler le tampon d'une ligne via `vga_scroll` au-delà de la ligne 25 et déplace le curseur matériel par les ports d'E/S `0x3D4`/`0x3D5`.
- `kernel/main.c` : `kmain(multiboot_magic, multiboot_info_addr)` initialise le VGA, affiche une bannière ASCII « NullOS » et une ligne d'état « Fase 0 », valide le magique Multiboot2 (`0x36d76289`) et s'arrête avec un message d'erreur s'il ne correspond pas, affiche l'adresse de chargement du noyau et confirme que le VGA est actif, puis reste dans une boucle `cli`/`hlt` (pas encore d'ordonnanceur).
- `tools/Makefile` : compilation croisée avec `x86_64-elf-gcc`/`x86_64-elf-ld`/`nasm` (`-m32 -std=c99 -ffreestanding -fno-stack-protector -fno-builtin -nostdlib -nostdinc -O2 -Wall -Wextra`), édition de liens avec le `linker.ld` personnalisé, et empaquetage d'une ISO amorçable via `grub-mkrescue`. Cibles : `all`, `run` (QEMU avec le série sur stdio, sans redémarrage ni arrêt), `debug` (QEMU + GDB attaché à `kmain`), `clean`.
- `tools/grub.cfg`, `tools/setup_env.sh` : entrée de menu GRUB et script d'aide documentant les façons d'installer le compilateur croisé.
- `docs/setup.md` : notes sur la compilation et la chaîne d'outils.
- `README.md` : présentation du projet (« an experimental operating system built entirely with AI assistance »), tableau de feuille de route par phases (0 faite, 1 à 9 prévues) et un schéma d'architecture en texte (`User Applications` / `Core Apps + GUI` / `libnull` / `System Services` / `NullKernel` / `Hardware`).

Tous les commentaires du code, les messages de démarrage et le README étaient à ce stade en portugais ou dans un mélange de portugais et d'anglais (la règle « tout en anglais » n'a été introduite qu'à la v0.10.1).
