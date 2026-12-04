---
id: devices
title: Périphériques, joueurs et haptique
description: Connectez le matériel SDL3, assignez les joueurs, lisez les gestes et résolvez les indications UI.
section: Manuel / Entrées
parent: actions
order: 3
sourceRevision: 3
previous: actions
next: rebinding
---

## Attacher un backend {#backends}

Core accepte les événements via `pushKey()`, `pushMouseMotion()` et les autres
fonctions `push*()`. Il crée par défaut des périphériques clavier/souris/tactile/XR
intégrés. `VirtualDeviceBackend` fournit des périphériques scriptés. Pour les
manettes réelles, liez Sdl3Devices et attachez son backend :

```cpp
#include <cypylor/CyPylor.h>
#include <cypylor/backends/Sdl3Devices.h>
using namespace cypylor;

InputSystem input;
Sdl3DeviceBackend hardware;
// Vérifiez le Status renvoyé avant d'entrer dans la boucle de frame.
Status attached = input.addBackend(hardware);
```

Le backend SDL3 interroge les manettes et joysticks ; il ne fournit pas les
événements clavier/souris de la fenêtre. Transmettez-les depuis l'hôte ou un
adaptateur de fenêtre. Consultez les bits de capacité de `DeviceInfo` avant de
proposer les commandes dépendantes du matériel.

Lorsque l'hôte pompe déjà SDL3, utilisez `Sdl3BackendConfig{.pollOnly = true,
.updateJoysticks = false}`. Dans ce mode, CyPylor observe les connexions et
déconnexions sans consommer la file d'événements de fenêtre de l'hôte. Ajoutez
`.discardDeviceEvents = true` quand personne d'autre ne lit les événements de manette
que l'hôte rend à SDL : CyPylor les retire alors de la file après chaque lecture,
comme en mode autonome. Gardez SDL3
actif jusqu'à l'arrêt des backends attachés. CyPylor initialise les sous-systèmes
avec comptage de références et n'appelle jamais `SDL_Quit()`.

## Assigner les joueurs et choisir les indications {#players}

Les indices de joueur vont de 0 à 7. `AutoAssignPolicy::GamepadPerPlayer` assigne
chaque manette au premier joueur qui n'en possède pas. Clavier, souris, tactile,
XR et HOTAS sont destinés au joueur 0 par défaut. Utilisez
`assignDevice(device, player)` pour un écran de participation ; l'assignation est
mise en file et fait partie de l'enregistrement. Enregistrez les contextes de
mapping pour chaque joueur qui doit les utiliser.

```cpp
PromptResolver prompts(input);
prompts.setKeyboardLayout(KeyboardLayout::Azerty);
const InputPrompt prompt = prompts.resolve(0, "Jump"_action);
// Utilisez prompt.label et prompt.iconId dans l'interface de l'application.
```

Ce fragment nécessite aussi `using namespace cypylor::literals;`. Les familles
comprennent KeyboardMouse, Xbox, PlayStation, Nintendo, Steam, GenericGamepad,
Hotas, Touch et Xr. L'application fournit les icônes des identifiants renvoyés.

## Haptique et HOTAS {#haptics}

Vibrations, vibrations des gâchettes, LED, capteurs et gâchettes adaptatives
DualSense sont routés vers la dernière manette ou le dernier joystick actif du
joueur. Vérifiez chaque `Status` renvoyé ; `Unsupported` indique une capacité
indisponible.

```cpp
Status effect = input.setAdaptiveTriggers(0,
    AdaptiveTriggerEffect::feedback(0.2f, 0.5f),
    AdaptiveTriggerEffect::weapon(0.3f, 0.6f, 1.0f));
```

Les sources joystick prennent en charge jusqu'à 16 axes, 128 boutons et quatre
chapeaux POV. Les demi-axes séparent une manette des gaz bidirectionnelle en
commandes positive/négative indépendantes. Les sources manette exposent gyroscope,
accéléromètre et doigts du pavé tactile lorsque disponibles. Le gyroscope donne
des rad/s et l'accéléromètre des cm/s², tous deux dans le
[repère de Cyngine](doc:overview#units).
`GamepadHapticsAndHotas.cpp` illustre la découverte et les requêtes haptiques.

## Tactile et XR {#touch-xr}

La reconnaissance tactile traite jusqu'à dix doigts : tap, double tap, appui long,
swipe, drag, pinch et rotation. Injectez les coordonnées normalisées via
`pushTouch()` ; ajustez les seuils via `InputSystemConfig::gestures`. Lisez
`gestures()` ou associez les sources de gestes aux actions.

Implémentez `IXrInputSource` au-dessus du runtime OpenXR de l'application et
appelez `attachXrSource()`. L'interface fournit poses des contrôleurs, boutons,
axes et requêtes haptiques, avec des poses en centimètres dans le
[repère de Cyngine](doc:overview#units), relatives à l'espace de référence XR.
`VirtualXrInputSource` permet les entrées synthétiques ;
CyPylor ne crée ni instance ni session OpenXR.
