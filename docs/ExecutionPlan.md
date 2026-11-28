# CyPylor — Plan d'Architecture & Spécification Complète

> **Document de référence & brief d'implémentation** destiné à guider le développement complet de **CyPylor** (Moteur d'Entrées Moderne / Enhanced Input de **Cyngine**), **100 % indépendant du fenêtrage**, multiplateforme (**Windows, Linux, macOS, Android**) et aligné sur les standards de **`CyDSP`** et **`CySlyn`**.

---

## 1. Vision & Positionnement dans l'écosystème Cyngine

**CyPylor** est une librairie **C++20 standalone (licence MIT)** offrant un moteur **Enhanced Input** complet *(Actions, Contexts empilables, Modifiers, Triggers, Hold/Tap/DoubleTap/Chord/Combo, Multi-joueurs, Multi-Touch gestes, OpenXR, Rebinding, Prompts UI & Replay déterministe)* :

* **`CyPylor::Core`** = **100 % C++20 pur, zéro dépendance tierce, zéro dépendance au fenêtrage** (`VirtualDeviceBackend` + API d'injection `pushRaw*()`).
* **`CyPylor::Sdl3Devices`** *(activé par défaut si SDL3 fourni, **SDL3 strictement privé / licence zlib**)* = apporte instantanément le support multiplateforme (Windows / Linux / macOS / Android) de **1 500+ manettes** *(Xbox, DualSense + gyro/accel/LED/touchpad/haptique + **gâchettes adaptatives via `SDL_SendJoystickEffect`**, Switch Pro, Steam Deck, 8BitDo)* et **HOTAS / Joysticks** sans avoir à maintenir 4 backends HID OS à la main !
* **`CyPylor::CySlynBridge`** *(opt-in)* = adaptateur léger transférant les événements clavier/souris/tactile de `CySlyn` dans `CyPylor`, en partageant la **même cible `SDL3::SDL3-static`** (zéro doublon, init réentrante `SDL_InitSubSystem(SDL_INIT_GAMEPAD | SDL_INIT_JOYSTICK | SDL_INIT_HAPTIC)`).

---

## 2. Standards d'ingénierie (alignés sur `CyDSP` & `CySlyn`)

* **Langage & Build** : CMake **3.24+**, **C++20**, bibliothèques statiques portables exportées via `find_package(CyPylor CONFIG REQUIRED)`.
* **Zéro fuite de SDL3** : aucun `#include <SDL3/SDL.h>` dans les headers publics `include/cypylor/`.
* **Gestion propre de SDL3 *(zéro téléchargement au configure)*** : résolu via `CYPYLOR_SDL3_SOURCE_DIR` (partageable avec `CySlyn`, ex. `../third_party/SDL3`), `third_party/sdl3/`, ou `find_package(SDL3 CONFIG)`. Si `CYPYLOR_WITH_SDL3=OFF`, `CyPylor::Core` compile et passe 100 % de ses tests headless sans SDL3 !
* **Zéro allocation par frame** dans `InputSystem::update(dt)` (prouvé automatiquement par test).
* **Déterminisme** : horloge à pas fixe (`tickIndex` + `dt`) et `InputRecorder` / `InputPlayer` **100 % bit-exacts** *(couplable directement à `Cyphys`)*.
* **Indépendance de `CyKive`** : codec texte/binaire léger autonome pour la sauvegarde des profils de touches (rebinding) et des replays + interface `IBindingCodec` prête pour un futur pont optionnel `CyPylor::CyKive`.
* **Validation opt-in** : `CYPYLOR_BUILD_TESTS`, `CYPYLOR_BUILD_MEASUREMENTS`, `CYPYLOR_SANITIZE_ADDRESS` (OFF par défaut).
* **Licence** : MIT, Copyright © 2026 MrMybal CyberAlien *(notice zlib SDL3 conservée dans `third_party/licenses/` et `docs/Licensing.md`)*.

---

## 3. Architecture des Cibles CMake & Arborescence

### 3.1 Cibles exportées
| Cible CMake | Rôle | Dépendances |
| --- | --- | --- |
| `CyPylor::Core` | Moteur Enhanced Input complet (Actions, Contexts, Modifiers, Triggers, Combos, Multi-joueurs 0..7, Multi-Touch gestes, `IXrInputSource`, Rebinding + conflits, PromptResolver, Replay déterministe, `VirtualDeviceBackend`). | Aucune (STL C++20) |
| `CyPylor::Sdl3Devices` *(ON si SDL3 disponible)* | Backend matériel multiplateforme privé via **SDL3** : 1 500+ manettes, DualSense (gyro, LED, touchpad, rumble, gâchettes adaptatives), HOTAS/Joysticks (16+ axes, POV, 64+ boutons), hot-plug. | `CyPylor::Core`, `SDL3::SDL3-static` (privé) |
| `CyPylor::CySlynBridge` *(opt-in)* | Adaptateur reliant `cyslyn::EventQueue` dans `cypylor::InputSystem`. | `CyPylor::Core`, `CySlyn::Core` |
| `CyPylor::CyPylor` | Cible principale (`Core` + `Sdl3Devices` si activé). | — |

### 3.2 Arborescence du dépôt
```text
CyPylor/
├── CMakeLists.txt
├── CMakePresets.json
├── LICENSE
├── README.md
├── README.fr.md
├── VERSION.md
├── .clang-format
├── .gitignore
├── cmake/
│   ├── CyPylorConfig.cmake.in
│   ├── Sdl3Provider.cmake
│   └── toolchains/
├── docs/
│   ├── Architecture.md
│   ├── EnhancedInputGuide.md          # Actions, Contexts, Triggers, Combos, Modifiers
│   ├── GamepadHapticsAndHotas.md      # SDL3 Gamepad/Joystick, DualSense adaptive triggers, HOTAS, OpenXR
│   ├── RebindingAndReplay.md          # Profils, conflits, replay déterministe
│   ├── Licensing.md                   # Notice MIT CyPylor + zlib SDL3
│   ├── ConsumerHandoff.md             # Contrat prêt pour Cyngine, CyOrbe, CySlyn, Cyphys
│   └── Validation.md
├── include/
│   └── cypylor/
│       ├── CyPylor.h                  # Umbrella header
│       ├── core/
│       │   ├── Hash.h                 # ActionId / ContextId 64-bit déterministes
│       │   ├── Status.h
│       │   ├── Types.h                # PlayerIndex (0..7), DeviceId, InputValue (Bool/1D/2D/3D)
│       │   └── Version.h
│       ├── devices/
│       │   ├── KeyCode.h              # Scancodes USB HID Page 0x07 (identiques à CySlyn & SDL3!)
│       │   ├── MouseState.h           # Raw delta haute fréquence, boutons, molette
│       │   ├── Gamepad.h              # État standardisé, gyro/accel, touchpad, ControllerFamily
│       │   ├── Haptics.h              # Rumble L/R, Impulse Triggers, DualSense Adaptive Triggers, LED
│       │   ├── Hotas.h                # Joysticks / Throttle / Pédales (16 axes, POV, 64+ boutons)
│       │   ├── Touch.h                # Multi-touch + reconnaissance gestes (Tap, Pinch, Swipe, Drag)
│       │   ├── XrInputSource.h        # Interface IXrInputSource (OpenXR / CyVR_UI)
│       │   ├── DeviceBackend.h        # Interface IDeviceBackend (Null / Sdl3Devices / Custom)
│       │   └── DeviceManager.h        # Hot-plug, assignation joueurs, dernier périphérique actif
│       ├── actions/
│       │   ├── InputAction.h          # ValueType (Bool, Axis1D, Axis2D, Axis3D), ActionPhase
│       │   ├── Modifiers.h            # DeadZone, Negate, Swizzle, Sensitivity, Curve, Smooth, Clamp
│       │   ├── Triggers.h             # Down, Pressed, Released, Hold, Tap, DoubleTap, Pulse, Chord, Combo
│       │   ├── MappingContext.h       # Contexts empilables avec priorités & consommation d'entrée
│       │   ├── Rebinding.h            # Capture live, conflits, sauvegarde profil autonome + IBindingCodec
│       │   └── PromptResolver.h       # Icône/nom de touche selon périphérique actif & layout
│       ├── replay/
│       │   ├── InputRecorder.h        # Enregistrement compact tick-par-tick (FixedTimestep)
│       │   └── InputPlayer.h          # Relecture 100 % déterministe (couplable Cyphys)
│       ├── bridge/
│       │   └── CySlynBridge.h         # Cible optionnelle CyPylor::CySlynBridge
│       └── engine/
│           └── InputSystem.h          # Façade principale pushRaw*(), update(dt), getActionValue()
├── src/
│   ├── core/
│   ├── actions/
│   ├── replay/
│   ├── bridge/
│   └── backends/
│       ├── null/                      # VirtualDeviceBackend (100 % headless)
│       └── sdl3/                      # Backend privé SDL3 (1500+ manettes, DualSense, HOTAS, haptique)
├── examples/
│   ├── EnhancedInputOnFootAndShip.cpp
│   ├── CombosChordsAndRebinding.cpp
│   ├── DeterministicReplayDemo.cpp
│   └── GamepadHapticsAndHotas.cpp
├── tests/
│   ├── Contracts.cpp                  # ActionId, InputValue, scancodes HID, zéro fuite SDL3
│   ├── EnhancedInputRegression.cpp    # Contexts/priorités, consommation, Modifiers, Triggers, Combos
│   ├── MultiPlayerAndTouchRegression.cpp # Joueurs 0..7, gestes multi-touch, prompts UI auto
│   ├── RebindingRegression.cpp        # Capture live, conflits, save/load round-trip
│   ├── ReplayDeterminismRegression.cpp# Enregistrement -> relecture bit-exacte sur 5000 ticks
│   ├── Sdl3VirtualGamepadRegression.cpp # Test SDL3 Virtual Joystick (hot-plug, axes, rumble headless!)
│   └── Measurements.cpp               # Coût µs/frame pour 256 actions + 4 joueurs + preuve 0 alloc
├── scripts/
│   ├── build.py
│   ├── validate.py
│   └── build_android.py
└── third_party/
    ├── manifest.json
    └── licenses/
        └── SDL3-zlib.txt
```

---

## 4. Spécifications Techniques Clés

* **Enhanced Input complet** : `InputValue` (`Bool` / `Axis1D` / `Axis2D` / `Axis3D`), `MappingContext` empilables avec consommation, `Modifiers` (`DeadZone` Radial/Axial/ScaledRadial, `Swizzle`, `Negate`, `Sensitivity`, `ResponseCurve`, `Smooth`, `ScaleByDeltaTime`, `Clamp`), `Triggers` (`Down`, `Pressed`, `Released`, `Hold`, `HoldAndRelease`, `Tap`, `DoubleTap`, `Pulse`, `Chord`, `Combo`).
* **Backend `CyPylor::Sdl3Devices` (privé, zéro fuite SDL3)** :
  * Utilise `SDL_Gamepad` (mapping standardisé 1 500+ manettes), `SDL_Joystick` (HOTAS jusqu'à 16 axes / POV / 64+ boutons), `SDL_GetGamepadSensorData` (gyroscope & accéléromètre), `SDL_GetGamepadTouchpadFinger`, `SDL_RumbleGamepad` + `SDL_RumbleGamepadTriggers` (Impulse Triggers Xbox), `SDL_SetGamepadLED`, et **`SDL_SendJoystickEffect`** pour les **gâchettes adaptatives DualSense** !
  * **Super bonus de testabilité** : SDL3 supporte `SDL_AttachVirtualJoystick()` → `Sdl3VirtualGamepadRegression.cpp` teste de vrais hot-plugs, axes, boutons et effets sur le backend SDL3 **en 100 % headless sans manette physique branchée** !
  * Cohabite proprement avec `CySlyn` : si `CySlyn` pompe déjà la boucle d'événements SDL3, `Sdl3Devices` peut fonctionner en mode `pollOnly = true` (`SDL_UpdateGamepads()` / `SDL_UpdateJoysticks()`) ou via filtre d'événements sans jamais voler les événements fenêtre de `CySlyn` !
* **Multi-Touch, OpenXR, Rebinding, Prompts & Replay** : gestes multi-touch intégrés (`Tap`, `Pinch`, `Rotate`, `Swipe`, `Drag`), interface `IXrInputSource` (OpenXR / `CyVR_UI`), `PromptResolver` (détection auto clavier/Xbox/PS/Switch/HOTAS/Touch), Rebinding + conflits + sauvegarde autonome, et `InputRecorder` / `InputPlayer` déterministes.

---

## 5. Feuille de Route par Jalons (Exécution Séquentielle)

### Jalon 0 — Socle Projet, Types, Scancodes HID & `VirtualDeviceBackend`
* [ ] Initialiser le dépôt (`LICENSE` MIT, `CMakeLists.txt`, `CMakePresets.json`, `Sdl3Provider.cmake`, export `CyPylorConfig.cmake`).
* [ ] Implémenter `core/`, `devices/` (`KeyCode` USB HID Page `0x07`, `MouseState`, `Gamepad`, `Haptics`, `Hotas`, `Touch`, `XrInputSource`, `DeviceBackend`), et `backends/null/`.
* **Validation** : `Contracts.cpp` (tailles, IDs stables, scancodes HID, zéro fuite SDL3).

### Jalon 1 — Moteur Enhanced Input, Multi-Touch, Rebinding & Replay Déterministe
* [ ] Implémenter `actions/` (`InputAction`, `Modifiers`, `Triggers` incluant `Chord` & `Combo`, `MappingContext`, `Rebinding` + codec autonome + `IBindingCodec`, `PromptResolver`), `devices/Touch.h` (gestes), `replay/` (`InputRecorder` / `InputPlayer`), `engine/InputSystem.h`.
* **Validation** : `EnhancedInputRegression.cpp`, `MultiPlayerAndTouchRegression.cpp`, `RebindingRegression.cpp`, `ReplayDeterminismRegression.cpp` (bit-exact 5 000 ticks + preuve **0 allocation dans `update()`**).

### Jalon 2 — Backend Privé **SDL3** (`CyPylor::Sdl3Devices`) & Test Virtual Joystick
* [ ] Implémenter `backends/sdl3/` : hot-plug, 1 500+ manettes (`SDL_Gamepad`), HOTAS (`SDL_Joystick`), gyro/accel, touchpad, LED, rumble, Impulse Triggers, gâchettes adaptatives DualSense (`SDL_SendJoystickEffect`), mode coopératif `pollOnly` pour cohabiter avec `CySlyn`.
* **Validation** : `Sdl3VirtualGamepadRegression.cpp` (test headless complet via `SDL_AttachVirtualJoystick()`!).

### Jalon 3 — Pont `CySlyn`, Benchmarks, Multiplateforme & Handoff **Cyngine**
* [ ] Implémenter `CyPylor::CySlynBridge` (`CYPYLOR_ENABLE_CYSLYN=OFF` par défaut, auto-activable quand `../CySlyn/build/install` est prêt).
* [ ] Implémenter `tests/Measurements.cpp` (coût µs/frame pour 256 actions + 4 joueurs + preuve **0 alloc**), `scripts/build.py`, `scripts/validate.py`, `scripts/build_android.py`, les 4 exemples et `docs/ConsumerHandoff.md`.

---

## 6. Consignes Opérationnelles pour l'Agent d'Implémentation

1. **SDL3 strictement privé** : `CyPylor::Core` reste 100 % sans SDL3 ; `CyPylor::Sdl3Devices` garde `<SDL3/...>` strictement interne dans `src/backends/sdl3/`.
2. **Cohabitation sans conflit avec `CySlyn`** : ne jamais appeler `SDL_Quit()` global (uniquement `SDL_QuitSubSystem`), et supporter le mode `pollOnly` quand une fenêtre `CySlyn` pompe déjà les événements SDL3.
3. **Zéro allocation par frame** dans `InputSystem::update(dt)` après initialisation (vérifié automatiquement dans les tests).
4. **Avancer jalon par jalon** : compiler sans warnings critiques (`/W4` / `-Wall -Wextra`) et passer 100 % des tests avant de passer au jalon suivant.

---

## 7. Statut d'exécution (2026-11-28)

| Jalon | Statut | Validation |
| --- | --- | --- |
| 0 — Socle, types, scancodes HID, `VirtualDeviceBackend` | ✅ | `cypylor_contracts` (546 vérifications) |
| 1 — Enhanced Input, multi-touch, rebinding, replay | ✅ | `cypylor_enhanced_input`, `cypylor_multiplayer_touch`, `cypylor_rebinding`, `cypylor_replay_determinism` (5 000 ticks bit-exacts, 0 allocation dans `update()`) |
| 2 — Backend privé SDL3 (`CyPylor::Sdl3Devices`) | ✅ | `cypylor_sdl3_virtual_gamepad` (`SDL_AttachVirtualJoystick`, DualSense + HOTAS virtuels, `pollOnly`) |
| 3 — Pont CySlyn, benchmarks, multiplateforme, handoff | ✅ (pont CySlyn `OFF` : CySlyn pas encore publié) | `cypylor_cyslyn_bridge`, `cypylor_measurements`, `scripts/validate.py`, Android arm64 (Quest 3), `docs/ConsumerHandoff.md` |

| Suite — Linux + CI | ✅ | WSL2 Ubuntu 24.04 / GCC 13.3 (`validate.py` + ASan/UBSan), `.github/workflows/ci.yml` (Windows / Linux / macOS) |
| Suite — `CyPylor::OpenXr` | ✅ (casque réel à faire) | `cypylor_openxr_input` (faux runtime OpenXR), MSVC + GCC ASan |

Détails : [Validation.md](Validation.md).
