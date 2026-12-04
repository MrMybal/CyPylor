---
id: insight
title: Déboguer avec CyInsightLib
description: Capturez les temps et métriques de CyPylor dans la session de traçage partagée de l'application.
section: Manuel / Intégration
parent: integration
order: 7
sourceRevision: 2
previous: integration
next: api
---

## Activer le traçage {#enable}

Compilez avec `python scripts/build.py --trace` ou définissez `CYPYLOR_TRACE=ON`
dans CMake. Cette option instrumente uniquement CyPylor. Ses dépendances gardent
leurs propres réglages. Le mode OFF par défaut ne nécessite ni en-têtes
CyInsightLib, ni téléchargement, ni runtime. Utilisez `--no-trace` pour désactiver
un build précédemment activé, puis recompilez la bibliothèque.

La compilation réutilise une cible `CyInsightLib::CyInsightLib` existante ou un
paquet 0.1.1 installé. Sinon, elle récupère la révision d'intégration figée
`bc844721f2c1be0d037cc506be4f7d0d921329a4` (étiquette `v0.1.1`) du dépôt privé CyInsightLib.
Utilisez le gestionnaire d'identifiants Git habituel. `CYPYLOR_FETCH_CYINSIGHTLIB=OFF`
impose une cible/un paquet existant ; `FETCHCONTENT_SOURCE_DIR_CYINSIGHTLIB`
accepte un checkout local.

## Capturer depuis l'hôte {#capture}

Avec les exemples activés, lancez
`build/windows-msvc-release/Release/cypylor_example_InsightCapture.exe build/input.cytrace`.
Sous Linux/macOS, l'exécutable se trouve directement dans `build/unix-release/`.
L'application de l'exemple possède la session et le fichier. Un argument de
fichier vide sélectionne la collecte en direct uniquement. La boucle d'entrée
continue même si le traçage ne peut pas démarrer.

Dans votre application, démarrez une `cyi::Session`, émettez les limites de frame
autour de la boucle applicative, utilisez CyPylor normalement, puis arrêtez la
session après la fin des producteurs. Lisez les instantanés depuis l'éditeur ou
l'overlay en dehors des updates mesurés ; `Read()` peut allouer. CyPylor ne crée
pas de session, ne nomme pas les threads et ne commence/termine pas de frame.
Suivez l'[exemple de session hôte](https://github.com/MrMybal/CyInsightLib/blob/main/docs/Integration.md).

## Interpréter les mesures {#metrics}

Les portées préfixées `CyPylor::` couvrent l'interrogation des backends, le
traitement des événements, la préparation des associations, l'évaluation des
actions, l'enregistrement, le replay, le remappage et les codecs. Comparez leurs
durées dans la frame de l'hôte. Les compteurs exposent les événements
traités/perdus, les associations actives et les reconstructions cumulées des
associations. Les valeurs exposent l'indice de tick et le delta en secondes.
Des messages fixes signalent expiration de capture, débordement d'enregistreur,
conflits refusés et divergence de replay.

## Distribuer le runtime commun {#runtime}

Tous les composants instrumentés utilisent le même runtime compatible dans le
processus. Le mécanisme de récupération construit CyInsightLib en partagé.
L'hôte fournit sa DLL/bibliothèque partagée à la distribution de l'application.
Évitez plusieurs copies statiques dans des DLL/plugins ; alignez compilateur,
architecture et réglages du runtime C/C++.

Un paquet CyPylor instrumenté installé nécessite un paquet CyInsightLib compatible
installé séparément dans `CMAKE_PREFIX_PATH`, avec CySkalyr et CySokl.
`CyPylor_HAS_TRACING` identifie ce paquet. Réutilisez la cible CyInsightLib de
l'application lorsqu'elle existe. Arrêtez la session avant de décharger les
modules possédant les descriptions de portée, après fermeture des portées et
jonction des producteurs.
