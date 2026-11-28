---
id: rebinding
title: Rebind controls and save profiles
description: Capture a source, resolve conflicts and persist player bindings.
section: Manual / Input
parent: actions
order: 4
revision: 1
previous: devices
next: replay
---

## Capture a new source {#capture}

Call `beginCapture(options)`, continue calling `update(dt)`, then inspect
`captureStatus()`. On `Captured`, read `capturedSource()` and apply the override.
Reset the capture after handling Captured, Canceled or TimedOut.

```cpp
CaptureOptions options;
options.allowedKinds = deviceKindBit(DeviceKind::Gamepad);
options.player = 0;
Status listening = input.beginCapture(options);
// In the frame loop, after input.update(dt):
if (input.captureStatus() == CaptureStatus::Captured) {
    InputSource source = input.capturedSource();
    // Apply source with Rebinder::rebind(), checking its result.
    input.resetCapture();
}
```

Default timeout is ten seconds. Escape/Start cancel. Mouse motion and gestures
are excluded unless requested. Axis capture waits for a threshold crossing;
a throttle already resting at -1 does not immediately bind itself. The captured
half identifies the positive/negative direction. Actions are muted while
listening by default, and the captured/cancel source remains muted until release.

## Resolve conflicts {#conflicts}

```cpp
MappingContext* scope[] = {&onFoot, &menu};
BindingProfile profile("Player One");
Status result = Rebinder::rebind(onFoot, "Jump"_action, 0,
    InputSource::key(KeyCode::C), ConflictPolicy::Swap, scope, &profile);
```

The fragment assumes existing contexts/actions and the `cypylor` and
`cypylor::literals` namespaces. The scope determines which contexts participate
in conflict resolution.

| Policy | Existing conflicting binding |
| --- | --- |
| `Reject` | Leave unchanged and return `StatusCode::Conflict` |
| `Swap` | Receive the rebound binding's previous source |
| `UnbindOther` | Receive an empty source |
| `Allow` | Keep the source; both remain active |

Use `Rebinder::findConflicts()` to explain conflicts in the UI. Bindings marked
`.rebindable(false)` cannot be rebound or displaced.

## Persist overrides {#profiles}

`BindingProfile` stores `(context, action, slot) → source` overrides, rather than
replacing the application's defaults. On startup, decode the saved data and call
`profile.applyTo(context)` for each relevant context.

```cpp
std::vector<std::uint8_t> bytes;
TextBindingCodec codec;
Status saved = codec.encode(profile, bytes);
BindingProfile loaded;
Status restored = codec.decode(bytes, loaded);
// Check saved/restored before using bytes/loaded.
```

The application owns file I/O. `TextBindingCodec` produces the diff-friendly
`cypylor-bindings 1` format. `BinaryBindingCodec` uses the `CYPB` version-1 format
with CRC-32. Handle `ChecksumMismatch` and `VersionMismatch` explicitly. Implement
`IBindingCodec` for another storage format; no CyKive dependency is required.
