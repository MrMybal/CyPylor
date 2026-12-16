<table width="100%">
  <tr>
    <td width="300" align="left" valign="top">
      <a href="Documentation/Documentation.html#/en/overview">Manual (local HTML)</a><br>
      <a href="https://github.com/MrMybal/CyPylor">Repository</a><br>
      <a href="https://github.com/MrMybal/CyPylor/issues">Issues</a><br><br>
      <sub>README</sub><br>
      <a href="README.md">English</a> · <a href="README.fr.md">Français</a>
    </td>
    <td width="400" align="center" valign="middle">
      <strong>CyPylor</strong><br><sub>Enhanced Input for Cyngine</sub>
    </td>
    <td width="300" align="right" valign="top">
      <p><sub>Library license</sub><br><a href="LICENSE"><strong>MIT</strong></a></p>
      <p><sub>Version</sub><br><a href="VERSION.md"><strong>0.4.0</strong></a><br><strong>Source distribution</strong></p>
      <p><sub>C++20 · Windows · Linux · macOS · Android</sub></p>
    </td>
  </tr>
</table>

<h1 align="center">CyPylor</h1>

A standalone C++20 Enhanced Input library for game and engine developers. Turn
device events into gameplay actions with mapping contexts, modifiers, triggers,
player routing, rebinding and deterministic input replay. CyPylor does not own a
window; Core has no third-party runtime dependency and builds on CySkalyr, Cyngine's
maths library (+X forward, +Y right, +Z up, left-handed, centimetres).

> **0.4.0 · Source distribution.** Read the [version notes and platform limitations](VERSION.md)
> before integrating. No Alpha/Beta/Stable maturity designation has been established.

## Use the library

Define actions such as Jump or Move, bind keyboard/controller sources in contexts,
then query states after each input update. Stack a menu or vehicle context above
gameplay and let input consumption resolve priorities.

This complete example works without hardware or SDL3:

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

In a game, forward host events before `update(dt)`, then read actions. Keep
registered contexts alive and use the API on the input/game thread.

## Features

- Bool / Axis1D / Axis2D / Axis3D actions, priorities and input consumption.
- Dead zones, swizzle, sensitivity, curves and smoothing; hold, tap, double tap,
  pulse, chords, blockers and combos.
- Eight players, hot-plug assignment, touch gestures and an `IXrInputSource`
  interface for an application-provided OpenXR adapter.
- Live rebinding with conflict policies, text/binary profiles and device-aware
  UI labels/icon IDs.
- Raw input recording with per-tick deltas and action-state hashes for replay
  verification; preallocated steady-state action updates.
- Optional SDL3 backend for controllers, HOTAS, sensors, touchpads, rumble, LEDs
  and DualSense adaptive triggers, subject to hardware capabilities.
- Optional CySlyn event forwarding, synthetic input and custom backends.

---

## Installation

Use CMake 3.24+, a C++20 compiler and Python 3 for helper scripts. Core requires
**CySkalyr** and **CySokl**, always at their latest version (validated with CySkalyr 0.12.0 and
CySokl 0.4.0): the scripts take the official packages installed in `../CySkalyr/build/install*`
and `../CySokl/build/install*`, and refuse one older than the last commit of its repository
(or take `CYSKALYR_PREFIX` / `CYSOKL_PREFIX`). Windows presets
use Visual Studio 2022 x64; Linux/macOS presets use Ninja. Android requires its
NDK. See the [platform limitations](VERSION.md#known-limitations).

```sh
git clone https://github.com/MrMybal/CyPylor.git
cd CyPylor
python scripts/build.py --preset windows-msvc-core --install
```

Configure your application with `-DCMAKE_PREFIX_PATH=<CyPylor>/build/install;<CySkalyr prefix>;<CySokl prefix>`:

```cmake
find_package(CyPylor 0.2 CONFIG REQUIRED)
target_link_libraries(game PRIVATE CyPylor::Core)
```

Open `Documentation/Documentation.html` from the checkout for the complete
English/French manual. GitHub's file preview does not execute the reader; open
the local HTML after cloning/downloading the sources. Keep the whole
`Documentation/` folder together. Reading needs no server or Node.js. The manual
uses **CyDoc 0.2.0**; the CyPylor library is **0.4.0**.

## Debugging with CyInsightLib

Use `python scripts/build.py --trace` to enable CyPylor-only instrumentation. The
application owns the session and shares one compatible runtime with its modules.
The default OFF mode has no CyInsightLib dependency. See the [integration guide](docs/Insight.md)
and [tracing manual](Documentation/Documentation.html#/en/insight).

## Source builds and optional libraries

<details>
<summary>SDL3, presets, examples and validation commands</summary>

SDL3 is never downloaded by CMake. Supply an existing local source tree:

```sh
python scripts/build.py --sdl3-dir ../third_party/SDL3 --install
python scripts/validate.py --measure
python scripts/build_android.py --ndk <NDK>
```

Resolution order: existing `SDL3::SDL3-static` / `SDL3::SDL3` target,
`CYPYLOR_SDL3_SOURCE_DIR`, `third_party/sdl3/`, then `find_package(SDL3 CONFIG)`.
Check CMake's summary to confirm the backend was built. Link `CyPylor::CyPylor`
for Core plus Sdl3Devices when available.

On Linux/macOS, use `--preset unix-release`. For Core only:

```sh
cmake --preset unix-release -DCYPYLOR_WITH_SDL3=OFF
cmake --build --preset unix-release
cmake --install build/unix-release --prefix build/install
```

Presets enable tests, examples and warnings as errors. Four examples cover
contexts, combos/rebinding, replay and haptics. `CYPYLOR_ENABLE_CYSLYN=ON` requires
a compatible `CySlyn::Core` installation. For shared windowed SDL3, add CySlyn
first or disable `CYPYLOR_SDL3_INPUT_ONLY`.

See [architecture](docs/Architecture.md), [consumer contracts](docs/ConsumerHandoff.md)
and [manual build options](Documentation/Documentation.html#/en/installation/options).

</details>

---

## License

CyPylor uses the [MIT License](LICENSE), copyright (c) 2026 MrMybal CyberAlien.
Preserve complete notices for the components you redistribute.

| Library · source | License · text | Use / scope |
| --- | --- | --- |
| CySkalyr · CySokl (Cyngine, latest) | MIT, shipped with their packages | Maths and support libraries linked by Core; their types are part of the API |
| [SDL3](https://github.com/libsdl-org/SDL) | [zlib](third_party/licenses/SDL3-zlib.txt) | Optional native Sdl3Devices backend; privately linked; absent from Core |
| [CyInsightLib](https://github.com/MrMybal/CyInsightLib) | [MIT](third_party/licenses/CyInsightLib-MIT.txt) | Optional shared tracing runtime when `CYPYLOR_TRACE=ON` |
| [CyDoc 0.2.0](https://github.com/MrMybal/CyDoc) | [MIT](Documentation/DocData/licenses/CyDoc-MIT.txt) | Documentation reader and generation; not linked into C++ |
| [marked](https://github.com/markedjs/marked) | [MIT](Documentation/DocData/licenses/marked-MIT.txt) | Documentation generation only |
| [PrismJS](https://github.com/PrismJS/prism) | [MIT](Documentation/DocData/licenses/PrismJS-MIT.txt) | Code highlighting during generation |
| [esbuild](https://github.com/evanw/esbuild) | [MIT](Documentation/DocData/licenses/esbuild-MIT.txt) | Documentation bundling during generation |

## References

- [HTML manual](Documentation/Documentation.html#/en/overview) · [French manual](Documentation/Documentation.html#/fr/overview)
- [Version notes](VERSION.md) · [Licensing details](docs/Licensing.md)
- [Source repository](https://github.com/MrMybal/CyPylor) · [Issue tracker](https://github.com/MrMybal/CyPylor/issues)
