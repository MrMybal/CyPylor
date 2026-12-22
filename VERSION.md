# CyPylor — Versions

## Unreleased

Corrections from the audit of 2026-12-22.

* **B1 — triggers on an action** (`InputSystem`): `Released`, `Tap` and `HoldAndRelease` put on an
  action (`InputActionDesc::trigger`) never fired, because the result of the bindings, `None` on
  the frame of the release, capped them. The triggers of the action now decide alone when no
  binding of the action has a trigger. When one has, both levels must still agree on the same
  frame, and a binding without explicit trigger lets the frame of its release through.
  *Result change*: `DoubleTap` on an action stays `Ongoing` between the two taps instead of firing
  `Canceled`, and a `Combo` on an action that also has plain bindings no longer needs one of
  them to be held.
* **B2 — a refused rebind changes nothing** (`Rebinder::rebind`): with `Swap` or `UnbindOther`, a
  locked binding met after other conflicts returned `Conflict` once those had already changed, in
  the contexts and in the profile. Every conflict is now checked first. There is no limit of 32
  conflicts any more, and `firstConflict` receives the locked binding when there is one.
  `BindingProfile::applyTo` skips the bindings marked `.rebindable(false)`, which a file edited by
  hand could move.
* **B3 — one unnamed key no longer loses the whole text file** (`TextBindingCodec`): a key without
  a name was written `Key:Unknown`, which the decoder refused together with every other line. Such
  a key is now written by number (`Key:#300`), and a line that cannot be read is ignored: `decode`
  returns Ok with the message "unreadable lines ignored", or `ParseError` when no binding is
  readable. Files of 0.4.0 lose only their `Key:Unknown` lines.
  *API additions*: 54 `KeyCode` names (Brazilian, Japanese and Korean keys, media and browser
  keys, `Help`, `Copy`...), and mouse buttons 6 to 8 are named "6", "7", "8".
  *Format*: `kBindingFormatVersion` stays 1, files of 0.4.0 are read as before; 0.4.0 refuses a file
  that uses one of the new names or a number, as it refused the one it wrote itself. The binary
  codec is unchanged.
* **A1 — focus loss stops the rumble** (`CySlynBridge`): a long rumble went on after Alt+Tab, and
  without end for a host that stops updating in background. *API additions*:
  `InputSystem::stopRumble()` stops the body and trigger motors of every device at once, and
  `CySlynBridgeConfig::stopRumbleOnFocusLoss` (last member, `true` by default) makes
  `onFocusChanged(false)` call it. Adaptive triggers and lights are settings and stay as they are;
  the OpenXR runtime stops its own haptics when the session loses focus.
* **B4 — `releaseAll()` releases what was just pressed** (`InputSystem`): it looked at the state of
  the last `update()`, so a click, a key or a finger pressed in the very frame of the focus loss
  stayed down until the next press. The request is now queued and applied in order, as plain
  release events: the replay format does not change. It also cancels the touches of a host that
  declares its own touch device instead of the built-in one.
* **B5 — let go and pressed again in one frame is a new press** (`InputSystem`): actions are
  evaluated once per `update()`, on the final state, so fast clicks at a low frame rate were
  missed: a button held, let go and pressed again between two updates, or a whole click in one
  frame and the next press in the following one. The triggers now also see the instant between the
  two presses: `Pressed` and `Started` come again, `Released` and `Tap` fire for the first press,
  `Hold` starts over, a combo counts both, and two clicks inside one frame make a `DoubleTap`.
  Same thing for tap and swipe gestures in two frames in a row.
  *Result change*, only in those frames: a recording of 0.4.0 that contains one still loads, and
  `InputPlayer::firstDivergentTick()` reports it. *API additions*: `repressedEdges` in
  `KeyboardState`, `MouseState`, `GamepadState` and `JoystickState`, `hatRepressedEdges` in
  `JoystickState`; the size of these structures changes, so rebuild what includes them.
* **B6 — a drag always ends** (`GestureRecognizer`): `Drag` / `Ended` came only when the finger
  went up alone. A second finger, a `Cancel` (focus loss included) or a new `Down` of the same
  finger stopped the drag in silence, and the application thought it was still going on. They now
  send `Ended` once, at the last position, with the last motion.
* **B7 — short flicks of a joystick hat** (`Sdl3DeviceBackend`): a hat pushed and back to its
  center between two `poll()` calls was lost, as short button presses were before 0.4.0. Hats now
  go through the same ring of 256 changes.
* **B8 — an OpenXR sync failure releases the controllers** (`OpenXrInputSource`): when
  `xrSyncActions` failed (session lost), `beginFrame()` returned the error and kept the last
  values, so a pulled trigger stayed pulled. Both controllers now become inactive; they come back
  with the next sync that succeeds.
* No frozen digest changes. `update()` costs about 3 ns more per binding (3 200 bindings:
  121 → 130 µs, MSVC Release), still without allocation.
* Validated with CySkalyr 0.12.1 on CySokl 0.4.0 (installed packages) and 0.5.0 (`065c09a`): MSVC
  static, shared, Core only and ASan, installed package and consumer, GCC on Linux with and
  without ASan / UBSan. Android was not run again.

## 0.4.0 — 2026-12-16

Minor release: three input events that were lost now arrive (fixes made in Cyngine's copy,
2026-12-12). No API or format change; the event stream changes, and with it two frozen digests.

* **Mouse moves are folded** (`InputSystem`): a move waiting in the queue absorbs the next move
  of the same kind and device (relative deltas add up, the absolute position is replaced). A
  fast mouse during a long frame used to fill the queue, and what came after (a key release)
  was dropped. Only the two newest events are looked at: nothing is folded across a button or a
  key, so the order with them stays.
* **A context change keeps the other bindings' state** (`InputSystem`): adding or removing a
  mapping context restarted every binding of every context, so a held key fired `Pressed` again
  and its `Hold` started over. A context whose bindings did not change now keeps their state
  (timers, edges, smoothing); a binding that becomes blocked or freed starts afresh.
* **Short gamepad / joystick presses** (`Sdl3DeviceBackend`): button state was only polled, so a
  button pressed and released between two `poll()` calls was lost. The event watch notes every
  button change in a 256-entry ring, which `poll()` replays in order before it reads the state
  (a full ring leaves the last word to the polled state).
* **Trace follows `CYINSIGHTLIB_ENABLED`** when `CYPYLOR_TRACE_ENABLED` is not defined
  (`src/core/Insight.h`), for a host that compiles the sources itself, as Cyngine does. The CMake
  build still defines `CYPYLOR_TRACE_ENABLED` from `CYPYLOR_TRACE`.
* **clang-cl**: CyPylor's targets use `/clang:-ffp-contract=off /clang:-fno-fast-math` instead of
  `/fp:precise`, which Clang 23 rejects next to the `-ffp-contract=off` CySkalyr propagates
  (`-Woverriding-option`, an error under `/WX`). MSVC keeps `/fp:precise`.
* **Changed digests**: `session.stateHash` `0xaf8e543059360ea1` → `0x62a9d95cc47edffe`,
  `format.replay.cypr` `0xff0a740b333c5a45` → `0x09a3f4415e61c60f`, 20 → 19 combos in the
  fingerprint session (it adds or removes a context every 900 ticks). Every other digest is
  unchanged. Replays recorded with 0.3 still load; where a context was added or removed while a
  key was held, `InputPlayer::firstDivergentTick()` now reports that tick.
* **New tests**: `otherContextLeavesHeldKeysAlone` and `mouseFloodDoesNotDropTheKeyRelease`
  (`cypylor_enhanced_input`), a press and a release between two updates
  (`cypylor_sdl3_virtual_gamepad`), `cypylor_insight_follows_off` (and `_on` with
  `CYPYLOR_TRACE=ON`).
* Validated with CySokl 0.4.0 (`19bd887`) and CySkalyr 0.12.0 (`a1414a4`).

## 0.3.2 — 2026-12-04

Patch release: no API, format or result change.

* **CySkalyr 0.12.0**: validated with CySkalyr 0.12.0 (`a1414a4`) and CySokl 0.3.1
  (`a2a6c2d`) on Windows and Linux, static and shared; every frozen fingerprint is unchanged.
  The installed package asks for CySkalyr 0.12 (`find_dependency` takes the `MAJOR.MINOR` it
  was built with), and a shared build links `cyskalyr.dll` / `libcyskalyr.so.0.12`.
* **Official prefixes again**: Release builds (Windows, Linux, Android) use the packages
  installed in `../CySkalyr/build/install*` and `../CySokl/build/install*`, as the presets do;
  `scripts/_deps.py` refuses one whose version is not the one of the last commit of its
  repository, so CyPylor still follows the latest. MSVC Debug and the sanitizers keep packages
  built into `build/deps` from that commit.

## 0.3.1 — 2026-12-04

Patch release: no API, format or result change.

* **Latest dependencies**: validated with CySokl 0.3.1 (`b9a4545`) and CySkalyr 0.11.1
  (`24ba251`) on Windows and Linux, static and shared; every frozen fingerprint is unchanged.
* **CyInsightLib 0.1.1**: the tracing provider asks for `find_package(CyInsightLib 0.1.1)`
  and fetches tag `v0.1.1` (`bc844721f2c1be0d037cc506be4f7d0d921329a4`), the revision
  CySokl and CySkalyr pin. Same MIT license text.
* **Windows, shared runtimes**: the CySkalyr / CySokl / CyInsightLib DLLs are copied next to
  the executables once, by one `cypylor_runtime_dlls` target every executable depends on. One
  copy per executable after each link made a parallel build fail when the DLLs had changed
  (two copies of the same file at once).

## 0.3.0 — 2026-12-04

Minor release: one new setting (`Sdl3BackendConfig` grows), CySkalyr 0.11 and
CySokl 0.3. No change of format or result.

* **Latest CySokl and CySkalyr**: CyPylor always builds against the last commit of
  `../CySokl` and `../CySkalyr`, whatever their version: `scripts/_deps.py` builds every
  desktop configuration into `build/deps` (`git archive HEAD`) and no minimum version is
  checked any more (`find_package(CySkalyr)` asks for none). Validated with CySokl 0.3.0
  (`2648905`) and CySkalyr 0.11.0 (`b4f0ab1`) on Windows and Linux, static and shared:
  every frozen fingerprint is unchanged.
* **`Sdl3BackendConfig::discardDeviceEvents`** (off by default): in `pollOnly` mode, drop
  the joystick, gamepad and sensor events from SDL's queue after the state is read, as the
  standalone mode does, for a host that gives back the events it does not read (CySlyn in
  Cyngine). Other event types are left alone; hot-plug still comes through the event watch.
* **CyInsightLib tracing** committed as Cyngine copied it on 2026-12-03 (`CYPYLOR_TRACE`).

## 0.2.1 — 2026-12-01

Patch release: no API, format or result change.

* **CySkalyr 0.10.0**: CyPylor is built and validated against CySkalyr 0.10.0 (and
  0.7.0) with CySokl 0.2 on Windows, Linux and Meta Quest 3. Every result is the
  same bits as in 0.2.0 (frozen fingerprints unchanged). The minimum stays
  CySkalyr 0.6.
* **Dependency variants**: `scripts/_deps.py` builds the Debug and sanitizer
  variants of CySkalyr / CySokl from the last commit of each repository
  (`git archive HEAD`), never from a working tree in the middle of a change; a new
  commit rebuilds them.
* **Linux shared**: tests run without `LD_LIBRARY_PATH` (since CySkalyr 0.7 the
  shared library carries a run path to CySokl); CyPylor had no workaround to remove.

## 0.2.0 — 2026-11-30

CyPylor now runs on **CySkalyr 0.6**, Cyngine's maths library (with CySokl 0.2), and
uses Cyngine's frame and units everywhere. This release breaks source compatibility
and the replay format.

* **Dependency**: `CyPylor::Core` links `CySkalyr::CySkalyr` (static or shared);
  the installed package finds it through `find_dependency`. SDL3 stays optional.
* **One frame, one unit**: +X forward, +Y right, +Z up, left-handed, 1 unit = 1 cm.
  Backends convert once at the device boundary: gamepad gyroscope in rad/s about
  Cyngine's axes, accelerometer in cm/s² (about +981 on Z at rest), OpenXR poses in
  centimetres in Cyngine's frame. Touch positions stay normalized screen coordinates.
* **API**: `cypylor::Vec2`, `Vec3` and `Quat` are removed, without aliases; the API
  uses `cyskalyr::Vec2`, `cyskalyr::Vec3` and `cyskalyr::Quat`. `XrPose` and
  `XrControllerState` members are ordered from the most aligned to the least.
  `InputValue::magnitude()` is `constexpr`. `ModifierState` gains an exact memo.
* **Same bits everywhere**: `pow`, `exp`, `atan2` and the other elementary functions
  come from CySkalyr. Response curves, smoothing, gestures, action-state hashes and
  replays now give identical bits on Windows, Linux and Android (they differed with
  each platform's C library). The `Clamp` modifier maps a NaN component to its
  minimum and asserts `min <= max` in debug builds.
* **Replay format `CYPR` v2**: v1 files (SDL / OpenXR axes, metres) are refused with
  `VersionMismatch` and an explanatory message; record them again. Bindings formats
  are unchanged (`CYPB` v1, `cypylor-bindings 1`).
* **Performance**: response curves and smoothing reuse their last result when the
  inputs are unchanged (exact memo, same bits). `update()` with 3 200 bindings:
  about 124 µs on Windows (was 131–146 µs), 165 µs on Meta Quest 3.
* **CyPylor::OpenXr** (opt-in, `CYPYLOR_ENABLE_OPENXR=ON`): `IXrInputSource` over
  OpenXR actions with headers only, entry points resolved through the application's
  `xrGetInstanceProcAddr`.
* **Builds**: Linux validation (GCC 13.3, ASan/UBSan), `windows-msvc-shared` and
  `unix-shared` presets, Android API 28 by default, `--shared` and `--asan` in
  `scripts/build.py`, frozen result fingerprints (`cypylor_fingerprints` test).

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

* Linux is validated with GCC 13.3 (Ubuntu 24.04 under WSL); macOS presets are
  provided but not validated.
* CySkalyr 0.6 and CySokl 0.2 packages must be built for the same platform (and, for
  ASan or Debug builds on Windows, the same runtime); `scripts/_deps.py` builds those
  variants into `build/deps`.
* Android hardware input requires an APK with SDLActivity; shell-based Core
  execution does not validate Android controller input.
* XR uses the opt-in `CyPylor::OpenXr` adapter or an application-provided
  `IXrInputSource`; the adapter is validated against a simulated runtime only.
* CySlyn integration requires a compatible `CySlyn::Core` package and application
  event forwarding; no automatic event-queue attachment helper is shipped.
* Hardware haptics, sensors and adaptive triggers depend on device capabilities.
* Replay requires the same action/context setup and application-driven context
  changes at the same ticks. Input determinism alone does not verify physics.

Report reproducible defects through the [issue tracker](https://github.com/MrMybal/CyPylor/issues).
