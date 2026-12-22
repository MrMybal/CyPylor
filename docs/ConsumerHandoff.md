# CyPylor — Consumer Handoff (Cyngine, CyOrbe, Cyphys, CySlyn)

Contract of **CyPylor 0.4.0** for the libraries and the engine that consume it.
Everything below is validated by `python scripts/validate.py` (install + `find_package` consumer
test) unless marked *pending*.

## 1. Package

```cmake
# Standalone install: cmake --install build/<preset> --prefix build/install
find_package(CyPylor 0.2 CONFIG REQUIRED)       # CMAKE_PREFIX_PATH=<CyPylor>/build/install;<CySkalyr>;<CySokl>
target_link_libraries(app PRIVATE CyPylor::CyPylor)
```

| Target | When | Link |
| --- | --- | --- |
| `CyPylor::Core` | always | static; `CySkalyr::CySkalyr` (public, static or shared, found by the package config through `find_dependency`; it finds CySokl) |
| `CyPylor::Sdl3Devices` | `CyPylor_HAS_SDL3_DEVICES` | static; SDL3 (`SDL3::SDL3-static`) is link-only, found by the package config (installed next to CyPylor when CyPylor built it) |
| `CyPylor::CySlynBridge` | `CyPylor_HAS_CYSLYN_BRIDGE` (opt-in) | static + `CySlyn::Core` |
| `CyPylor::OpenXr` | `CyPylor_HAS_OPENXR` (opt-in, `CYPYLOR_ENABLE_OPENXR=ON`) | static; OpenXR headers were build-time only, no loader linked, nothing to find |
| `CyPylor::CyPylor` | always | Core + Sdl3Devices / OpenXr when present |

Installed layout (`build/install`):

```text
include/cypylor/...                         public headers (no SDL3 include anywhere)
lib/cypylor_core.lib, cypylor_sdl3_devices.lib, SDL3-static.lib
lib/cmake/CyPylor/CyPylorConfig.cmake, CyPylorConfigVersion.cmake, CyPylorTargets*.cmake
cmake/SDL3Config.cmake ...                  SDL3 package (MSVC layout) when CyPylor built SDL3
share/doc/CyPylor/LICENSE, Licensing.md, licenses/SDL3-zlib.txt
share/doc/CyPylor/Documentation/{Documentation.html,DocAI.md,DocData/}
```

Compatibility: `SameMajorVersion`. Follows the latest CySkalyr and CySokl (validated with CySkalyr 0.12.0 and CySokl 0.4.0; the installed package asks for the CySkalyr `MAJOR.MINOR` it was built with); use one
copy of each per process (with their shared libraries on Windows, their DLLs next to the executable). Compile definitions exported: `CYPYLOR_HAS_SDL3_DEVICES=1`
(via `Sdl3Devices`), `CYPYLOR_HAS_CYSLYN=1` (via `CySlynBridge`).

### Super-build (Cyngine)

```cmake
add_subdirectory(CySlyn)    # FIRST: creates SDL3::SDL3-static with video enabled
add_subdirectory(CyPylor)   # reuses SDL3::SDL3-static (Sdl3Provider step 1): zero duplicate
```

As a subproject, `CYPYLOR_INSTALL` and `CYPYLOR_SDL3_INPUT_ONLY` default to OFF. If CyPylor is
added before CySlyn, it builds SDL3 itself; set `-DCYPYLOR_SDL3_INPUT_ONLY=OFF` in that case so
the shared SDL3 keeps its video subsystem.

## 2. Frame, units and maths

* Cyngine's frame and units, as in every Cyngine library: +X forward, +Y right, +Z up,
  left-handed, 1 unit = 1 cm. Vectors and rotations are `cyskalyr::Vec2`, `cyskalyr::Vec3`,
  `cyskalyr::Quat` (no CyPylor alias).
* Converted once, in the backends: gamepad gyroscope in rad/s about Cyngine's axes (left-handed
  rotation sense), accelerometer in cm/s² (about +981 on Z at rest), OpenXR poses in cm in
  Cyngine's frame relative to the reference space (f32: a tracking space, not a world position).
  Touch positions stay normalized screen coordinates (y down).
* Elementary functions come from CySkalyr (exact, the same bits on every platform): action
  values, state hashes and replays match across Windows, Linux and Android
  (`cypylor_fingerprints` freezes them).

## 3. Threading and frame contract

* Single-threaded API: `push*()`, `update()`, queries and context edits on the same thread
  (the game / input thread). Backends are polled from `update()`.
* `update(dt)` performs **zero heap allocation** after setup. Setup = registering actions,
  adding contexts and backends, reserving the recorder. Capacities: `InputSystemConfig`
  (512 actions, 2 048 bindings per player, 16 contexts per player, 32 devices, 4 096 queued
  events by default).
* Fixed-step friendly; all timers use the `dt` passed to `update()`.
* Cost reference: ~124 µs per `update()` for 256 actions × 4 players (3 200 bindings), MSVC
  Release; ~165 µs on Meta Quest 3.

## 4. Cyngine (engine integration)

```cpp
struct EngineInput {
    cypylor::InputSystem input;
    cypylor::Sdl3DeviceBackend pads{{.pollOnly = true, .updateJoysticks = false, .discardDeviceEvents = true}}; // CySlyn pumps SDL
    cypylor::bridge::CySlynBridge window{input};
    cypylor::PromptResolver prompts{input};

    EngineInput() { input.addBackend(pads); }

    void frame(double fixedDt) {
        // (CySlyn already pumped events this frame and forwarded them to `window`)
        input.update(static_cast<float>(fixedDt));
    }
};
```

* Register game actions once at boot; push/pop `MappingContext`s on game-state changes (menus,
  vehicles, cinematics). Contexts must outlive their registration.
* UI: `prompts.resolve(player, action)` → `label` / `iconId` (`xbox_a`, `ps_cross`,
  `switch_b`, `kbm_key_space`, `hotas_button_5`…); refresh when `prompts.activeFamily(player)`
  changes. Keyboard layout: `prompts.setKeyboardLayout(KeyboardLayout::Azerty)`.
* Options menu: `beginCapture()` → `captureStatus()` → `Rebinder::rebind(..., ConflictPolicy::Swap, ...)`
  → persist the `BindingProfile` with `TextBindingCodec` / `BinaryBindingCodec` (or a future
  CyKive codec implementing `IBindingCodec`). At boot: decode, then `profile.applyTo(context)`.
* Haptics: `playRumble`, `playTriggerRumble`, `setLightColor`, `setAdaptiveTriggers` per player;
  check `Status` (`Unsupported` = hardware lacks it).
* Local multiplayer: one context stack per player (0..7), `AutoAssignPolicy::GamepadPerPlayer`
  by default, `assignDevice()` for a "press A to join" screen.

### XR (CyVR / Quest)

```cpp
cypylor::OpenXrInputSource xrInput;                    // CyPylor::OpenXr
xrInput.initialize({xrHandleValue(instance), xrHandleValue(session), xrHandleValue(stage),
                    reinterpret_cast<cypylor::OpenXrHandles::VoidFunction>(xrGetInstanceProcAddr)});
input.attachXrSource(xrInput);
// per frame, after xrWaitFrame: xrInput.beginFrame(frameState.predictedDisplayTime); input.update(dt);
```

The application keeps ownership of the OpenXR instance, session, loader and event loop. If it has
its own action sets, set `OpenXrInputConfig::attachToSession = false` / `syncActions = false` and
attach / sync `xrInput.actionSet()` together with them. Details:
[GamepadHapticsAndHotas.md](GamepadHapticsAndHotas.md#xr-openxr--cyvr_ui).

## 5. CySlyn (window library) — bridge contract

`CyPylor::CySlynBridge` keeps its event-forwarding interface independent of CySlyn.
`CYPYLOR_ENABLE_CYSLYN` stays **OFF** by default; enabling the target requires a
compatible `CySlyn::Core` installation. The bridge sources are validated by
`tests/CySlynBridgeRegression.cpp` without CySlyn. The CySlyn side maps each of its events to one
call (USB HID scancodes are shared, so keys need no table):

```cpp
// in CySlyn's event loop (SDL3-based), per event:
case Key:          bridge.onKey(e.scancode, e.down, e.repeat); break;     // HID usage == KeyCode
case MouseMotion:  bridge.onMouseMotion(e.x, e.y, e.dx, e.dy); break;    // window pixels
case MouseButton:  bridge.onMouseButton(e.button, e.down); break;        // 1 = left (SDL numbering)
case MouseWheel:   bridge.onMouseWheel(e.wheelX, e.wheelY); break;
case Touch:        bridge.onTouch(phase, e.fingerId, e.x, e.y, e.pressure); break; // normalized
case FocusGained:  bridge.onFocusChanged(true); break;
case FocusLost:    bridge.onFocusChanged(false); break;                  // releases held keys, stops rumble
```

Requirements on CySlyn:

1. Export `CySlyn::Core` and `SDL3::SDL3-static` through `find_package(CySlyn CONFIG)` (install
   prefix `CySlyn/build/install` is auto-detected by CyPylor).
2. Initialize SDL with `SDL_INIT_VIDEO | SDL_INIT_EVENTS` and never call `SDL_Quit()` while
   CyPylor's backend is alive (CyPylor itself only uses `SDL_InitSubSystem` /
   `SDL_QuitSubSystem`).
3. Keep controller events enabled (default): CyPylor's hot-plug watch relies on
   `SDL_EVENT_JOYSTICK_ADDED / REMOVED` being pushed to the queue. CySlyn may ignore them.

*Pending (CySlyn side):* once CySlyn ships, an optional `CySlynBridge::attach(cyslyn::EventQueue&)`
convenience can be added behind `CYPYLOR_HAS_CYSLYN`; enable with
`python scripts/build.py --preset windows-msvc-cyslyn`.

## 6. Cyphys (physics) — deterministic coupling

```cpp
cyphys::PhysicsWorld world(...);
cypylor::InputSystem input;            // same actions/contexts in live and replay runs
cypylor::InputRecorder recorder;
recorder.start(ticks, events);         // reserve up front
input.setRecorder(&recorder);

void fixedStep(float dt) {             // one loop, one dt
    input.update(dt);
    applyControls(world, input);       // forces / impulses from action states only
    world.step(dt);
}
```

* Replays: `InputPlayer player(recording); while (player.step(input)) { applyControls(world, input); world.step(dt); }`
  then `player.verified()`; `stateHash()` gives a per-tick checksum to combine with a physics
  state hash for divergence hunting.
* Build Cyphys with `CYPHYS_DETERMINISTIC=ON`; CyPylor builds with `-ffp-contract=off` /
  `/fp:precise`. Re-apply the same application calls (context switches) at the same ticks.
* `examples/DeterministicReplayDemo.cpp` shows the pattern with a stand-in body: live and replay
  positions are bit-identical.

## 7. CyOrbe (ECS) — integration pattern

CyPylor has no dependency on CyOrbe. Recommended wiring:

* One `InputSystem` resource owned by the world / engine (not per entity).
* An input system in the earliest phase (before gameplay), e.g.
  `world.addSystem("Input", Phase::...)` running `input.update(dt)` on the main thread, then
  copying the needed action states into components (`PlayerIntent { cyskalyr::Vec2 move; bool jump; }`)
  of the entities tagged with a `PlayerIndex` component (0..7).
* Gameplay systems read the components only, which keeps them parallel and replay-friendly
  (CyOrbe snapshots + CyPylor replays reproduce a session).
* Context switches (vehicle enter / exit) are issued from structural sync points, never from
  parallel jobs.

## 8. Data formats

| Format | Magic / header | Versioning | Integrity |
| --- | --- | --- | --- |
| Replay | `CYPR` u16 version | `kReplayFormatVersion = 2` (v1 refused: SDL / OpenXR axes, metres) | CRC-32 |
| Bindings (binary) | `CYPB` u16 version | `kBindingFormatVersion = 1` | CRC-32 |
| Bindings (text) | `cypylor-bindings 1` | same | parse validation |

Ids are FNV-1a 64 of the action / context names: stable across builds and platforms, usable
as `constexpr` (`"Jump"_action`).

## 9. Validation status for consumers

| Item | Status |
| --- | --- |
| Core + tests, MSVC `/W4 /WX` | ✅ |
| Sdl3Devices (SDL3 3.4 tag `release-3.4.20`) + virtual-joystick tests | ✅ |
| Install + `find_package(CyPylor CONFIG REQUIRED)` consumer | ✅ (see `docs/Validation.md`) |
| Android arm64 (NDK 27.2, Clang `-Werror`) | ✅ compile / link; headless suites run on Meta Quest 3 (Android 14) |
| Linux (Ubuntu 24.04 / WSL2, GCC 13.3 `-Werror`) | ✅ validate.py (Core only, full + measurements, examples, install, consumer) + ASan/UBSan |
| Shared CySkalyr / CySokl (DLL / `.so`), MSVC ASan on instrumented CySkalyr / CySokl | ✅ Windows and Linux |
| Same result bits on Windows, Linux and Android (`cypylor_fingerprints`) | ✅ |
| macOS | ⏳ preset provided, not executed; the CI workflow does not provide CySkalyr / CySokl yet |
| OpenXr adapter (fake runtime, MSVC + GCC ASan) | ✅; live headset run ⏳ (needs an XR application) |
| CySlynBridge against real CySlyn | ⏳ pending CySlyn release |
