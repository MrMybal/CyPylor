#!/usr/bin/env python3
"""Full CyPylor validation:

  1. Core-only headless build (CYPYLOR_WITH_SDL3=OFF) + tests      -> Core never needs SDL3
  2. Full build (Core + Sdl3Devices + examples) + tests + headless examples, static CySkalyr
  3. Optional measurements (--measure)
  4. The same tests against the shared CySkalyr / CySokl (skip with --skip-shared)
  5. Optional AddressSanitizer build (--asan) on instrumented CySokl / CySkalyr (build/deps)
  6. cmake --install into build/install
  7. Consumer smoke test: find_package(CyPylor CONFIG REQUIRED) against the install prefix

CySkalyr / CySokl: the official packages of ../CySkalyr/build and ../CySokl/build, at the
version of the last commit of those repositories, whatever it is (scripts/_deps.py); ASan uses
packages built into build/deps from that commit.

Exit code 0 only if every step passed.
"""
import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

from _deps import dependency_args, dependency_prefixes
from _tools import ROOT, build_parallel_args, default_preset, find_tool, run


def configure_build_test(cmake, ctest, preset, config, extra=None, label_exclude=None):
    run([cmake, "--preset", preset] + (extra or []))
    build_dir = ROOT / "build" / preset
    run([cmake, "--build", build_dir, "--config", config] + build_parallel_args())
    cmd = [ctest, "--test-dir", build_dir, "-C", config, "--output-on-failure"]
    if label_exclude:
        cmd += ["-LE", label_exclude]
    run(cmd)
    return build_dir


def exe(build_dir, config, name):
    for candidate in (build_dir / config / f"{name}.exe", build_dir / f"{name}.exe", build_dir / name):
        if candidate.exists():
            return candidate
    return None


def main() -> int:
    parser = argparse.ArgumentParser(description="Validate CyPylor")
    parser.add_argument("--preset", default=default_preset())
    parser.add_argument("--config", default="Release")
    parser.add_argument("--sdl3-dir", default="")
    parser.add_argument("--measure", action="store_true", help="also run tests/Measurements.cpp")
    parser.add_argument("--openxr-include", default="", help="enable CyPylor::OpenXr with this openxr/openxr.h directory")
    parser.add_argument("--skip-core-only", action="store_true")
    parser.add_argument("--skip-shared", action="store_true", help="skip the build against shared CySkalyr / CySokl")
    parser.add_argument("--asan", action="store_true", help="also build and test with AddressSanitizer")
    parser.add_argument("--prefix", default=str(ROOT / "build" / "install"))
    args = parser.parse_args()

    cmake = find_tool("cmake")
    ctest = find_tool("ctest")
    sdl3 = [f"-DCYPYLOR_SDL3_SOURCE_DIR={args.sdl3_dir}"] if args.sdl3_dir else []
    is_windows = os.name == "nt"
    static_deps = dependency_prefixes(config=args.config)
    deps = dependency_args(static_deps)
    print("[validate.py] CySkalyr / CySokl: " + ", ".join(str(p) for p in static_deps), flush=True)

    # 1. Core only (no SDL3 at all).
    if not args.skip_core_only:
        core_preset = "windows-msvc-core" if is_windows else args.preset
        extra = [] if is_windows else ["-DCYPYLOR_WITH_SDL3=OFF", "-B", str(ROOT / "build" / "unix-core")]
        if is_windows:
            configure_build_test(cmake, ctest, core_preset, args.config, deps)
        else:
            run([cmake, "--preset", args.preset] + extra + deps)
            core_dir = ROOT / "build" / "unix-core"
            run([cmake, "--build", core_dir] + build_parallel_args())
            run([ctest, "--test-dir", core_dir, "--output-on-failure"])

    # 2. Full build.
    extra = list(sdl3) + deps
    if args.openxr_include:
        extra += ["-DCYPYLOR_ENABLE_OPENXR=ON", f"-DCYPYLOR_OPENXR_INCLUDE_DIR={args.openxr_include}"]
    if args.measure:
        extra.append("-DCYPYLOR_BUILD_MEASUREMENTS=ON")
    build_dir = configure_build_test(cmake, ctest, args.preset, args.config, extra)

    # Headless examples.
    for example, example_args in (("EnhancedInputOnFootAndShip", []), ("CombosChordsAndRebinding", []),
                                  ("DeterministicReplayDemo", []), ("GamepadHapticsAndHotas", ["--seconds", "0.2"])):
        path = exe(build_dir, args.config, f"cypylor_example_{example}")
        if path is None:
            print(f"[validate.py] example {example} not built")
            return 1
        run([path] + example_args)

    # 4. Shared CySkalyr / CySokl: one copy of each per process, through their DLLs / .so.
    if not args.skip_shared:
        shared_preset = "windows-msvc-shared" if is_windows else "unix-shared"
        shared_extra = list(sdl3) + dependency_args(dependency_prefixes(config=args.config, shared=True))
        if args.openxr_include:
            shared_extra += ["-DCYPYLOR_ENABLE_OPENXR=ON", f"-DCYPYLOR_OPENXR_INCLUDE_DIR={args.openxr_include}"]
        configure_build_test(cmake, ctest, shared_preset, args.config, shared_extra)

    # 5. AddressSanitizer (Debug), on instrumented CySokl / CySkalyr.
    if args.asan:
        asan_preset = "windows-msvc-asan" if is_windows else "unix-asan"
        asan_extra = list(sdl3) + ["-DCYPYLOR_BUILD_EXAMPLES=OFF",
                                   *dependency_args(dependency_prefixes(config="Debug", asan=True))]
        if args.openxr_include:
            asan_extra += ["-DCYPYLOR_ENABLE_OPENXR=ON", f"-DCYPYLOR_OPENXR_INCLUDE_DIR={args.openxr_include}"]
        configure_build_test(cmake, ctest, asan_preset, "Debug", asan_extra)

    # 6. Install.
    prefix = args.prefix
    if os.path.isdir(prefix):
        shutil.rmtree(prefix)
    run([cmake, "--install", build_dir, "--config", args.config, "--prefix", prefix])

    # 7. Consumer.
    consumer_dir = ROOT / "build" / "consumer"
    if consumer_dir.exists():
        shutil.rmtree(consumer_dir)
    configure = [cmake, "-S", ROOT / "tests" / "consumer", "-B", consumer_dir, "-DCMAKE_PREFIX_PATH=" + ";".join([Path(prefix).as_posix()] + [p.as_posix() for p in static_deps])]
    if not is_windows:
        configure += ["-G", "Ninja", f"-DCMAKE_BUILD_TYPE={args.config}"]
    run(configure)
    run([cmake, "--build", consumer_dir, "--config", args.config])
    consumer = exe(consumer_dir, args.config, "cypylor_consumer")
    if consumer is None:
        print("[validate.py] consumer executable missing")
        return 1
    run([consumer])

    print("[validate.py] ALL CYPYLOR VALIDATION CHECKS PASSED.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
