---
id: troubleshooting
title: Résoudre les problèmes
description: Diagnostiquez les actions muettes, le matériel absent, les échecs de capture et les replays divergents.
section: Référence
parent: overview
order: 8
sourceRevision: 6
previous: api
next: licensing
---

## Une action reste à zéro {#silent-action}

Vérifiez le succès de `registerAction()` et `addMappingContext()`, puis l'emploi
du même identifiant d'action et du même joueur dans les associations et requêtes.
Appelez `update()` après l'injection des événements et avant la lecture des
actions. Examinez la consommation des contextes prioritaires, les accords
implicites et les bloqueurs. Une capture en cours neutralise les actions par
défaut. Pour un trigger pressed, relâchez avant d'attendre une nouvelle activation.

Injectez une touche avec `pushKey()` pour séparer les problèmes de mapping et de
matériel. Si cela fonctionne, examinez la transmission des événements par l'hôte.
Le backend SDL3 pour manettes ne transmet pas les événements clavier/souris de
la fenêtre.

## CMake ne trouve pas CySkalyr {#cyskalyr}

Ajoutez les préfixes d'installation de CySkalyr et de CySokl à `CMAKE_PREFIX_PATH`,
ou définissez `CYSKALYR_PREFIX` / `CYSOKL_PREFIX` pour les scripts d'aide. CyPylor
suit les dernières versions de CySkalyr et de CySokl (validée avec CySkalyr 0.12.0 et CySokl 0.3.1) ; les scripts refusent un paquet installé plus ancien que le dernier commit de son dépôt. Pour Android, passez
`CySkalyr_DIR` et `CySokl_DIR` (la chaîne du NDK ne cherche que dans son sysroot) ;
`build_android.py` le fait. Un CySkalyr partagé sous Windows exige ses DLL à côté
de l'exécutable.

## SDL3 ou une manette manque {#hardware}

Lisez le récapitulatif Sdl3Devices de CMake et pointez
`CYPYLOR_SDL3_SOURCE_DIR` sur un arbre de sources existant, ou fournissez un paquet
CMake SDL3 installé. Une compilation Core seul n'inclut pas `Sdl3DeviceBackend`.
Vérifiez `addBackend()` et les informations de capacité. Les fonctions matérielles
dépendent de la manette, du transport, des pilotes et du système d'exploitation.

Pour une boucle SDL partagée, utilisez `pollOnly` et laissez l'hôte traiter les
événements avant l'update des entrées. Gardez activés les événements de connexion
des manettes. Sur Android, exécutez les entrées matérielles dans l'APK SDLActivity
de l'application.

## La capture ne termine pas ou choisit une mauvaise commande {#capture}

Vérifiez les types de périphérique autorisés et le filtre de joueur. Faites
franchir le seuil à un axe ; un axe au repos ne compte pas. Mouvements de souris
et gestes nécessitent une activation explicite. Traitez Canceled/TimedOut et
appelez `resetCapture()` avant la capture suivante. Laissez la source capturée
neutralisée jusqu'au relâchement en poursuivant les updates normaux.

## Un replay diverge {#divergence}

Partez des mêmes actions, contextes, périphériques et état initial applicatif.
Retirez les backends réels et répétez les changements de contexte aux mêmes ticks.
Consultez `firstDivergentTick()` et comparez l'état applicatif à ce tick. Vérifiez
`overflowed()` avant d'utiliser un enregistrement et traitez les erreurs de
chargement ou de checksum. Un `VersionMismatch` sur un enregistrement fait avec
CyPylor 0.1 est attendu : enregistrez-le de nouveau. Un hachage d'entrée identique
ne vérifie pas l'état indépendant de la simulation.

## Des événements sont perdus ou des commandes restent maintenues {#capacity}

Surveillez `stats().droppedEvents`, puis augmentez la capacité de file à la
construction ou réduisez la production d'événements. Gardez tous les appels
CyPylor sur un thread. À la perte de focus, transmettez `releaseAll()` ou utilisez
`CySlynBridge::onFocusChanged(false)`. Vérifiez que les contextes sont encore en
vie et retirez-les avant leur destruction.

Pour un défaut reproductible de la bibliothèque, indiquez un exemple minimal,
la version, les options de compilation et les comportements attendu/observé dans
le [suivi des problèmes](https://github.com/MrMybal/CyPylor/issues).
