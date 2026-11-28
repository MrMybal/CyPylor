# CyPylor — Versions

## 0.1.0 — 2026-11-28

Première version complète (jalons 0 à 3 de `docs/ExecutionPlan.md`).

Disponible sous forme de sources. Aucune désignation de maturité Alpha/Beta/Stable
n'a été établie. Le manuel hors ligne anglais/français utilise CyDoc 0.2.0 ; cela
ne change pas la version de la bibliothèque CyPylor.

* **Core** (C++20, sans dépendance) : `InputSystem`, actions Bool / Axis1D / Axis2D /
  Axis3D, contextes empilés avec priorité et consommation, modifiers, triggers
  (Down, Pressed, Released, Hold, HoldAndRelease, Tap, DoubleTap, Pulse, Chord,
  ChordBlocker, Combo), joueurs 0 à 7, connexion et assignation automatiques,
  gestes tactiles, `IXrInputSource`, remappage avec conflits, `BindingProfile`,
  codecs texte/binaire, `PromptResolver`, enregistrement/replay déterministe
  et `VirtualDeviceBackend`.
* **Sdl3Devices** : manettes SDL3, HOTAS, gyroscope/accéléromètre, pavé tactile,
  vibrations, Impulse Triggers, LED, gâchettes adaptatives DualSense et mode
  coopératif `pollOnly`.
* **CySlynBridge** optionnel, désactivé par défaut.
* Update sans allocation en régime établi, replay bit-exact et paquet CMake
  installé via `find_package(CyPylor CONFIG)`.

Formats binaires : replay `CYPR` v1, associations `CYPB` v1 / texte `cypylor-bindings 1`.

## Limites connues

* Les presets Linux/macOS sont fournis ; leur validation sur cible reste à effectuer.
* Les entrées matérielles Android nécessitent un APK avec SDLActivity ; l'exécution
  de Core dans un shell ne valide pas les manettes Android.
* La XR nécessite un adaptateur `IXrInputSource` fourni par l'application vers un
  runtime OpenXR.
* L'intégration CySlyn exige un paquet `CySlyn::Core` compatible et la transmission
  des événements applicatifs ; aucune fonction d'attachement automatique à la
  file d'événements n'est livrée.
* Haptique, capteurs et gâchettes adaptatives dépendent des capacités du matériel.
* Le replay exige les mêmes actions/contextes et changements de contexte aux
  mêmes ticks. Le déterminisme des entrées ne vérifie pas à lui seul la physique.

Signalez les défauts reproductibles dans le [suivi des problèmes](https://github.com/MrMybal/CyPylor/issues).
