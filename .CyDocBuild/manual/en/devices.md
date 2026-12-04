---
id: devices
title: Devices, players and haptics
description: Connect SDL3 hardware, assign players, read gestures and resolve UI prompts.
section: Manual / Input
parent: actions
order: 3
revision: 3
previous: actions
next: rebinding
---

## Attach a backend {#backends}

Core accepts events through `pushKey()`, `pushMouseMotion()` and other `push*()`
helpers. It creates built-in keyboard/mouse/touch/XR devices by default.
`VirtualDeviceBackend` provides scripted devices. For real controllers, link
Sdl3Devices and attach its backend:

```cpp
#include <cypylor/CyPylor.h>
#include <cypylor/backends/Sdl3Devices.h>
using namespace cypylor;

InputSystem input;
Sdl3DeviceBackend hardware;
// Check the returned Status before entering the frame loop.
Status attached = input.addBackend(hardware);
```

The SDL3 backend polls controllers and joysticks; it does not supply window
keyboard/mouse events. Forward those from the host or a window adapter. Inspect
`DeviceInfo` capability bits before exposing hardware-dependent controls.

When the host already pumps SDL3, use `Sdl3BackendConfig{.pollOnly = true,
.updateJoysticks = false}`. In this mode CyPylor observes hot-plug events without
consuming the host's window event queue. Add `.discardDeviceEvents = true` when
nobody else reads the controller events the host gives back to SDL: CyPylor then
drops them from the queue after each poll, as in standalone mode. Keep SDL3 alive until attached backends
have shut down. CyPylor uses reference-counted subsystem initialization, never
`SDL_Quit()`.

## Assign players and choose prompts {#players}

Player indices run from 0 to 7. `AutoAssignPolicy::GamepadPerPlayer` assigns each
gamepad to the lowest player without one. Keyboard, mouse, touch, XR and HOTAS
default to player 0. Use `assignDevice(device, player)` for a join screen; the
assignment is queued and becomes part of a recording. Register mapping contexts
for each player that should use them.

```cpp
PromptResolver prompts(input);
prompts.setKeyboardLayout(KeyboardLayout::Azerty);
const InputPrompt prompt = prompts.resolve(0, "Jump"_action);
// Use prompt.label and prompt.iconId in the application's UI.
```

This fragment also needs `using namespace cypylor::literals;`. Families include
KeyboardMouse, Xbox, PlayStation, Nintendo, Steam, GenericGamepad, Hotas, Touch and
Xr. The application supplies icon assets for the returned IDs.

## Haptics and HOTAS {#haptics}

Rumble, trigger rumble, LEDs, sensors and DualSense adaptive triggers are routed
to the player's last active gamepad or joystick. Check each returned `Status`;
`Unsupported` means the requested capability is unavailable.

```cpp
Status effect = input.setAdaptiveTriggers(0,
    AdaptiveTriggerEffect::feedback(0.2f, 0.5f),
    AdaptiveTriggerEffect::weapon(0.3f, 0.6f, 1.0f));
```

Joystick sources support up to 16 axes, 128 buttons and four POV hats. Half axes
split a bidirectional throttle into independent positive/negative controls.
Gamepad sources expose gyro, accelerometer and touchpad fingers when supported.
The gyroscope reads rad/s and the accelerometer cm/s², both in
[Cyngine's frame](doc:overview#units).
`GamepadHapticsAndHotas.cpp` demonstrates discovery and haptic requests.

## Touch and XR {#touch-xr}

Touch recognition supports up to ten fingers: tap, double tap, long press, swipe,
drag, pinch and rotate. Inject normalized coordinates through `pushTouch()`;
adjust thresholds through `InputSystemConfig::gestures`. Read `gestures()` or map
gesture sources to actions.

Implement `IXrInputSource` over the application's OpenXR runtime and call
`attachXrSource()`. The interface supplies controller poses, buttons, axes and
haptic requests, with poses in centimetres in [Cyngine's frame](doc:overview#units)
relative to the XR reference space. `VirtualXrInputSource` is available for synthetic
input; CyPylor does not create an OpenXR instance or session.
