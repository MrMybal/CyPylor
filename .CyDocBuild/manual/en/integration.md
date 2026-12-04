---
id: integration
title: Integrate with an engine
description: Respect frame ordering, lifetimes, capacities and shared SDL3 ownership.
section: Manual / Integration
parent: overview
order: 6
revision: 2
previous: replay
next: insight
---

## Frame and lifetime contract {#frame-contract}

Use the API on one game/input thread: event injection, context edits, update and
queries are not a concurrent producer/consumer API. Configure actions, contexts,
backends and recording storage before the frame loop. Each frame:

1. Pump the host window's events and forward them to CyPylor.
2. Call `input.update(dt)`; this polls attached backends and XR too.
3. Read action states for gameplay and UI.
4. Advance gameplay/physics using those states.

Contexts must outlive their registration. Remove them before destroying them.
Detach a recorder before its destruction. Backends detach when destroyed; the
system shuts down attached backends when it is destroyed first. Keep the host's
SDL lifetime compatible with every SDL consumer.

## Reserve for the workload {#capacity}

| `InputSystemConfig` field | Default |
| --- | --- |
| `eventQueueCapacity` | 4096 |
| `maxDevices` | 32 |
| `maxActions` | 512 |
| `maxBindingsPerPlayer` | 2048 |
| `maxContextsPerPlayer` | 16 |
| `maxBackends` | 8 |

Choose capacities at construction. Check setup `Status` values, monitor
`stats().droppedEvents`, and reserve recorder storage separately. The steady-state
action update uses preallocated storage. Hardware discovery and external host
code have their own allocation behavior; do not treat hot-plug setup as a
guarantee about arbitrary third-party code.

## Share SDL3 with CySlyn {#cyslyn}

In a super-build, add CySlyn before CyPylor so an existing `SDL3::SDL3-static`
target is reused. As a subproject, CyPylor defaults `CYPYLOR_INSTALL` and
`CYPYLOR_SDL3_INPUT_ONLY` to OFF. If CyPylor creates SDL3 first for a windowed
host, set `CYPYLOR_SDL3_INPUT_ONLY=OFF` explicitly.

`bridge::CySlynBridge` forwards keys, mouse movement/buttons/wheel, touch and focus
changes. Its `onFocusChanged(false)` releases held inputs. Match the host's event
values to the adapter's public contracts, including HID keyboard scancodes and
normalized touch coordinates. The optional CMake target requires a compatible
`CySlyn::Core` installation. Event-queue attachment is application wiring; no
automatic `attach(cyslyn::EventQueue&)` helper is provided.

## ECS and simulation integration {#ecs}

For CyOrbe or another ECS, own one `InputSystem` per world/engine rather than per
entity. Update it before gameplay and copy selected action values into player
intent components. Parallel gameplay jobs can read those components; perform
context edits on the input thread. Use the same player index in device assignment,
context registration and action queries.

For Cyphys or another physics engine, follow the [fixed-step replay contract](doc:replay#simulation).
CyPylor has no dependency on CyOrbe or Cyphys. Stable action IDs can be used in
application data, but the application is responsible for migration when it
renames an action or context.
