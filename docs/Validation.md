# Validation

## One command

```powershell
python scripts/validate.py --measure
```

Steps (stops at the first failure):

1. `windows-msvc-core` — Core only, `CYPYLOR_WITH_SDL3=OFF`, all headless suites.
2. `windows-msvc-release` (+ measurements) — Core + Sdl3Devices + examples, every suite, the four
   examples run headless.
3. `cmake --install` into `build/install`.
4. `tests/consumer` configured with `find_package(CyPylor CONFIG REQUIRED)` against the install
   prefix, built and run (also initializes `Sdl3DeviceBackend` in `pollOnly` mode).

Linux / macOS: same script, `unix-release` preset (Ninja). Android: `python scripts/build_android.py`.

## Test suites

| Suite | Milestone | Covers |
| --- | --- | --- |
| `cypylor_contracts` | 0 | struct sizes / PODs, constexpr FNV-1a ids, CRC-32, USB HID scancodes == SDL, gamepad enums == SDL, DualSense packet vs SDL testcontroller blocks, device manager, virtual backend, **no SDL include in `include/cypylor/`** |
| `cypylor_enhanced_input` | 1 | phases, in-frame tap, WASD composites, accumulation, every modifier, every timed trigger, priorities + consumption, chords / blockers, combos, action-level triggers, live context edits, mouse / stick sources, **0 allocation over 2 000 updates**, backend lifetimes |
| `cypylor_multiplayer_touch` | 1 | 8 players, hot-plug, manual (recorded) assignment, haptic routing, tap / double tap / long press / swipe / drag / pinch / rotate, 10-finger limit, prompts per family + keyboard layouts, HOTAS (16 axes, 128 buttons, hats, half axes), gyro, XR source |
| `cypylor_rebinding` | 1 | capture (keyboard, filters, axis crossing, player filter, cancel, timeout), conflict policies, locked bindings, profiles, source text round-trip, text / binary codecs, corruption detection |
| `cypylor_replay_determinism` | 1 | 5 000 ticks multi-device session recorded → saved → loaded → replayed twice, **bit-exact hash at every tick**, tamper detection, **0 allocation while recording**, bounded recorder |
| `cypylor_sdl3_virtual_gamepad` | 2 | real `Sdl3DeviceBackend` with `SDL_AttachVirtualJoystick` (DualSense + HOTAS), haptics byte-exact, sensors, touchpad, `pollOnly` cohabitation, subsystem ref-counting, **0 C++ / 0 SDL allocation** |
| `cypylor_cyslyn_bridge` | 3 | HID forwarding, repeat filtering, focus loss release, mouse, 64-bit touch ids, 0 allocation |
| `cypylor_measurements` | 3 (opt-in) | µs/frame for 256 actions × 4 players + recorder, 0 allocation |

## Reference results (2026-11-28, MSVC Release, `/W4 /WX`)

| Suite | Checks |
| --- | --- |
| Contracts | 546 |
| EnhancedInputRegression | 165 |
| MultiPlayerAndTouchRegression | 126 |
| RebindingRegression | 118 |
| ReplayDeterminismRegression | 22 (5 000 ticks, 10 920 events) |
| Sdl3VirtualGamepadRegression | 90 |
| CySlynBridgeRegression | 25 |
| Measurements | 4 |

Measurements (256 actions × 4 players, 3 200 flattened bindings, 10 000 frames):

| Mode | avg | p50 | p99 | allocations |
| --- | --- | --- | --- | --- |
| `update()` | ~127 µs | ~122 µs | ~189 µs | 0 |
| `update()` + recorder | ~161 µs | ~152 µs | ~315 µs | 0 |

Android arm64-v8a (NDK 27.2, Clang, `-Wall -Wextra -Wpedantic -Werror`, API 26): `CyPylor::Core`,
`CyPylor::Sdl3Devices` and the headless test executables compile and link with zero CyPylor
warning. Run on an **Android arm64 target** through `adb push` + `adb shell` in
`/data/local/tmp`: Contracts (215 checks, source-tree scan skipped on target), EnhancedInput (165,
0 allocation), MultiPlayerAndTouch (126), Rebinding (118), ReplayDeterminism (22, 5 000 ticks
bit-exact, 0 allocation) and CySlynBridge (25) all pass. The SDL3 virtual-joystick test is
desktop-only (SDL3 on Android runs inside an APK with SDLActivity).

## Warnings policy

All CyPylor targets build with `/W4 /permissive- /WX` (MSVC) or `-Wall -Wextra -Wpedantic -Werror`
(GCC / Clang) through `CYPYLOR_WARNINGS_AS_ERRORS=ON` (set by every preset). SDL3 sources are
compiled with SDL's own flags and are not part of this policy.
