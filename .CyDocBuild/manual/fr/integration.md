---
id: integration
title: Intégrer un moteur
description: Respectez l'ordre de frame, les durées de vie, les capacités et le partage de SDL3.
section: Manuel / Intégration
parent: overview
order: 6
sourceRevision: 2
previous: replay
next: insight
---

## Contrat de frame et de durée de vie {#frame-contract}

Utilisez l'API sur un seul thread de jeu/entrée : injection d'événements,
modifications des contextes, update et requêtes ne constituent pas une API
producteur/consommateur concurrente. Configurez les actions, contextes, backends
et réserves d'enregistrement avant la boucle de frame. À chaque frame :

1. Traitez les événements de fenêtre de l'hôte et transmettez-les à CyPylor.
2. Appelez `input.update(dt)` ; cela interroge aussi les backends et la XR attachés.
3. Lisez les états d'action pour le jeu et l'interface.
4. Avancez le jeu/la physique à partir de ces états.

Les contextes doivent rester en vie pendant leur enregistrement. Retirez-les avant
leur destruction. Détachez un enregistreur avant de le détruire. Les backends se
détachent à leur destruction ; le système arrête ceux encore attachés s'il est
détruit d'abord. Gardez une durée de vie de SDL compatible avec tous ses
consommateurs.

## Réserver pour la charge prévue {#capacity}

| Champ de `InputSystemConfig` | Défaut |
| --- | --- |
| `eventQueueCapacity` | 4096 |
| `maxDevices` | 32 |
| `maxActions` | 512 |
| `maxBindingsPerPlayer` | 2048 |
| `maxContextsPerPlayer` | 16 |
| `maxBackends` | 8 |

Choisissez les capacités à la construction. Vérifiez les `Status` à
l'initialisation, surveillez `stats().droppedEvents` et réservez séparément le
stockage de l'enregistreur. L'update des actions en régime établi utilise un
stockage préalloué. La découverte matérielle et le code de l'hôte ont leur propre
comportement d'allocation ; l'initialisation lors d'une connexion ne garantit pas
celui d'un code tiers arbitraire.

## Partager SDL3 avec CySlyn {#cyslyn}

Dans une compilation commune, ajoutez CySlyn avant CyPylor pour réutiliser une
cible `SDL3::SDL3-static` existante. En sous-projet, CyPylor désactive par défaut
`CYPYLOR_INSTALL` et `CYPYLOR_SDL3_INPUT_ONLY`. Si CyPylor crée SDL3 en premier
pour un hôte avec fenêtres, définissez explicitement `CYPYLOR_SDL3_INPUT_ONLY=OFF`.

`bridge::CySlynBridge` transmet les touches, mouvements/boutons/molette de souris,
le tactile et les changements de focus. `onFocusChanged(false)` relâche les
entrées maintenues. Faites correspondre les valeurs des événements de l'hôte aux
contrats publics de l'adaptateur, notamment les scancodes HID et les coordonnées
tactiles normalisées. La cible CMake optionnelle nécessite une installation
compatible de `CySlyn::Core`. Le raccordement de la file d'événements appartient
à l'application ; aucune fonction automatique `attach(cyslyn::EventQueue&)`
n'est fournie.

## Intégration ECS et simulation {#ecs}

Pour CyOrbe ou un autre ECS, possédez un `InputSystem` par monde/moteur, plutôt
que par entité. Mettez-le à jour avant le jeu et copiez les valeurs d'action
utiles dans les composants d'intention des joueurs. Les tâches parallèles du jeu
peuvent lire ces composants ; modifiez les contextes sur le thread d'entrée.
Utilisez le même indice de joueur pour l'assignation des périphériques,
l'enregistrement des contextes et les requêtes d'action.

Pour Cyphys ou un autre moteur physique, suivez le [contrat de replay à pas fixe](doc:replay#simulation).
CyPylor ne dépend ni de CyOrbe ni de Cyphys. Les identifiants d'action stables
peuvent servir dans les données applicatives ; l'application gère leur migration
lorsqu'elle renomme une action ou un contexte.
