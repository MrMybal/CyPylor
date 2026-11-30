---
id: overview
title: CyPylor
description: Transformez les entrées des périphériques en actions de jeu avec la bibliothèque C++20 CyPylor.
section: Manuel
order: 0
sourceRevision: 2
next: installation
---

CyPylor 0.2.0 est la bibliothèque Enhanced Input autonome de Cyngine. Elle évalue
les entrées du clavier, de la souris, des manettes, du tactile et de la XR sans
posséder de fenêtre. Utilisez-la dans une boucle de jeu, un moteur, un éditeur ou
une application sans interface graphique.

## Choisir un point de départ {#getting-started}

- [Compiler et lier la bibliothèque](doc:installation#build).
- [Associer une action](doc:actions#first-action), puis lire son état à chaque frame.
- [Connecter le matériel et les joueurs](doc:devices#backends).
- [Proposer le remappage](doc:rebinding#capture) et [enregistrer un replay](doc:replay#record).
- [Intégrer un moteur](doc:integration#frame-contract).
- [Trouver une interface publique](doc:api#headers) ou [résoudre un problème d'entrée](doc:troubleshooting#silent-action).

## Des entrées aux actions de jeu {#flow}

```diagram
{"type":"flow","title":"Une frame d'entrée","description":"Les backends ou l'application placent les événements en file. Le système évalue les associations avant que le jeu lise les états des actions.","nodes":[{"id":"events","label":"Événements des périphériques","x":0,"y":0},{"id":"update","label":"InputSystem::update(dt)","x":260,"y":0},{"id":"game","label":"États des actions → jeu","x":520,"y":0}],"edges":[{"from":"events","to":"update"},{"from":"update","to":"game"}]}
```

Les actions expriment une intention, comme Jump ou Move. Les contextes de mapping
associent ces actions à des sources. Les modifiers transforment les valeurs ; les
triggers décident quand une action commence, continue ou se termine. Chaque joueur
possède une pile de contextes : un menu peut ainsi consommer une touche avant le
contexte de jeu sous-jacent.

## Choisir une cible de bibliothèque {#targets}

| Cible | Utilisation |
| --- | --- |
| `CyPylor::Core` | Modèle des périphériques, actions, gestes, remappage, indications UI, replay et entrées virtuelles ; C++20 sur CySkalyr (la bibliothèque de maths de Cyngine) |
| `CyPylor::Sdl3Devices` | Backend matériel optionnel pour manettes/HOTAS, avec SDL3 lié en privé |
| `CyPylor::CySlynBridge` | Adaptateur optionnel de transmission pour un hôte CySlyn compatible |
| `CyPylor::CyPylor` | Core et Sdl3Devices lorsque disponible |

Les en-têtes publics n'incluent pas SDL3 ; ils incluent CySkalyr, dont les types
font partie de l'API. Les capacités matérielles varient selon le
périphérique et la plateforme. L'interface XR nécessite un adaptateur OpenXR fourni
par l'application. Consultez les [prérequis des plateformes](doc:installation#platforms)
et les [licences](doc:licensing#components).

## Coordonnées et unités {#units}

CyPylor utilise le repère et les unités de Cyngine, les mêmes dans toutes les
bibliothèques Cyngine : +X vers l'avant, +Y à droite, +Z vers le haut, main
gauche, une unité vaut un centimètre. Vecteurs et rotations sont ceux de CySkalyr :
`cyskalyr::Vec2`, `cyskalyr::Vec3` et `cyskalyr::Quat`. Les backends convertissent
une seule fois, à la frontière des périphériques :

| Valeur | Repère et unité |
| --- | --- |
| Gyroscope de manette | rad/s autour des axes de Cyngine, sens de rotation main gauche |
| Accéléromètre de manette | cm/s², gravité comprise (environ +981 sur Z, manette à plat) |
| Poses XR | centimètres, relatives à l'espace de référence XR |
| Positions tactiles | normalisées [0, 1], y vers le bas : coordonnées d'écran, pas positions du monde |

Les fonctions élémentaires (`pow`, `exp`, `atan2`...) viennent de CySkalyr : elles
donnent les mêmes bits sur toutes les plateformes, si bien qu'un replay enregistré
sur une plateforme se vérifie sur une autre.
