# Licensing

## CyPylor

CyPylor is released under the **MIT License** — Copyright (c) 2026 MrMybal CyberAlien.
See [`LICENSE`](../LICENSE).

## Cyngine components

| Component | Used by | License | Linkage |
| --- | --- | --- | --- |
| CySkalyr (latest) | `CyPylor::Core` | MIT | public (its types are part of CyPylor's API), static or shared |
| CySokl (latest) | through CySkalyr | MIT | static or shared, one copy per process |

Their license texts ship with their own packages.

## Third-party components

| Component | Used by | License | Linkage | Notice |
| --- | --- | --- | --- | --- |
| SDL3 | `CyPylor::Sdl3Devices` only | zlib | static, private (`SDL3::SDL3-static`), never exposed by `include/cypylor/` | [`third_party/licenses/SDL3-zlib.txt`](../third_party/licenses/SDL3-zlib.txt) |
| OpenXR headers (Khronos) | `CyPylor::OpenXr` only, opt-in | Apache-2.0 OR MIT | build-time headers only (private); no loader linked, nothing redistributed by CyPylor | upstream `KhronosGroup/OpenXR-SDK` |

`CyPylor::Core` has **no third-party dependency** (C++20 standard library, CySkalyr and CySokl).

### What the zlib license asks of you

The zlib license allows commercial use, modification and static linking without publishing
your sources. Its three conditions apply to SDL3's source code:

1. The origin of SDL3 must not be misrepresented (do not claim you wrote it).
2. Altered SDL3 sources must be plainly marked as altered.
3. The notice must stay in any SDL3 source distribution.

An acknowledgement in the product documentation is appreciated but **not required** for binary
distributions. CyPylor installs the notice to `share/doc/CyPylor/licenses/SDL3-zlib.txt` so that
products shipping `CyPylor::Sdl3Devices` can include it in their third-party notices.

## Optional instrumentation

`CYPYLOR_TRACE=ON` uses [CyInsightLib](https://github.com/MrMybal/CyInsightLib),
MIT, at integration revision `bc844721f2c1be0d037cc506be4f7d0d921329a4` (v0.1.1) or a
compatible application-provided package. Its runtime is common to the process.
See [the full notice](../third_party/licenses/CyInsightLib-MIT.txt) and
[deployment instructions](Insight.md#install-and-deploy).

## Provenance

SDL3 is never downloaded by CMake. The validated source tree and its exact commit are recorded
in [`third_party/manifest.json`](../third_party/manifest.json) (tag `release-3.4.20`, commit
`f00dc919ca35b9756316e86c4777392de442f9b2`; its headers report `SDL_VERSION` 3.4.2).
