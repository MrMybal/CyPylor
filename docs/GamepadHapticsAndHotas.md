# Gamepads, Haptics, HOTAS and XR

## CyPylor::Sdl3Devices

```cpp
#include <cypylor/backends/Sdl3Devices.h>   // SDL-free header (pImpl)

Sdl3DeviceBackend sdl;                      // standalone: CyPylor pumps a window-less SDL loop
input.addBackend(sdl);                      // SDL_InitSubSystem(GAMEPAD | JOYSTICK [| HAPTIC])
```

| Feature | SDL3 API used | CyPylor surface |
| --- | --- | --- |
| 1 500+ gamepads (Xbox, DualShock/DualSense, Switch Pro/Joy-Con, Steam, 8BitDo…) | `SDL_Gamepad` + mapping DB | `GamepadButton`, `GamepadAxis`, `ControllerFamily` |
| HOTAS / flight sticks / throttles / wheels / pedals | `SDL_Joystick` | 16 axes, 128 buttons, 4 POV hats, `JoystickKind` |
| Gyroscope / accelerometer | `SDL_SetGamepadSensorEnabled`, `SDL_GetGamepadSensorData` | `InputSource::gamepadGyro()` / `gamepadAccelerometer()` (Axis3D; rad/s and cm/s² in Cyngine's frame, converted from SDL's sensor frame) |
| Touchpad | `SDL_GetGamepadTouchpadFinger` | `InputSource::gamepadTouchpad(finger)` |
| Rumble | `SDL_RumbleGamepad` / `SDL_RumbleJoystick` | `InputSystem::playRumble(player, …)` |
| Impulse Triggers | `SDL_RumbleGamepadTriggers` | `playTriggerRumble` |
| Light bar / LED | `SDL_SetGamepadLED` | `setLightColor` |
| DualSense adaptive triggers | `SDL_SendJoystickEffect` (47-byte effect block) | `setAdaptiveTriggers(player, left, right)` |
| Hot-plug | `SDL_AddEventWatch` (JOYSTICK/GAMEPAD ADDED/REMOVED) | `DeviceConnected` / `DeviceDisconnected` |

Haptic calls are routed to the player's most recently used gamepad (else joystick) and return
`Unsupported` when the hardware lacks the feature (capability bits in `DeviceInfo`).

### Adaptive triggers

```cpp
input.setAdaptiveTriggers(0,
    AdaptiveTriggerEffect::feedback(0.2f, 0.5f),            // L2: resistance from 20 % travel
    AdaptiveTriggerEffect::weapon(0.3f, 0.6f, 1.0f));       // R2: gun "click" between 30 and 60 %
// also: AdaptiveTriggerEffect::vibration(start, hz, strength), ::off()
```

The packet is built in Core by `encodeDualSenseTriggerEffects()` (unit-tested headless) and
sent unchanged through `SDL_SendJoystickEffect`.

### Cohabitation with CySlyn (`pollOnly`)

When CySlyn owns the SDL3 event loop:

```cpp
Sdl3BackendConfig cfg;
cfg.pollOnly = true;          // never SDL_PumpEvents / SDL_PollEvent
cfg.updateJoysticks = true;   // SDL_UpdateJoysticks() each poll (false if CySlyn pumps right before)
cfg.discardDeviceEvents = true; // drop controller events from SDL's queue after each poll
Sdl3DeviceBackend sdl(cfg);
```

* Hot-plug comes from `SDL_AddEventWatch` — watchers observe events without removing them, so
  CySlyn still receives every window **and** controller event.
* Subsystems use reference-counted `SDL_InitSubSystem` / `SDL_QuitSubSystem`; CyPylor never
  calls `SDL_Quit()`. With `initSubsystems = false` the host initializes `SDL_INIT_GAMEPAD`.
* Inside Cyngine both libraries link the **same** `SDL3::SDL3-static` target
  (`Sdl3Provider.cmake` reuses an existing target).

### SDL3 resolution (no network)

1. existing `SDL3::SDL3-static` / `SDL3::SDL3` target (Cyngine super-build);
2. `CYPYLOR_SDL3_SOURCE_DIR` (e.g. `../third_party/SDL3`, set by the presets);
3. `third_party/sdl3/`;
4. `find_package(SDL3 CONFIG)`.

When CyPylor builds SDL3 itself as top-level project, `CYPYLOR_SDL3_INPUT_ONLY=ON` disables SDL3
video / audio / render / GPU / camera / dialog / tray (smaller build; no window-system code in
CyPylor binaries — this also avoided an antivirus heuristic false positive on the test binary).

### Headless validation

`tests/Sdl3VirtualGamepadRegression.cpp` drives the real backend with `SDL_AttachVirtualJoystick`:
a virtual DualSense (VID 054C / PID 0CE6: 6 axes, 26 buttons, touchpad, gyro + accel, rumble,
trigger rumble, LED and effect callbacks) and a virtual 16-axis / 128-button / 4-hat flight stick.
It checks hot-plug, mapping, axis conventions, sensors, touchpad, every haptic path byte-for-byte,
`pollOnly` (a host `SDL_EVENT_USER` and the controller events are still queued afterwards;
with `discardDeviceEvents` no controller event is left, the host's event is, and hot-plug is still
seen),
reference counting (`SDL_WasInit` balanced) and 0 C++ / 0 SDL allocations in steady state.
Physical devices are excluded with hints (HIDAPI, RawInput, WGI, XInput, DirectInput off).

## XR (OpenXR / CyVR_UI)

### CyPylor::OpenXr (opt-in)

`CyPylor::OpenXr` implements `IXrInputSource` on top of OpenXR actions. It uses the OpenXR
**headers only**, privately and at build time: every entry point is resolved through the
application's `xrGetInstanceProcAddr`, so CyPylor never links the OpenXR loader and its installed
package needs no OpenXR dependency. `include/cypylor/backends/OpenXrInput.h` contains no OpenXR
type (handles are passed as integers).

```powershell
cmake --preset windows-msvc-openxr          # headers from ../third_party/OpenXR/include
python scripts/validate.py --openxr-include ../third_party/OpenXR/include
```

Resolution of `openxr/openxr.h`: an existing `OpenXR::headers` target, `CYPYLOR_OPENXR_INCLUDE_DIR`,
`third_party/openxr/include/`, then `find_package(OpenXR CONFIG)`. Never downloaded.

```cpp
#include <cypylor/backends/OpenXrInput.h>

cypylor::OpenXrInputSource xrInput;
cypylor::OpenXrHandles h;
h.instance = cypylor::xrHandleValue(instance);
h.session = cypylor::xrHandleValue(session);
h.referenceSpace = cypylor::xrHandleValue(stageSpace);
h.getInstanceProcAddr = reinterpret_cast<cypylor::OpenXrHandles::VoidFunction>(xrGetInstanceProcAddr);
xrInput.initialize(h);                       // action set, 14 actions, bindings, pose spaces, attach
input.attachXrSource(xrInput);

// every frame, after xrWaitFrame:
xrInput.beginFrame(frameState.predictedDisplayTime);   // xrSyncActions + reads, allocation-free
input.update(dt);
// on XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED: xrInput.refreshInteractionProfile();
// before xrDestroySession: xrInput.shutdown();
```

| Action | Type | Touch (Quest) | Index | Simple |
| --- | --- | --- | --- | --- |
| trigger / squeeze | float | `trigger/value`, `squeeze/value` | same | `select/click` (trigger) |
| thumbstick / trackpad | vector2f | `thumbstick` | `thumbstick`, `trackpad` | — |
| primary / secondary | bool | X/Y (left), A/B (right) | A/B | — |
| menu | bool | left `menu/click` | — | `menu/click` |
| thumbstick / trackpad clicks, trigger / thumbstick touches | bool | yes | yes (no trackpad click) | — |
| grip_pose / aim_pose | pose | `grip/pose`, `aim/pose` | same | same |
| haptic | vibration | `output/haptic` | same | same |

* Profiles the runtime rejects are skipped (`acceptedProfiles()`); at least one must be accepted.
* `OpenXrInputConfig::attachToSession = false` / `syncActions = false` when the application attaches
  and syncs its own action sets together with `actionSet()` (`xrAttachSessionActionSets` can only
  be called once per session).
* Haptics: `applyHaptic` → `xrApplyHapticFeedback` (`durationNs <= 0` → `XR_MIN_HAPTIC_DURATION`,
  `frequencyHz = 0` → `XR_FREQUENCY_UNSPECIFIED`), `stopHaptic` → `xrStopHapticFeedback`.
* Poses are converted once from OpenXR's frame (right-handed, +Y up, -Z forward, metres) to
  Cyngine's (+X forward, +Y right, +Z up, left-handed, centimetres) with CySkalyr's
  `kOpenXrFrame`; `valid` requires both position and orientation valid bits.
* Validated by `tests/OpenXrInputRegression.cpp` against a fake runtime (no loader, no headset):
  resolution, bindings per profile, attach / sync, reads, haptics, cooperative modes, teardown and
  0 allocation per frame. A live run on a headset is still to be done inside an XR application.

### Custom sources

Any other XR stack can implement `IXrInputSource` directly (`pollState`, `applyHaptic`);
`VirtualXrInputSource` covers tests. XR state is converted into raw events (axes, buttons, poses),
so XR sessions record and replay like any other device.
