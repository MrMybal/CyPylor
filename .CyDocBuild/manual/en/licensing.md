---
id: licensing
title: Licenses and distribution
description: Find the CyPylor license and notices for optional components and the reader.
section: Reference
parent: overview
order: 9
revision: 3
previous: troubleshooting
next:
---

## CyPylor {#license}

CyPylor uses the MIT License, copyright (c) 2026 MrMybal CyberAlien. Retain the
copyright and permission notice in copies or substantial portions of the
software. The complete text ships in the repository's `LICENSE` and in the CMake
installation under `share/doc/CyPylor/LICENSE`.

## Components and scope {#components}

| Library · source | License · text | Use / scope |
| --- | --- | --- |
| CySkalyr 0.6, CySokl 0.2 (Cyngine) | MIT; shipped with their packages | Maths and support libraries; linked by Core, types part of the public API |
| [SDL3](https://github.com/libsdl-org/SDL) | zlib; `third_party/licenses/SDL3-zlib.txt` | Optional native dependency of Sdl3Devices; privately linked |
| [CyInsightLib](https://github.com/MrMybal/CyInsightLib) | MIT; `DocData/licenses/CyInsightLib-MIT.txt` | Optional common tracing runtime, enabled with `CYPYLOR_TRACE` |
| [CyDoc 0.2.0](https://github.com/MrMybal/CyDoc) | MIT; `DocData/licenses/CyDoc-MIT.txt` | Reader runtime and documentation generation |
| [marked](https://github.com/markedjs/marked) | MIT | Markdown compilation during documentation generation |
| [PrismJS](https://github.com/PrismJS/prism) | MIT | Code highlighting during documentation generation |
| [esbuild](https://github.com/evanw/esbuild) | MIT | Documentation bundling during generation |

Core has no third-party runtime dependency; it links the Cyngine libraries CySkalyr and CySokl. The SDL3 notice is installed under
`share/doc/CyPylor/licenses/`. Preserve third-party license texts when distributing
the corresponding software. Do not claim authorship of SDL3, and plainly mark
altered SDL3 sources when distributing them.

The generated manual carries CyPylor, CyDoc and SDL3 license texts under
`DocData/licenses/`. The reader's other generated notices remain in DocData.
Node.js and the documentation build tools are not required to read it. Keep
`Documentation.html` together with the complete `DocData/` directory.
