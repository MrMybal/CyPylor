---
id: overview
title: CyPylor
description: Turn device input into gameplay actions with the CyPylor C++20 library.
section: Manual
order: 0
revision: 4
next: installation
---

CyPylor 0.3.0 is the standalone Enhanced Input library of Cyngine. It evaluates
keyboard, mouse, controller, touch and XR input without owning a window. Use it in
a game loop, engine, editor or headless application.

## Choose your starting point {#getting-started}

- [Build and link the library](doc:installation#build).
- [Map an action](doc:actions#first-action), then read its state each frame.
- [Connect hardware and players](doc:devices#backends).
- [Offer rebinding](doc:rebinding#capture) and [record a replay](doc:replay#record).
- [Integrate with an engine](doc:integration#frame-contract).
- [Find a public interface](doc:api#headers) or [resolve an input problem](doc:troubleshooting#silent-action).

## How input reaches gameplay {#flow}

```diagram
{"type":"flow","title":"One input frame","description":"Backends or the host queue events. The system evaluates mappings before gameplay reads action states.","nodes":[{"id":"events","label":"Device events","x":0,"y":0},{"id":"update","label":"InputSystem::update(dt)","x":260,"y":0},{"id":"game","label":"Action states → gameplay","x":520,"y":0}],"edges":[{"from":"events","to":"update"},{"from":"update","to":"game"}]}
```

Actions describe intent, such as Jump or Move. Mapping contexts associate those
actions with sources. Modifiers transform values; triggers decide when an action
starts, continues or completes. Each player has a context stack, so a menu can
consume a key before the underlying gameplay context receives it.

## Select a library target {#targets}

| Target | Use |
| --- | --- |
| `CyPylor::Core` | Device model, actions, gestures, rebinding, prompts, replay and virtual input; C++20 on CySkalyr (Cyngine's maths library) |
| `CyPylor::Sdl3Devices` | Optional hardware controller/HOTAS backend, with SDL3 linked privately |
| `CyPylor::CySlynBridge` | Optional forwarding adapter for a compatible CySlyn host |
| `CyPylor::CyPylor` | Core plus Sdl3Devices when available |

Public headers do not include SDL3; they include CySkalyr, whose types are part of
the API. Hardware capabilities vary by device and
platform. The XR interface needs an application-provided OpenXR adapter. See
[platform requirements](doc:installation#platforms) and [licensing](doc:licensing#components).

## Coordinates and units {#units}

CyPylor uses Cyngine's frame and units, the same in every Cyngine library: +X
forward, +Y right, +Z up, left-handed, one unit is one centimetre. Vectors and
rotations are CySkalyr's `cyskalyr::Vec2`, `cyskalyr::Vec3` and `cyskalyr::Quat`.
Backends convert once, at the device boundary:

| Value | Frame and unit |
| --- | --- |
| Gamepad gyroscope | rad/s about Cyngine's axes, left-handed rotation sense |
| Gamepad accelerometer | cm/s², gravity included (about +981 on Z when held flat) |
| XR poses | centimetres, relative to the XR reference space |
| Touch positions | normalized [0, 1], y down: screen coordinates, not world positions |

Elementary functions (`pow`, `exp`, `atan2`...) come from CySkalyr: they give the
same bits on every platform, so a replay recorded on one platform checks on another.
