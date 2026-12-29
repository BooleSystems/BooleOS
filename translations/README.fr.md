<!-- translation-source-sha256: 82af32479cc5ada1 -->
# BooleOS

[English](../README.md) | [Português](README.pt-BR.md) | [Español](README.es.md) | [简体中文](README.zh-CN.md) | [हिन्दी](README.hi.md) | **Français**

```
  ____                 _         ___   ____  
 | __ )   ___    ___  | |  ___  / _ \ / ___| 
 |  _ \  / _ \  / _ \ | | / _ \| | | |\___ \ 
 | |_) || (_) || (_) || ||  __/| |_| | ___) |
 |____/  \___/  \___/ |_| \___| \___/ |____/ 

 BooleOS v1.0.0-rc.8 - Phase 35: ABI 1.0 release candidate
```

BooleOS est un petit système d'exploitation pour PC, écrit de zéro. Il a son propre noyau, il n'y a donc ni Linux ni BSD en dessous. Vous le démarrez, vous arrivez sur un lanceur, et de là sur un shell, un éditeur de texte et DOOM.

C'est un projet de loisir. Tout le code est écrit par IA (Claude), sous la direction du propriétaire du projet.

## Ce que vous pouvez en faire

**Lancer des programmes.** Il démarre sur **Raster**, un lanceur graphique qui s'utilise au clavier ou à la souris. La touche Super (Windows) ramène Raster par-dessus ce qui est en cours, et le programme en dessous attend là où il en était. Si vous préférez taper, quittez Raster et vous êtes dans le shell.

**Travailler avec des fichiers.** Le shell liste les dossiers et y entre, copie, déplace et supprime des fichiers, relie des programmes par des tubes, redirige leur entrée et leur sortie, et accepte plusieurs commandes sur une ligne. `edit` est un petit éditeur de texte. Les fichiers sont sur un vrai disque (FAT16 ou FAT32), ils sont donc toujours là après un redémarrage.

**Jouer à DOOM.** Tapez `run doom`, ou choisissez DOOM dans Raster : BooleOS est fourni avec le premier niveau de Freedoom (censuré). Pour le jeu entier, mettez votre propre `doom1.wad` ou Freedoom sur le disque. La sauvegarde et le chargement fonctionnent. Il n'y a ni son ni souris dans le jeu.

**Examiner la machine.** `ps` montre ce qui tourne, `mem` la quantité de mémoire libre, `lspci` le matériel trouvé, et `ping` vérifie si une autre machine du réseau répond.

**L'installer.** `run install` met BooleOS sur un disque vierge, qui démarre ensuite seul, sans l'ISO.

**Écrire des programmes pour lui.** Le SDK contient un modèle, une bibliothèque C et un guide. Un programme que vous compilez peut aller sur le disque et s'exécuter sans recompiler le système.

## Quand quelque chose se passe mal

Un programme qui plante est fermé et le reste continue de tourner. Si le système lui-même tombe en panne, ou n'arrive pas à démarrer trois fois de suite, il revient en **Safe Mode** : un menu simple où vous pouvez voir ce qui s'est passé, regarder le disque et redémarrer. Le menu de démarrage garde aussi la version précédente, au cas où une nouvelle ne marcherait pas sur votre machine.

## Sur quoi il tourne

Un PC avec un processeur x86 32 bits, ou tout ce qui en émule un. Il accepte les claviers et souris en PS/2 ou USB, et les disques en IDE ou SATA.

## L'essayer

Le plus rapide est de passer par votre navigateur : [essayez BooleOS sur le site](https://boolesystems.github.io/booleos/try/), sans rien installer.

Pour le lancer sur votre propre machine, vous n'avez rien à compiler. Téléchargez le zip de la version la plus récente sur la [page des versions](https://github.com/BooleSystems/BooleOS/releases), installez [QEMU](https://www.qemu.org/download/) et suivez le `README.txt` qui s'y trouve. Le [guide de démarrage rapide](../docs/quickstart.md) donne les mêmes étapes avec plus de détails. À l'invite, `help` liste les commandes.

## Ce qu'il n'est pas

Vous ne pouvez pas utiliser BooleOS à la place de votre système de tous les jours. Il n'y a ni navigateur web, ni son, ni Wi-Fi, et il est testé dans des émulateurs (QEMU et Bochs), pas encore sur de vrais PC. Il n'exécute que ses propres programmes.

Pour exécuter des programmes BooleOS sous Linux ou Windows, sans machine virtuelle, il y a [Balun](https://github.com/BooleSystems/balun).

## Où il va

Ceci est une version candidate pour la version 1.0 : à partir de la 1.0, un programme compilé pour BooleOS devrait continuer à fonctionner sur toutes les versions 1.x suivantes. La [feuille de route](ROADMAP.fr.md) dit ce qu'il reste à faire.

## Pour les développeurs

Son fonctionnement, sa compilation et l'écriture de programmes pour lui sont décrits dans [la documentation](../docs/README.md). Pour contribuer, lisez [CONTRIBUTING.md](../CONTRIBUTING.md).

## Licence

GPL-3.0-or-later, avec une exception pour que vos programmes pour BooleOS n'aient pas à être sous GPL. Les bibliothèques auxquelles les programmes sont liés et le modèle du SDK sont sous MIT. Les versions jusqu'à la 0.24.2 étaient sous MIT. Détails dans [LICENSE](../LICENSE).
