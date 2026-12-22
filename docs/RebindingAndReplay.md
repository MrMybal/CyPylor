# Rebinding and Replay

## Live capture ("press a key…")

```cpp
CaptureOptions opts;                                   // defaults: any device, 10 s timeout,
opts.allowedKinds = deviceKindBit(DeviceKind::Gamepad); // Escape / Start cancel
input.beginCapture(opts);
// ... each frame:
input.update(dt);
switch (input.captureStatus()) {
case CaptureStatus::Captured: apply(input.capturedSource()); input.resetCapture(); break;
case CaptureStatus::Canceled:
case CaptureStatus::TimedOut: input.resetCapture(); break;
default: break;
}
```

* While listening (and on the capture frame) actions read zero; the captured / cancel source
  stays muted until released, so the key that was just bound does not fire its new action.
* Axes are captured on **threshold crossing** with their half (`AxisHalf::Positive/Negative`):
  a throttle resting at -1 is not captured until it actually moves.
* `opts.player` restricts capture to one player's devices.

## Conflicts

```cpp
MappingContext* scope[] = {&onFoot, &menu};
BindingProfile profile("Player One");
Status s = Rebinder::rebind(onFoot, "Jump"_action, /*slot*/ 0, InputSource::key(KeyCode::C),
                            ConflictPolicy::Swap, scope, &profile);
```

| Policy | Effect on the binding already using the source |
| --- | --- |
| `Reject` | nothing changes, returns `StatusCode::Conflict` (first conflict reported) |
| `Swap` | receives the previous source of the rebound binding |
| `UnbindOther` | receives an empty source |
| `Allow` | keeps the source (both bindings active) |

Bindings marked `.rebindable(false)` can neither be rebound nor displaced.
`Rebinder::findConflicts()` lists conflicts for UI warnings.

## Profiles and codecs (no CyKive dependency)

A `BindingProfile` is a list of overrides `(context, action, slot) → source`, applied on top of
the default contexts with `profile.applyTo(context)`.

```cpp
std::vector<std::uint8_t> blob;
TextBindingCodec().encode(profile, blob);     // or BinaryBindingCodec
BindingProfile loaded;
TextBindingCodec().decode(blob, loaded);
```

Text format (diff-friendly, comments allowed):

```text
cypylor-bindings 1
profile Player One
bind 0xb274cc90a8ace101 0xe93a3eaf86201ae7 0 Key:F
bind 0xb274cc90a8ace101 0x625ad019db843f94 0 GamepadAxis:RightTrigger+
```

A key without a name is written by number (`Key:#300`). `decode` ignores a line it cannot read and
keeps the others: the status is then Ok with a message. Without a header, or without any readable
binding, it returns `ParseError` and leaves the profile alone.

Binary format: `"CYPB"`, u16 version, name, u32 count, entries (u64 context, u64 action, u8 slot,
u8 kind, u8 component, u16 code), CRC-32. Corruption → `ChecksumMismatch`; future versions →
`VersionMismatch`.

`IBindingCodec` is the extension point for a future `CyPylor::CyKive` bridge (encode / decode a
`BindingProfile` into a versioned CyKive archive).

## Deterministic replay

```cpp
InputRecorder recorder;
recorder.start(/*ticks*/ 60 * 60 * 10, /*events*/ 200000);   // reserve: no allocation in update()
input.setRecorder(&recorder);
for (;;) { pushInput(); input.update(kFixedDt); physics.step(kFixedDt); }
std::vector<std::uint8_t> file;
recorder.recording().save(file);                              // "CYPR" + CRC-32

InputRecording rec;
rec.load(file);
InputSystem replaySystem;      // same actions and contexts, no live backend
InputPlayer player(rec);
while (player.step(replaySystem)) { physics.step(kFixedDt); }
assert(player.verified());     // stateHash() matched at every tick
```

* What is recorded: every raw event consumed by `update()` (devices, hot-plug, XR, player
  assignments) + `dt` + the action-state hash of each tick.
* What is not recorded: application calls (adding / removing contexts, registering actions). The
  replaying application repeats them at the same ticks, exactly as it repeats its own logic.
* Overflow: with `allowGrowth = false` the recorder stops (a truncated recording would not be
  deterministic) and reports `overflowed()`.
* `tests/ReplayDeterminismRegression.cpp`: 5 000 ticks, 4 gamepads + HOTAS + keyboard + mouse +
  multi-touch + XR, hot-unplug / replug, context switches, save → load → replay twice: every
  tick hash identical; a single tampered event is detected.

### Coupling with Cyphys

Run `InputSystem::update(fixedDt)` and `PhysicsWorld::step(fixedDt)` in the same fixed-step
loop and derive forces only from action states. With `CYPHYS_DETERMINISTIC=ON`, an input replay
reproduces the simulation (see `examples/DeterministicReplayDemo.cpp`).
