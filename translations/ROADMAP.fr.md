<!-- translation-source-sha256: e5855369b2fec445 -->
# Feuille de route

Ce qui est prévu. Ce qui est déjà sorti est dans [CHANGELOG.md](../CHANGELOG.md), et le fonctionnement de chaque système est dans [docs/](../docs/README.md).

## v1.0.0

`v1.0.0-rc.6` contient la candidate de l'ABI 1.0 ([docs/abi-review-1.0.md](../docs/abi-review-1.0.md)) et DOOM prêt à lancer.

- Le propriétaire teste la version candidate sur un vrai PC, DOOM compris. Si un problème est trouvé, la correction sort en `v1.0.0-rc.7` et ainsi de suite ; pendant les tests des candidates, l'ABI peut encore changer.
- Le tag `v1.0.0` n'est posé qu'une fois que le propriétaire a testé la version et l'a dit. À partir de là, un changement suit la Phase 29 : un nouveau numéro, l'ancien appel conservé et marqué `obsolete`, et les programmes `compat` archivés (`tools/compat/1.0/`) forment la suite que chaque noyau 1.x doit réussir en CI.

## Non bloquant

- Safe Mode : une action d'effacement, et une vérification du disque avec « vérifier seulement » et « vérifier et réparer ».
- VirtualBox dans la suite de tests, quand une machine de test aura la virtualisation matérielle.
- Essayer [docs/setup.md](../docs/setup.md) du début à la fin sous Windows.

Il n'y a pas de gestionnaire de paquets sur cette feuille de route : l'idée a été étudiée et écartée.

## Après la 1.0 : Anode, le SDK dans son propre dépôt

Anode est le nom du SDK de BooleOS, choisi par le propriétaire le 2026-12-12. Jusqu'à la 1.0, il reste dans ce dépôt (`sdk/`, libnos dans `user/lib/`, `docs/sdk.md`), parce que l'ABI change à chaque version et qu'un dépôt séparé demanderait à chaque fois deux publications assorties. Une fois l'ABI gelée par la Phase 35, Anode passe dans son propre dépôt sous forme de paquet prêt à télécharger : le compilateur croisé, les en-têtes et la bibliothèque libnos, et Balun pour exécuter les programmes sur le système du développeur.

## Après la 1.0 : les fenêtres

Sorties de la Phase 28, qui livre un lanceur en plein écran (Raster) et la touche Super. Un système de fenêtres est une nouvelle API au-dessus de l'ABI gelée, c'est donc un travail de version MINOR, pas une nouvelle MAJOR.

- Les fenêtres : plusieurs programmes à l'écran en même temps, chacun dessinant dans son propre rectangle ; Cathode les compose.
- **Alt+Tab** passe d'un programme ouvert à l'autre (le clavier va à celui de devant, les autres attendent, comme le fait déjà le Raster de la touche Super avec le programme en dessous).
- La touche Super continue d'ouvrir et de fermer Raster par-dessus les fenêtres.

## Après la 1.0 : d'autres architectures

Un plan court, pas un engagement sur des dates. L'ordre compte plus que la liste.

- **1.0 = l'ABI gelée**, avec la compatibilité pour les anciens programmes : un programme compilé pour la 1.0 continue de tourner sur toutes les versions 1.x (la Phase 29 fixe les règles, dont une ABI qui ne dépend pas de l'architecture).
- **Les portages viennent après :** x86-64, ARM, LoongArch et RISC-V, chacun dans un nouveau répertoire à côté de `arch/x86` (Phase 27), derrière les mêmes interfaces. Un portage est un travail de version MINOR (un ajout), pas une nouvelle MAJOR, tant que l'ABI des appels système ne change pas.
- **Vers la fin de la série 0.x, un x86-64 minimal qui ne fait que démarrer dans QEMU** (mode long, pagination, sortie série, la HAL qui répond) pour prouver que la séparation de la Phase 27 et l'ABI indépendante de l'architecture de la Phase 29 tiennent la route avant que la 1.0 les gèle. C'est un test de la conception, pas un portage pris en charge.
- **Un format de programme portable, dans l'esprit de WebAssembly.** Un seul binaire qui tourne sur toutes les architectures, compilé ou interprété par le système au premier lancement, pour qu'un programme n'ait pas besoin d'une compilation par architecture. À étudier après la 1.0 ; le paquet multi-architecture de la Phase 29 comble le manque d'ici là.
- **Un traducteur x86-32 pour les autres portages**, pour que les programmes compilés pour x86 32 bits 1.x continuent de tourner sur x86-64, ARM, LoongArch et RISC-V (comme Rosetta ou FEX). x86-64 peut d'abord les exécuter nativement dans un mode de compatibilité ; le traducteur est pour les autres.
- **Le système x86 32 bits devient une LTS gelée** (corrections de sécurité et de bugs uniquement) dans la version 1.x où les autres portages seront prêts.
