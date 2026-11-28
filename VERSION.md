# CyPylor — Versions

## 0.1.0 — 2026-11-28

First complete release (milestones 0 → 3 of `docs/ExecutionPlan.md`).

Available as a source distribution. No Alpha/Beta/Stable maturity designation has
been established. The offline English/French manual uses CyDoc 0.2.0; this does
not change the CyPylor library version.

* **Core** (C++20, no dependency): `InputSystem`, actions Bool / Axis1D / Axis2D / Axis3D,
  stacked mapping contexts with priority and input consumption, 9 modifiers, 11 triggers
  (Down, Pressed, Released, Hold, HoldAndRelease, Tap, DoubleTap, Pulse, Chord, ChordBlocker,
  Combo), players 0..7 with hot-plug and auto-assignment, multi-touch gestures, `IXrInputSource`,
  live rebinding with conflict policies, `BindingProfile` + text / binary codecs (`IBindingCodec`),
  `PromptResolver`, deterministic `InputRecorder` / `InputPlayer`, `VirtualDeviceBackend`.
* **Sdl3Devices**: SDL3 gamepads (1 500+ mappings), HOTAS, gyro / accelerometer, touchpad, rumble,
  Impulse Triggers, LED, DualSense adaptive triggers, cooperative `pollOnly` mode.
* **CySlynBridge** (opt-in, `CYPYLOR_ENABLE_CYSLYN=OFF` by default).
* Zero allocation in `InputSystem::update()`, bit-exact replays, install / export
  `find_package(CyPylor CONFIG)`.

Binary formats: replay `CYPR` v1, bindings `CYPB` v1 / text `cypylor-bindings 1`.

## Known limitations

* Linux/macOS presets are provided; target validation remains to be performed.
* Android hardware input requires an APK with SDLActivity; shell-based Core
  execution does not validate Android controller input.
* XR requires an application-provided `IXrInputSource` adapter to an OpenXR runtime.
* CySlyn integration requires a compatible `CySlyn::Core` package and application
  event forwarding; no automatic event-queue attachment helper is shipped.
* Hardware haptics, sensors and adaptive triggers depend on device capabilities.
* Replay requires the same action/context setup and application-driven context
  changes at the same ticks. Input determinism alone does not verify physics.

Report reproducible defects through the [issue tracker](https://github.com/MrMybal/CyPylor/issues).
