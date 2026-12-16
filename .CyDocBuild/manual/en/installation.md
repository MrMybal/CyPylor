---
id: installation
title: Build and install
description: Build Core or the SDL3 backend and consume the installed CMake package.
section: Manual
parent: overview
order: 1
revision: 6
previous: overview
next: actions
---

## Requirements and platforms {#platforms}

Use CMake 3.24+, a C++20 compiler and Python 3 for the helper scripts. Core
requires **CySkalyr** (Cyngine's maths library) and **CySokl**, always at their latest
version (validated with CySkalyr 0.12.0 and CySokl 0.4.0). Windows
presets target Visual Studio 2022 x64. Linux/macOS presets use Ninja with GCC or
Clang. Android cross-compilation requires the Android NDK and its CMake toolchain.
Linux/macOS presets are supplied; those platforms still require target validation.
Android hardware input requires an APK with SDLActivity; a standalone shell process
does not supply the Android SDL event environment.

## Build from source {#build}

```sh
git clone https://github.com/MrMybal/CyPylor.git
cd CyPylor
python scripts/build.py --preset windows-msvc-core --install
```

This builds Core without SDL3 and installs into `build/install`. The scripts take
the official CySkalyr and CySokl packages installed in `../CySkalyr/build` and
`../CySokl/build` (`install`, `install-linux`, `install-android-<abi>`, each with a
`-shared` twin) and refuse one older than the last commit of its repository; MSVC Debug
and the sanitizers get packages built into `build/deps` from that commit. Set
`CYSKALYR_PREFIX` and `CYSOKL_PREFIX` to use other prefixes. `--shared` links their shared libraries. To include
controllers, supply a local SDL3 source tree:

```sh
python scripts/build.py --sdl3-dir ../third_party/SDL3 --install
```

On Linux/macOS, use `--preset unix-release`. For a Core-only build there:

```sh
cmake --preset unix-release -DCYPYLOR_WITH_SDL3=OFF       "-DCMAKE_PREFIX_PATH=<CySkalyr prefix>;<CySokl prefix>"
cmake --build --preset unix-release
cmake --install build/unix-release --prefix build/install
```

SDL3 is never downloaded by CMake. Resolution order is an existing `SDL3::SDL3-static`
or `SDL3::SDL3` target, `CYPYLOR_SDL3_SOURCE_DIR`, `third_party/sdl3/`, then
`find_package(SDL3 CONFIG)`. Check CMake's summary: Sdl3Devices is built only when
SDL3 was found.

## Link your application {#consume}

```cmake
find_package(CyPylor 0.2 CONFIG REQUIRED)
target_link_libraries(game PRIVATE CyPylor::Core)
```

Configure your application with `-DCMAKE_PREFIX_PATH=<CyPylor>/build/install;<CySkalyr prefix>;<CySokl prefix>`:
the package finds CySkalyr itself unless the build already defines
`CySkalyr::CySkalyr`. Use a single copy of CySkalyr and CySokl per process; with
their shared libraries on Windows, ship their DLLs next to the executable.
Link `CyPylor::CyPylor` instead to use the optional backend when installed. The
package exports `CyPylor_HAS_SDL3_DEVICES` and `CyPylor_HAS_CYSLYN_BRIDGE`.

## Build options {#options}

| Option | Default | Purpose |
| --- | --- | --- |
| `CYPYLOR_WITH_SDL3` | ON | Enable SDL3 discovery and the optional backend |
| `CYPYLOR_SDL3_SOURCE_DIR` | Empty | Select a local SDL3 source tree |
| `CYPYLOR_SDL3_INPUT_ONLY` | ON for a standalone desktop build | Omit SDL3 video/audio/render/GPU; OFF on Android |
| `CYPYLOR_ENABLE_CYSLYN` | OFF | Enable the bridge target; requires `CySlyn::Core` |
| `CYPYLOR_BUILD_TESTS` / `CYPYLOR_BUILD_EXAMPLES` | OFF | Build regression executables / examples |
| `CYPYLOR_BUILD_MEASUREMENTS` | OFF | Build the timing executable |
| `CYPYLOR_WARNINGS_AS_ERRORS` | OFF | Treat project warnings as errors; ON in presets |
| `CYPYLOR_SANITIZE_ADDRESS` | OFF | AddressSanitizer, plus UBSan on GCC/Clang |
| `CYPYLOR_INSTALL` | ON at top level | Generate install/export rules |

Run `python scripts/build_android.py --ndk <NDK>` for arm64-v8a (API 28 by default,
the level of the CySkalyr and CySokl Android packages). Use
`--help` on any helper for its actual options. The installed manual lives under
`share/doc/CyPylor/Documentation/Documentation.html`; copy its whole directory
when redistributing it.
