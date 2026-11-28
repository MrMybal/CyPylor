---
id: actions
title: Actions and mapping contexts
description: Map a first action, transform values and choose trigger semantics.
section: Manual / Input
parent: overview
order: 2
revision: 1
previous: installation
next: devices
---

## Map a first action {#first-action}

This complete headless example injects a Space press and verifies the Jump action.
Link it against `CyPylor::Core`.

```cpp
#include <cypylor/CyPylor.h>
using namespace cypylor;
using namespace cypylor::literals;

int main() {
    MappingContext onFoot("OnFoot");
    InputSystem input;
    if (!input.registerAction(InputActionDesc::make("Jump", ValueType::Bool))) return 1;
    onFoot.map("Jump"_action, InputSource::key(KeyCode::Space))
          .trigger(Trigger::pressed());
    if (!input.addMappingContext(onFoot, 0)) return 1;
    input.pushKey(KeyCode::Space, true);
    input.update(1.0f / 60.0f);
    return input.isTriggered("Jump"_action) ? 0 : 1;
}
```

In an application, create actions and contexts during setup, forward device
events, call `update(dt)` once per frame, then query action states. Contexts are
referenced rather than copied: keep each context alive until it is removed.

## Values, contexts and consumption {#contexts}

`Bool` uses `x` as 0/1, `Axis1D` uses `x`, `Axis2D` uses `x,y`, and `Axis3D`
uses `x,y,z`. Action/context IDs are stable FNV-1a hashes, with `_action` and
`_context` literals. Build a keyboard composite from separate `InputSource::key()` bindings with
negate/swizzle modifiers and cumulative accumulation. Use
`InputSource::gamepadStick(GamepadStick::Left)` for a stick.

Add a context with `addMappingContext(context, priority, player)`. Higher priorities
are evaluated first. An action with `consumeInput` enabled blocks the same source
in lower contexts. Consumption defaults to true. Remove a context with
`removeMappingContext()`; edits to a registered context are picked up on the next
update. Choose `HighestAbsolute` or `Cumulative` accumulation for multiple bindings.

## Transform values {#modifiers}

| Modifier | Effect |
| --- | --- |
| `deadZone(lower, upper, type)` | Axial/radial dead zone with rescaling |
| `negate(x, y, z)` | Change selected component signs |
| `swizzleAxes(order)` | Reorder axes |
| `scale` / `sensitivity(x, y, z)` | Multiply components |
| `responseCurve(ex, ey, ez)` | Apply signed power curves |
| `smooth(tau)` | Deterministic exponential smoothing |
| `scaleByDeltaTime()` | Multiply by frame delta |
| `clamp(min, max)` | Bound component values |

Evaluation order is source → type coercion → binding modifiers → binding triggers
→ accumulation → action modifiers → action triggers.

## Choose triggers and read transitions {#triggers}

| Trigger | Activation |
| --- | --- |
| `down(th)` | While actuated |
| `pressed(th)` / `released(th)` | One frame on the corresponding edge |
| `hold(t, oneShot)` | After the hold duration |
| `holdAndRelease(t)` | Release after the hold duration |
| `tap(t)` / `doubleTap(tap, gap)` | Short release / second press |
| `pulse(interval, onStart, limit)` | Periodic activation while held |
| `chord(action)` | Require another triggered action; implicit trigger |
| `chordBlocker(action)` | Block when another action triggers |
| `combo(cancel).then(action, delay)` | Ordered sequence of up to six steps |

With no explicit trigger, nonzero actuation triggers the action. Explicit triggers
combine with OR; implicit requirements combine with AND; any active blocker vetoes
the result. Dependencies are evaluated before actions that use them.

`actionState()` exposes Started, Ongoing, Triggered, Completed and Canceled events,
timers and the current value. Use `isTriggered()`, `wasStarted()`, `wasCompleted()`
or `wasCanceled()` for simple queries. A missing action/player yields a zero state.

The repository examples `EnhancedInputOnFootAndShip.cpp` and
`CombosChordsAndRebinding.cpp` show context changes and compound triggers.
