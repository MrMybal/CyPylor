# Enhanced Input Guide

```cpp
#include <cypylor/CyPylor.h>
using namespace cypylor;
using namespace cypylor::literals;   // "Jump"_action, "OnFoot"_context
```

## 1. Actions

An action is a stable 64-bit id (FNV-1a of its name, `constexpr`) plus a value type.

```cpp
InputSystem input;
input.registerAction(InputActionDesc::make("Move", ValueType::Axis2D).accumulate(Accumulation::Cumulative));
input.registerAction(InputActionDesc::make("Jump", ValueType::Bool));
input.registerAction(InputActionDesc::make("Charge", ValueType::Axis1D)
                         .modifier(Modifier::deadZone(0.1f, 1.0f))   // action-level modifier
                         .trigger(Trigger::hold(0.5f)));             // action-level trigger
```

| Value type | Components | Typical sources |
| --- | --- | --- |
| `Bool` | `x` ∈ {0, 1} | keys, buttons, hats, taps |
| `Axis1D` | `x` | triggers, wheel, throttles, pinch |
| `Axis2D` | `x, y` | sticks, mouse delta, WASD composites, drag |
| `Axis3D` | `x, y, z` | gyro, accelerometer, XR positions |

Options: `consume(bool)` (default `true`), `accumulate(HighestAbsolute | Cumulative)`.

## 2. Mapping contexts

```cpp
MappingContext onFoot("OnFoot");
onFoot.map("Move"_action, InputSource::key(KeyCode::W)).modifier(Modifier::swizzleAxes());   // +Y
onFoot.map("Move"_action, InputSource::key(KeyCode::S)).modifier(Modifier::swizzleAxes()).modifier(Modifier::negate());
onFoot.map("Move"_action, InputSource::key(KeyCode::D));
onFoot.map("Move"_action, InputSource::key(KeyCode::A)).modifier(Modifier::negate());
onFoot.map("Move"_action, InputSource::gamepadStick(GamepadStick::Left)).modifier(Modifier::deadZone(0.2f, 1.0f));
onFoot.map("Jump"_action, InputSource::key(KeyCode::Space)).trigger(Trigger::pressed());

MappingContext vehicle("Vehicle");
vehicle.map("Throttle"_action, InputSource::key(KeyCode::W));   // swallows W while active

input.addMappingContext(onFoot, 0);        // player 0, priority 0
input.addMappingContext(vehicle, 10);      // higher priority wins, consumes W
input.removeMappingContext("Vehicle"_context);
```

* Contexts are referenced (must outlive their registration). Editing a context (`map`, `unmap`,
  `setSource`) is picked up automatically at the next `update()`.
* `addMappingContext(ctx, priority, player)` — players 0..7 each have their own stack.

## 3. Sources

`InputSource` is a 4-byte descriptor resolved against every device assigned to the player:
`key`, `mouseButton`, `mouseAxis`, `mouseDelta`, `mouseWheel`, `gamepadButton`,
`gamepadAxis(axis, AxisHalf)`, `gamepadStick`, `gamepadGyro`, `gamepadAccelerometer`,
`gamepadTouchpad`, `joystickAxis(i, AxisHalf)`, `joystickButton(i)`, `joystickHat(i, mask)`,
`gesture(GestureType)`, `touchPosition`, `xrAxis`, `xrThumbstick`, `xrButton`, `xrPosition`.

Conventions: stick **+Y is up**; mouse delta and touch use screen space (+Y down); triggers are
[0, 1]; `AxisHalf::Positive/Negative` splits an axis (throttle forward / reverse).

## 4. Modifiers

| Modifier | Effect |
| --- | --- |
| `deadZone(lower, upper, Axial / Radial / UnscaledRadial)` | dead zone with rescale |
| `negate(x, y, z)` | sign flip per component |
| `swizzleAxes(YXZ / ZYX / XZY / YZX / ZXY)` | reorders components |
| `scale` / `sensitivity(x, y, z)` | multiplier |
| `responseCurve(ex, ey, ez)` | `sign(v)·|v|^e` |
| `smooth(tau)` | exponential smoothing (stateful, deterministic) |
| `scaleByDeltaTime()` | `v *= dt` |
| `clamp(min, max)` | per component |

Order: source → coerce to the action type → binding modifiers → binding triggers → accumulate →
action modifiers → action triggers.

## 5. Triggers

| Trigger | Kind | Behaviour |
| --- | --- | --- |
| `down(th)` | explicit | Triggered while actuated |
| `pressed(th)` / `released(th)` | explicit | one Triggered frame on press / release |
| `hold(t, oneShot)` | explicit | Ongoing, then Triggered after `t` s |
| `holdAndRelease(t)` | explicit | Triggered on release after ≥ `t` s |
| `tap(t)` | explicit | Triggered on release within `t` s |
| `doubleTap(tap, gap)` | explicit | Triggered on the second press |
| `pulse(interval, onStart, limit)` | explicit | Triggered every `interval` s while held |
| `chord(action)` | implicit | requires `action` Triggered |
| `chordBlocker(action)` | blocker | forbids while `action` Triggered |
| `combo(cancel).then(a).then(b, delay)…` | explicit | ordered sequence, ≤ 6 steps |

Without explicit trigger, any non-zero value triggers. Chord / combo dependencies are evaluated
first automatically (dependency-depth ordering), whatever the declaration order.

```cpp
ctx.map("Interact"_action, InputSource::key(KeyCode::F)).trigger(Trigger::chordBlocker("Shift"_action));
ctx.map("Inspect"_action,  InputSource::key(KeyCode::F)).trigger(Trigger::chord("Shift"_action));
input.registerAction(InputActionDesc::make("Finisher", ValueType::Bool)
    .trigger(Trigger::combo("Dodge"_action).then("Light"_action).then("Light"_action, 0.4f).then("Heavy"_action, 0.4f)));
```

## 6. Frame loop and queries

```cpp
input.update(dt);                                        // fixed or variable step
if (input.isTriggered("Jump"_action)) { /* ... */ }
const InputValue move = input.actionValue("Move"_action, /*player*/ 0);
const ActionState& s = input.actionState("Charge"_action);
// s.started() / ongoing() / triggered() / completed() / canceled(), s.phase,
// s.elapsedSeconds, s.triggeredSeconds, s.justTriggered
```

## 7. Players, devices, gestures, XR

* `AutoAssignPolicy::GamepadPerPlayer` (default): keyboard / mouse / touch / XR / HOTAS → player
  0, each gamepad → the lowest player without a gamepad. `assignDevice(device, player)` is queued
  and recorded (replay-safe).
* `GestureRecognizer`: Tap, DoubleTap, LongPress, Swipe, Drag (Began / Changed / Ended), Pinch,
  Rotate — up to 10 fingers, thresholds in `InputSystemConfig::gestures`.
* XR: implement `IXrInputSource` on top of OpenXR (`xrSyncActions`, `xrGetActionState*`,
  `xrLocateSpace`) and `attachXrSource()`. `VirtualXrInputSource` covers tests.

## 8. Prompts

```cpp
PromptResolver prompts(input);
prompts.setKeyboardLayout(KeyboardLayout::Azerty);
const InputPrompt p = prompts.resolve(0, "Jump"_action);
// last device = DualSense -> p.label "Cross", p.iconId "ps_cross"
// last device = keyboard  -> "Space", "kbm_key_space"; Switch Pro -> "B", "switch_b"
```

Families: KeyboardMouse, Xbox, PlayStation, Nintendo, Steam, GenericGamepad, Hotas, Touch, Xr.
