# CyPylor — Architecture

CyPylor is the Enhanced Input engine of Cyngine: a C++20 static library, independent of any
window system, that turns raw device input into **actions** with stacked contexts, modifiers,
triggers, chords, combos, multi-player routing, gestures, rebinding, UI prompts and
deterministic replays.

## Targets

| CMake target | Contents | Dependencies |
| --- | --- | --- |
| `CyPylor::Core` | Everything that evaluates input (devices model, actions, contexts, triggers, gestures, XR interface, rebinding + codecs, prompts, replay, `VirtualDeviceBackend`) | C++20, `CySkalyr::CySkalyr` (public: its types are in the API; brings CySokl) |
| `CyPylor::Sdl3Devices` | `Sdl3DeviceBackend`: gamepads, HOTAS, sensors, touchpads, haptics through SDL3 | `Core` (public), `SDL3::SDL3-static` (private, link-only) |
| `CyPylor::CySlynBridge` | `bridge::CySlynBridge`: CySlyn window input → `InputSystem` | `Core`, `CySlyn::Core` (opt-in, `CYPYLOR_ENABLE_CYSLYN=ON`) |
| `CyPylor::CyPylor` | Umbrella: `Core` + `Sdl3Devices` when built | — |

`include/cypylor/` never includes SDL3 (enforced by `tests/Contracts.cpp`). `Sdl3Devices.h` uses
pImpl; `src/backends/sdl3/Sdl3DeviceBackend.cpp` is the only translation unit including
`<SDL3/SDL.h>`.

## Data flow

```text
 CySlyn window events ──► CySlynBridge ──┐
 tools / tests / network ── push*() ─────┤        InputSystem::update(dt)
 IDeviceBackend::poll() (SDL3, virtual) ─┼──► raw event queue (RawInputEvent, 24 B, ring)
 IXrInputSource::pollState() (OpenXR) ───┘            │
                                                      ├─► InputRecorder (optional)
                                                      ▼
                                   DeviceManager (per-device state, edges, players)
                                   GestureRecognizer (tap, swipe, drag, pinch, rotate...)
                                                      ▼
            per player 0..7: stacked MappingContexts (priority, consumption) flattened
            into BindingInstances, evaluated in dependency order (chords/combos first):
            source → coerce → binding modifiers → binding triggers → accumulate
                   → action modifiers → action triggers → phase transitions
                                                      ▼
                          ActionState { value, phase, events, timers }  ◄── queries
```

### Single currency: `RawInputEvent`

Every input that can influence evaluation — keys, mouse, gamepad / joystick changes, sensors,
touch, XR, hot-plug **and player assignments** — is a 24-byte POD event in one ring buffer.
That is what makes `InputRecorder` / `InputPlayer` bit-exact: a replay re-injects the same
events with the same `dt`.

### Zero allocation per frame

All containers used by `update()` are reserved at setup (`InputSystemConfig` capacities). Context
edits only bump a revision; the flattened binding tables are rebuilt in place, inside their
reserved capacity. The tests replace the global `operator new` to prove that `update()` performs
**0 allocation** (EnhancedInput, Replay with recorder, CySlynBridge, SDL3 backend, Measurements).
The SDL3 test additionally routes SDL's allocator through `SDL_SetMemoryFunctions`: steady-state
polling performs 0 SDL allocation as well.

### Determinism

* Fixed-step friendly: timers advance only with the `dt` given to `update()`.
* No wall clock, no randomness, no unordered containers, no SIMD; GCC/Clang build with
  `-ffp-contract=off` and MSVC with `/fp:precise` so float results are reproducible.
* `InputSystem::stateHash()` (FNV-1a of every action state) is stored per tick by the recorder
  and verified by the player.

## Evaluation semantics (Enhanced Input compatible)

* **Contexts** are stacked per player with an integer priority. A higher-priority context whose
  action has `consumeInput = true` blocks the same source for lower contexts.
* **Triggers**: no explicit trigger ⇒ implicit "any actuation". Triggered iff one explicit
  trigger is Triggered **and** all implicit triggers (Chord) are Triggered **and** no blocker
  (ChordBlocker) is Triggered.
* **Triggers of the action** run on the accumulated value and decide alone when no binding of the
  action has a trigger. As soon as one has, both levels must agree on the same frame: each binding
  filters its own source, and one without explicit trigger lets the frame of its release through
  (`Released`, `Tap` and `HoldAndRelease` trigger there).
* **Pressed again within a frame**: an action has one state per `update()`. A button let go and
  pressed again since the last one still counts as a new press: the triggers see the instant
  between the two presses, then the end of the frame, and the strongest result is reported
  (`Started` again, a new `Pressed`, or `Released` / `Tap` for the first press). `Completed` is not
  reported in that frame, since the action is held when it ends. More than one press per frame
  still triggers once; `DoubleTap` sees both.
* **Phases** follow the Unreal Enhanced Input transition table (Started / Ongoing / Triggered /
  Completed / Canceled), exposed both as a bitmask of the frame (`events`) and a dominant phase.
* The reported value is zero when the trigger state is None.

## Backends

`IDeviceBackend` gets a backend slot (high byte of every `DeviceId`), is polled at the start of
`update()` and receives haptic requests routed by player. Lifetimes are safe in both orders:
the system shuts attached backends down when destroyed, and a backend destroyed first detaches
itself.

* `VirtualDeviceBackend` (Core): scripted devices for headless tests, tools and CI.
* `Sdl3DeviceBackend` (Sdl3Devices): see [GamepadHapticsAndHotas.md](GamepadHapticsAndHotas.md).

## Repository layout

```text
include/cypylor/{core,devices,actions,replay,engine,backends,bridge}   public headers
src/{core,actions,replay,engine,bridge,backends/null,backends/sdl3}   implementation
tests/          regression suites + Measurements + consumer smoke test
examples/       four headless-runnable examples
scripts/        build.py, validate.py, build_android.py
cmake/          Sdl3Provider.cmake, CyPylorConfig.cmake.in
third_party/    manifest.json, licenses/ (SDL3 sources are resolved locally, never downloaded)
```
