---
id: insight
title: Debug with CyInsightLib
description: Capture CyPylor timings and metrics in the application's shared tracing session.
section: Manual / Integration
parent: integration
order: 7
revision: 2
previous: integration
next: api
---

## Enable tracing {#enable}

Build with `python scripts/build.py --trace` or set `CYPYLOR_TRACE=ON` in CMake.
The option instruments CyPylor only. Its dependencies keep their own settings.
The default OFF build needs no CyInsightLib headers, download or runtime.
Use `--no-trace` to disable a previously enabled build, then rebuild the library.

The build reuses an existing `CyInsightLib::CyInsightLib` target or installed
0.1.1 package. Otherwise it fetches the pinned integration revision
`bc844721f2c1be0d037cc506be4f7d0d921329a4` (tag `v0.1.1`) from the private CyInsightLib repository.
Use the normal Git credential manager. `CYPYLOR_FETCH_CYINSIGHTLIB=OFF` requires
an existing target/package; `FETCHCONTENT_SOURCE_DIR_CYINSIGHTLIB` accepts a
local checkout.

## Capture from the host {#capture}

With examples enabled, run
`build/windows-msvc-release/Release/cypylor_example_InsightCapture.exe build/input.cytrace`.
On Linux/macOS the executable is directly under `build/unix-release/`.
The example's application owns the session and file. An empty file argument
selects live-only collection. The input loop still runs if tracing cannot start.

In your application, start a `cyi::Session`, emit frame boundaries around the
application loop, call CyPylor normally, then stop after producers have finished.
Read live snapshots from the editor/overlay outside measured updates; `Read()`
may allocate. CyPylor does not create sessions, name threads or start/end frames.
Follow the [host session example](https://github.com/MrMybal/CyInsightLib/blob/main/docs/Integration.md).

## Interpret measurements {#metrics}

Scopes prefixed `CyPylor::` cover backend polling, event processing, mapping
preparation, action evaluation, recording, replay, rebinding and codecs. Compare
their durations within the host's frame. Counters expose processed/dropped
events, active bindings and cumulative mapping rebuilds. Values expose the tick
index and delta in seconds. Fixed diagnostic logs identify capture timeout,
recorder overflow, rejected conflicts and replay divergence.

## Deploy the common runtime {#runtime}

All instrumented components use the same compatible runtime in the process.
The fallback builds a shared CyInsightLib. The host supplies its DLL/shared
library when distributing the application. Avoid separate static runtime copies
inside DLLs/plugins; match compiler, architecture and C/C++ runtime settings.

An installed instrumented CyPylor package needs a separately installed compatible
CyInsightLib package in `CMAKE_PREFIX_PATH`, alongside CySkalyr and CySokl.
`CyPylor_HAS_TRACING` identifies such a package. Reuse the application's existing
CyInsightLib target when available. Stop the session before unloading modules
that own scope descriptions, after closing scopes and joining producers.
