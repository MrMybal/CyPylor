# Validation

## One command

```powershell
python scripts/validate.py --measure --asan --openxr-include <OpenXR>/include
```

CySkalyr and CySokl are always taken at their latest version, whatever it is (no minimum
version is checked). Release builds use the official packages installed next to their sources
(`../CySkalyr/build/install[-shared]`, `install-linux[-shared]`, `install-android-<abi>[-shared]`,
and the same in `../CySokl`); `scripts/_deps.py` refuses a package whose version is not the one
of the last commit of its repository. MSVC Debug and the sanitizers, which those packages cannot
serve, get packages built into `build/deps` from the last commit (`git archive HEAD`, never from a
working tree that may be half-way through a change); a new commit rebuilds them.
`CYSKALYR_PREFIX` / `CYSOKL_PREFIX` select other installed packages.

Steps (stops at the first failure):

1. `windows-msvc-core` — Core only, `CYPYLOR_WITH_SDL3=OFF`, all headless suites.
2. `windows-msvc-release` (+ measurements, + OpenXr) — Core + Sdl3Devices + examples, every
   suite, the four examples run headless; static CySkalyr / CySokl.
3. `windows-msvc-shared` — the same suites against the shared CySkalyr / CySokl (DLLs copied
   next to each executable). Skip with `--skip-shared`.
4. `--asan`: `windows-msvc-asan` (Debug, AddressSanitizer) on CySkalyr / CySokl built with ASan.
5. `cmake --install` into `build/install`.
6. `tests/consumer` configured with `find_package(CyPylor CONFIG REQUIRED)` against the install
   prefix and the CySkalyr / CySokl prefixes, built and run (also initializes
   `Sdl3DeviceBackend` in `pollOnly` mode).

Linux / macOS: same script, `unix-release`, `unix-shared` and `unix-asan` presets (Ninja).
Android: `python scripts/build_android.py`, then the test executables through `adb`.

## Test suites

| Suite | Milestone | Covers |
| --- | --- | --- |
| `cypylor_contracts` | 0 | struct sizes / PODs, constexpr FNV-1a ids, CRC-32, USB HID scancodes == SDL, gamepad enums == SDL, DualSense packet vs SDL testcontroller blocks, device manager, virtual backend, **no SDL include in `include/cypylor/`** (public headers include only CyPylor, CySkalyr and standard headers) |
| `cypylor_insight_follows_off` / `_on` | 0.4 | without `CYPYLOR_TRACE_ENABLED`, the trace follows `CYINSIGHTLIB_ENABLED` (`_on` with `CYPYLOR_TRACE=ON` only) |
| `cypylor_cyskalyr_link` | 0.2 | linked CySkalyr / CySokl versions equal the headers', one CySokl per process, strict floating-point environment (static and shared) |
| `cypylor_enhanced_input` | 1 | phases, in-frame tap, WASD composites, accumulation, every modifier, every timed trigger, priorities + consumption, chords / blockers, combos, action-level triggers (**`Released`, `Tap`, `HoldAndRelease` as on a binding**), **let go and pressed again in one frame (every button kind, combos, taps)**, live context edits, **a context change leaves the other bindings' state alone**, mouse / stick sources, **mouse moves folded (20 000 moves, the key release kept)**, **0 allocation over 2 000 updates**, backend lifetimes, **modifier memo bit-identical to a fresh computation** |
| `cypylor_multiplayer_touch` | 1 | 8 players, hot-plug, manual (recorded) assignment, haptic routing, tap / double tap / long press / swipe / drag / pinch / rotate, 10-finger limit, **a drag always ends**, prompts per family + keyboard layouts, HOTAS (16 axes, 128 buttons, hats, half axes), gyro, XR source |
| `cypylor_rebinding` | 1 | capture (keyboard, filters, axis crossing, player filter, cancel, timeout), conflict policies, locked bindings, **a refused rebind changes nothing**, profiles, source text round-trip (**every key code and mouse button**), text / binary codecs, **unreadable lines ignored**, corruption detection |
| `cypylor_replay_determinism` | 1 | 5 000 ticks multi-device session recorded → saved → loaded → replayed twice, **bit-exact hash at every tick**, tamper detection, **0 allocation while recording**, bounded recorder, format version 1 refused with its message |
| `cypylor_fingerprints` | 0.2 | frozen FNV-1a digests of every result family (modifiers, haptics packets, binding / replay files, 6 000-tick session with gestures and XR, replay demo `body.x`): **the same bits on Windows, Linux and Android** |
| `cypylor_sdl3_virtual_gamepad` | 2 | real `Sdl3DeviceBackend` with `SDL_AttachVirtualJoystick` (DualSense + HOTAS), haptics byte-exact, sensors converted to Cyngine's frame (rad/s, cm/s²), touchpad, `pollOnly` cohabitation, **a press and a release (button or hat) between two polls still seen**, `discardDeviceEvents`, subsystem ref-counting, **0 C++ / 0 SDL allocation** |
| `cypylor_cyslyn_bridge` | 3 | HID forwarding, repeat filtering, focus loss release (**what was just pressed included**) and rumble stop, mouse, 64-bit touch ids, 0 allocation |
| `cypylor_openxr_input` | XR (opt-in) | `CyPylor::OpenXr` against a fake OpenXR runtime: entry points, action set / actions, bindings per profile (rejected profiles skipped), attach / sync, float / bool / vector2 / pose reads (converted to Cyngine's frame, cm), invalid tracking, inactive hand, **failed sync releases the controllers**, haptics defaults and clamp, cooperative modes, teardown, 0 allocation per frame |
| `cypylor_measurements` | 3 (opt-in) | µs/frame for 256 actions × 4 players + recorder, 0 allocation |

## Reference results (2026-12-16, CyPylor 0.4.0 on CySkalyr 0.12.0 `a1414a4` and CySokl 0.4.0 `13c1011`, MSVC Release and Clang 23.1.7 `clang-cl`, `/W4 /WX`)

CyPylor 0.4.0 changes the event stream (mouse moves folded, binding state kept across context
changes): `session.stateHash` and `format.replay.cypr` moved and the fingerprint session counts
19 combos instead of 20 (VERSION.md). Every other digest, the replay events and the demo's
`body.x` are unchanged. The installed CySkalyr 0.12.0 packages of `../CySkalyr/build` were built
against CySokl 0.3.1 and are refused by `cypylor_cyskalyr_link` next to CySokl 0.4.0: 0.4.0 was
validated on CySkalyr `a1414a4` rebuilt against CySokl 0.4.0 (`CYSKALYR_SOURCE_DIR`), until
CySkalyr reinstalls its packages. Windows (MSVC and Clang 23.1.7) and Linux (Clang 23.1.7) pass
every suite, static and shared.

| Suite | Checks |
| --- | --- |
| Contracts | 564 |
| InsightFollowsCyInsightLibRegression | 2 |
| CySkalyrLinkRegression | 6 |
| EnhancedInputRegression | 180 |
| MultiPlayerAndTouchRegression | 127 |
| RebindingRegression | 118 |
| ReplayDeterminismRegression | 26 (5 000 ticks, 10 526 events) |
| FingerprintRegression | 67 |
| Sdl3VirtualGamepadRegression | 116 |
| CySlynBridgeRegression | 25 |
| OpenXrInputRegression | 75 |
| Measurements | 4 |

The same suites pass against the shared CySkalyr / CySokl and under AddressSanitizer (Debug).

Measurements (256 actions × 4 players, 3 200 flattened bindings, 10 000 frames, idle machine,
CyPylor 0.2.0; `update()` has not changed since):

| Mode | avg | p50 | allocations |
| --- | --- | --- | --- |
| `update()` | ~125 µs | ~124 µs | 0 |
| `update()` + recorder | ~155 µs | ~153 µs | 0 |

Meta Quest 3 (arm64): `update()` p50 ~165 µs, with recorder ~223 µs.

Android arm64-v8a (NDK 27.2, Clang, `-Wall -Wextra -Wpedantic -Werror`, API 28): `CyPylor::Core`,
`CyPylor::Sdl3Devices` and the headless test executables compile and link with zero CyPylor
warning. Run on an **Android arm64 target** (Meta Quest 3) through `adb push` + `adb shell` in
`/data/local/tmp`: Contracts (215 checks, source-tree scan skipped on target), CySkalyrLink (6),
EnhancedInput (168, 0 allocation), MultiPlayerAndTouch (127), Rebinding (118), ReplayDeterminism
(26, 5 000 ticks bit-exact, 0 allocation), Fingerprints (67) and CySlynBridge (25) all pass. The
SDL3 virtual-joystick test is desktop-only (SDL3 on Android runs inside an APK with SDLActivity);
the OpenXr adapter was not rebuilt for Android in 0.2.0.

## Linux (Ubuntu 24.04 on WSL2, GCC 13.3, `-Wall -Wextra -Wpedantic -Werror`)

`python3 scripts/validate.py --preset unix-release --measure --asan --openxr-include <OpenXR>/include`
passes end to end: Core-only build (7 suites), full build with Sdl3Devices + OpenXr +
measurements (11 suites, including the SDL3 virtual-joystick test on Linux), the four examples,
`unix-shared` (10 suites against the shared CySkalyr / CySokl), `unix-asan` (ASan + UBSan, leak
detection, 10 suites on instrumented CySkalyr / CySokl), `cmake --install` and the `find_package`
consumer.

Linux measurements (same scenario, GCC 13.3 `-O3`, WSL2, noisy): `update()` p50 ~89-121 µs, 0
allocation. Every result family, including the replay demo's `body.x = 40.3553886` (bits
`42216beb`), gives the same bits as MSVC and Android (`cypylor_fingerprints`).

GCC found what MSVC / Clang accepted: an intentionally truncating `snprintf`
(`-Wformat-truncation`), a variable unused without SDL3, OpenXR's partial `{XR_TYPE_...}`
initializers (`-Wmissing-field-initializers`) and, under ASan, a use-after-scope in a test
fixture. All fixed. SDL3 on Linux is built with `SDL_UNIX_CONSOLE_BUILD=ON` in input-only mode
(no X11 / Wayland development packages needed).

## Continuous integration

`.github/workflows/ci.yml` runs `validate.py` (with OpenXR and measurements) on `windows-2022`,
`ubuntu-24.04` and `macos-14`, plus the ASan/UBSan job on Linux. SDL3 (`release-3.4.20`) and the
OpenXR headers (`release-1.1.49`) are checked out by the workflow next to the repository; CMake
itself still never downloads anything. macOS is covered only by this job (not run locally).
The workflow does not provide CySkalyr / CySokl yet: until it does, its jobs cannot configure
CyPylor 0.2.

## Warnings policy

All CyPylor targets build with `/W4 /permissive- /WX` (MSVC) or `-Wall -Wextra -Wpedantic -Werror`
(GCC / Clang) through `CYPYLOR_WARNINGS_AS_ERRORS=ON` (set by every preset). SDL3 sources are
compiled with SDL's own flags and are not part of this policy.
