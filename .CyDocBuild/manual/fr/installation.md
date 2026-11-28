---
id: installation
title: Compiler et installer
description: Compilez Core ou le backend SDL3 et utilisez le paquet CMake installé.
section: Manuel
parent: overview
order: 1
sourceRevision: 1
previous: overview
next: actions
---

## Prérequis et plateformes {#platforms}

Utilisez CMake 3.24+, un compilateur C++20 et Python 3 pour les scripts d'aide.
Les presets Windows ciblent Visual Studio 2022 x64. Ceux de Linux/macOS utilisent
Ninja avec GCC ou Clang. La compilation croisée Android nécessite le NDK Android
et sa chaîne CMake. Les presets Linux/macOS sont fournis ; ces plateformes doivent
encore être validées sur cible. Les entrées matérielles Android nécessitent un APK
avec SDLActivity ; un processus lancé dans un shell ne fournit pas l'environnement
d'événements SDL Android.

## Compiler depuis les sources {#build}

```sh
git clone https://github.com/MrMybal/CyPylor.git
cd CyPylor
python scripts/build.py --preset windows-msvc-core --install
```

Cette commande compile Core sans SDL3 et installe dans `build/install`. Pour
inclure les manettes, fournissez un arbre de sources SDL3 local :

```sh
python scripts/build.py --sdl3-dir ../third_party/SDL3 --install
```

Sous Linux/macOS, utilisez `--preset unix-release`. Pour y compiler Core seul :

```sh
cmake --preset unix-release -DCYPYLOR_WITH_SDL3=OFF
cmake --build --preset unix-release
cmake --install build/unix-release --prefix build/install
```

CMake ne télécharge jamais SDL3. L'ordre de résolution est : cible existante
`SDL3::SDL3-static` ou `SDL3::SDL3`, `CYPYLOR_SDL3_SOURCE_DIR`, `third_party/sdl3/`,
puis `find_package(SDL3 CONFIG)`. Consultez le récapitulatif CMake : Sdl3Devices
n'est construit que si SDL3 a été trouvé.

## Lier votre application {#consume}

```cmake
find_package(CyPylor 0.1 CONFIG REQUIRED)
target_link_libraries(game PRIVATE CyPylor::Core)
```

Configurez votre application avec `-DCMAKE_PREFIX_PATH=<CyPylor>/build/install`.
Liez plutôt `CyPylor::CyPylor` pour utiliser le backend optionnel lorsqu'il est
installé. Le paquet exporte `CyPylor_HAS_SDL3_DEVICES` et `CyPylor_HAS_CYSLYN_BRIDGE`.

## Options de compilation {#options}

| Option | Défaut | Rôle |
| --- | --- | --- |
| `CYPYLOR_WITH_SDL3` | ON | Activer la recherche de SDL3 et le backend optionnel |
| `CYPYLOR_SDL3_SOURCE_DIR` | Vide | Choisir un arbre de sources SDL3 local |
| `CYPYLOR_SDL3_INPUT_ONLY` | ON en compilation autonome de bureau | Omettre vidéo/audio/render/GPU de SDL3 ; OFF sur Android |
| `CYPYLOR_ENABLE_CYSLYN` | OFF | Activer la cible du bridge ; nécessite `CySlyn::Core` |
| `CYPYLOR_BUILD_TESTS` / `CYPYLOR_BUILD_EXAMPLES` | OFF | Compiler les exécutables de régression / exemples |
| `CYPYLOR_BUILD_MEASUREMENTS` | OFF | Compiler l'exécutable de mesure temporelle |
| `CYPYLOR_WARNINGS_AS_ERRORS` | OFF | Traiter les avertissements du projet en erreurs ; ON dans les presets |
| `CYPYLOR_SANITIZE_ADDRESS` | OFF | AddressSanitizer et UBSan sur GCC/Clang |
| `CYPYLOR_INSTALL` | ON au premier niveau | Générer les règles d'installation/export |

Exécutez `python scripts/build_android.py --ndk <NDK>` pour arm64-v8a. L'option
`--help` de chaque script donne ses options réelles. Le manuel installé se trouve
dans `share/doc/CyPylor/Documentation/Documentation.html` ; copiez son répertoire
complet lors de sa redistribution.
