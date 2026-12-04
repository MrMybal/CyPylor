# Debugging CyPylor with CyInsightLib

`CYPYLOR_TRACE=ON` emits CyPylor timing scopes, counters and diagnostic logs into
the application's CyInsightLib session. It defaults to OFF. Only CyPylor's
implementation is instrumented; this option does not change sources or build
flags in CySkalyr, CySokl, SDL3, OpenXR or CySlyn. Public CyPylor headers stay
independent of CyInsightLib.

## Build and capture

```powershell
python scripts/build.py --trace
build/windows-msvc-release/Release/cypylor_example_InsightCapture.exe build/input.cytrace
```

Presets enable examples. The extra capture executable is built when tracing and
examples are enabled. Its application-owned session writes the file. CyPylor
itself does not start sessions or open files. Capture startup failure does not
stop the example's input loop. An empty path selects live-only collection.

For Linux/macOS, use `--preset unix-release` and the executable directly under
`build/unix-release/`. `python scripts/build.py --no-trace` explicitly disables
an enabled build. OFF does not find, configure, download or link CyInsightLib;
macro arguments are not evaluated. Rebuild existing archives when changing modes.

## Reuse the application's runtime

The provider reuses `CyInsightLib::CyInsightLib` if present, otherwise tries
`find_package(CyInsightLib 0.1.1 CONFIG)`, then fetches the integration revision
`bc844721f2c1be0d037cc506be4f7d0d921329a4` (tag `v0.1.1`) from
[MrMybal/CyInsightLib](https://github.com/MrMybal/CyInsightLib).
The fallback builds one shared runtime, with its tests/examples/install disabled.
Those options are function-scoped. The application and instrumented modules must
resolve the same compatible runtime; do not embed separate static copies into
multiple DLLs/plugins.

Set `CYPYLOR_FETCH_CYINSIGHTLIB=OFF` to require an existing target/package without
downloading. `FETCHCONTENT_SOURCE_DIR_CYINSIGHTLIB` accepts an existing checkout.
The default OFF configuration needs no network. ON may access the private GitHub
repository through the normal Git credential manager.

For a super-build, create the common CyInsightLib target first, then:

```cmake
set(CYPYLOR_TRACE ON CACHE BOOL "Trace CyPylor")
add_subdirectory(CyPylor)
target_link_libraries(game PRIVATE CyPylor::CyPylor CyInsightLib::CyInsightLib)
```

The host starts/stops `cyi::Session`, names threads and emits `CYI_FRAME_BEGIN` /
`CYI_FRAME_END`. CyPylor leaves those boundaries intact. Read snapshots from the
editor/overlay outside measured work: `Read()` may allocate. Close scopes and
join producers before stopping the session and unloading instrumented modules.
See the [session lifecycle guide](https://github.com/MrMybal/CyInsightLib/blob/main/docs/Integration.md).

## Available measurements

Scopes use the `CyPylor::` prefix. Update stages include PollBackends,
ProcessEvents, PrepareMappings, EvaluateActions and RecordTick, plus mapping
rebuilds and player evaluation. Other scopes cover SDL3/OpenXR polling and
lifecycle, haptics, touch recognition, rebinding, codecs and recording/replay.

| Metric | Meaning |
| --- | --- |
| `CyPylor.EventsProcessed` | Events consumed by the last update |
| `CyPylor.DroppedEvents` | Cumulative event-queue overflow count |
| `CyPylor.ActiveBindings` | Flattened active bindings |
| `CyPylor.MappingRebuilds` | Cumulative mapping rebuild count |
| `CyPylor.Tick` | Current update's tick index |
| `CyPylor.DeltaTime` | Update delta in seconds |

Fixed diagnostic messages identify capture timeout, recorder capacity exhaustion,
rejected binding conflicts and replay divergence. Per-binding scalar operations
are measured through their enclosing evaluation scopes.

## Install and deploy

Instrumented packages export `CyPylor_HAS_TRACING=ON` and resolve the host's
CyInsightLib package through `find_dependency`. The `CyPylor::InsightRuntime`
interface forwards to that target and owns no binary. Install a compatible
CyInsightLib package separately and include its prefix alongside CyPylor,
CySkalyr and CySokl in `CMAKE_PREFIX_PATH`. CyPylor does not install its fetched
build-tree copy of CyInsightLib.

CyPylor copies runtime DLLs next to its Windows test/example executables. The
consuming application deploys the common DLL once. On Linux/macOS use the
application's RPATH/install layout; Android packages one runtime `.so` per ABI.
Match compiler, architecture, standard library and C/C++ runtime configurations.
Retain the [CyInsightLib MIT notice](../third_party/licenses/CyInsightLib-MIT.txt).
