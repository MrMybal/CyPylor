---
id: api
title: Public API reference
description: Find public headers, common signatures and error-handling contracts.
section: Reference
parent: overview
order: 7
revision: 2
kind: api
previous: integration
next: troubleshooting
---

## Headers and responsibilities {#headers}

All names are in `cypylor`, with ID literals in `cypylor::literals`. Vectors and
rotations in the API are CySkalyr's (`cyskalyr::Vec2`, `cyskalyr::Vec3`,
`cyskalyr::Quat`), with no CyPylor alias.
`<cypylor/CyPylor.h>` is the Core umbrella. Include optional backend/bridge
headers explicitly.

| Include under `cypylor/` | Public interfaces |
| --- | --- |
| `engine/InputSystem.h` | `InputSystem`, `InputSystemConfig`, frame queries and event injection |
| `actions/InputAction.h` | `InputActionDesc`, value types, phases and accumulation |
| `actions/MappingContext.h` | `MappingContext`, bindings and fluent configuration |
| `actions/InputSource.h` | Keyboard, mouse, gamepad, joystick, gesture and XR sources |
| `actions/Modifiers.h`, `actions/Triggers.h` | Value transforms and activation conditions |
| `actions/Rebinding.h` | Capture options, conflicts, profiles and codecs |
| `actions/PromptResolver.h` | UI labels and icon identifiers |
| `devices/DeviceBackend.h` | `IDeviceBackend`, `IInputSink`, raw events and device information |
| `devices/VirtualDeviceBackend.h` | Synthetic device producer |
| `devices/Touch.h`, `devices/XrInputSource.h` | Gestures and application-provided XR input |
| `devices/Haptics.h` | Rumble requests, LED colors and adaptive trigger effects |
| `replay/InputRecorder.h`, `replay/InputPlayer.h` | Recording, storage and replay verification |
| `backends/Sdl3Devices.h` | `Sdl3DeviceBackend`, `Sdl3BackendConfig` |
| `bridge/CySlynBridge.h` | `bridge::CySlynBridge` event forwarding |
| `core/Status.h`, `core/Version.h`, `core/Hash.h` | Status results, version constants and stable hashes |

## Common InputSystem signatures {#system}

```cpp
Status registerAction(const InputActionDesc& desc);
Status addMappingContext(const MappingContext& context,
                         std::int32_t priority, PlayerIndex player = 0);
Status removeMappingContext(ContextId context, PlayerIndex player = 0);
Status addBackend(IDeviceBackend& backend);
void update(float dt) noexcept;
const ActionState& actionState(ActionId action, PlayerIndex player = 0) const noexcept;
InputValue actionValue(ActionId action, PlayerIndex player = 0) const noexcept;
bool isTriggered(ActionId action, PlayerIndex player = 0) const noexcept;
void setRecorder(InputRecorder* recorder) noexcept;
std::uint64_t stateHash() const noexcept;
```

These are member signatures, not a standalone class declaration. `desc` is the
action definition, `context` is a borrowed context, `priority` orders the stack,
and `player` selects one of eight players. `dt` is elapsed time in seconds.
Queries return the evaluated current-frame state/value; unknown actions or
players return a zero state. `setRecorder(nullptr)` detaches recording.

## Status and bounded operations {#status}

Use the boolean conversion to check a `Status`, then inspect its `code()` when
handling a specific error. Do not discard setup failures and continue as if a
backend or context had been registered. Capability-dependent calls may return
`Unsupported`. Rebinding may return `Conflict`; decoding can return
`ChecksumMismatch` or `VersionMismatch`.

Some APIs return a total count while writing at most the supplied span's capacity,
including `findBindings()` and conflict enumeration. A span is borrowed storage;
ensure its lifetime covers the call. Use the [capacity guide](doc:integration#capacity)
for construction limits and the [replay guide](doc:replay#play) for tick checks.

## Extension points {#extensions}

Implement `IDeviceBackend` to connect another hardware/event producer, `IXrInputSource`
to integrate an XR runtime, or `IBindingCodec` to persist another profile format.
Follow the public header contracts for initialization, polling and ownership.
These extension points do not require exposing SDL3 to Core consumers.
