---
id: troubleshooting
title: Troubleshooting
description: Diagnose silent actions, missing hardware, capture failures and divergent replays.
section: Reference
parent: overview
order: 8
revision: 6
previous: api
next: licensing
---

## An action stays at zero {#silent-action}

Check that `registerAction()` and `addMappingContext()` succeeded, then confirm
the same action ID and player are used in mappings and queries. Call `update()`
after injecting events and before reading actions. Check higher-priority contexts
for input consumption, implicit chord requirements and blockers. A capture in
progress mutes actions by default. For a pressed trigger, release before expecting
another activation.

Inject a key with `pushKey()` to separate mapping problems from hardware problems.
If that works, inspect the host's event forwarding. The SDL3 controller backend
does not forward window keyboard/mouse events.

## CMake does not find CySkalyr {#cyskalyr}

Add the CySkalyr and CySokl install prefixes to `CMAKE_PREFIX_PATH`, or set
`CYSKALYR_PREFIX` / `CYSOKL_PREFIX` for the helper scripts. CyPylor follows
the latest CySkalyr and CySokl (validated with CySkalyr 0.12.0 and CySokl 0.3.1); the scripts refuse an installed package older than the last commit of its repository. For Android, pass `CySkalyr_DIR` and
`CySokl_DIR` (the NDK toolchain searches its sysroot only); `build_android.py`
does it. A shared CySkalyr on Windows needs its DLLs next to the executable.

## SDL3 or a controller is missing {#hardware}

Read CMake's Sdl3Devices summary and set `CYPYLOR_SDL3_SOURCE_DIR` to an existing
source tree, or provide an installed SDL3 CMake package. Core-only builds do not
include `Sdl3DeviceBackend`. Check `addBackend()` and device capability information.
Hardware features depend on controller, transport, drivers and operating system.

For a shared SDL loop, use `pollOnly` and let the host pump events before the
input update. Keep controller hot-plug events enabled. On Android, run hardware
input inside the application's SDLActivity APK.

## Capture never completes or captures the wrong control {#capture}

Check allowed device kinds and the player filter. Move an axis across its
threshold; a resting axis does not count. Mouse motion/gestures require explicit
enabling. Handle Canceled/TimedOut and call `resetCapture()` before presenting the
next capture. Keep the captured source muted until release by continuing normal
updates.

## A replay diverges {#divergence}

Start with the same actions, contexts, device setup and initial application state.
Remove live backends and repeat context changes at the same ticks. Inspect
`firstDivergentTick()` and compare application state at that tick. Check
`overflowed()` before using a recording and handle load/checksum errors. A
`VersionMismatch` on a recording made with CyPylor 0.1 is expected: record it again. An input
hash match does not verify unrelated simulation state.

## Events are dropped or controls remain held {#capacity}

Monitor `stats().droppedEvents`, then increase queue capacity at construction or
reduce event production. Keep all CyPylor calls on one thread. On focus loss,
forward `releaseAll()` or use `CySlynBridge::onFocusChanged(false)`. Ensure contexts
are still alive and remove them before destruction.

For a reproducible library defect, report a minimal sample, version, build
options and expected/observed behavior in the
[issue tracker](https://github.com/MrMybal/CyPylor/issues).
