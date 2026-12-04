#!/usr/bin/env python3
"""Configure + build CyPylor with a CMake preset (optionally install).

Examples:
  python scripts/build.py                                 # windows-msvc-release / unix-release
  python scripts/build.py --preset windows-msvc-core      # Core only, no SDL3
  python scripts/build.py --sdl3-dir ../third_party/SDL3 --install
"""
import argparse
import sys

from _deps import dependency_args, dependency_prefixes
from _tools import ROOT, build_parallel_args, default_preset, find_tool, run


def main() -> int:
    parser = argparse.ArgumentParser(description="Build CyPylor")
    parser.add_argument("--preset", default=default_preset())
    parser.add_argument("--config", default="Release")
    parser.add_argument("--sdl3-dir", default="", help="override CYPYLOR_SDL3_SOURCE_DIR (local SDL3 sources)")
    parser.add_argument("--cyslyn", action="store_true", help="enable CyPylor::CySlynBridge (CYPYLOR_ENABLE_CYSLYN=ON)")
    parser.add_argument("--trace", action=argparse.BooleanOptionalAction, default=None,
                        help="enable/disable CyPylor's CyInsightLib instrumentation")
    parser.add_argument("--install", action="store_true", help="install into build/install")
    parser.add_argument("--openxr-include", default="", help="enable CyPylor::OpenXr with this openxr/openxr.h directory")
    parser.add_argument("--prefix", default=str(ROOT / "build" / "install"))
    parser.add_argument("--shared", action="store_true", help="link the shared CySkalyr / CySokl packages")
    parser.add_argument("--asan", action="store_true", help="instrumented CySkalyr / CySokl (use with an asan preset)")
    args = parser.parse_args()

    cmake = find_tool("cmake")
    deps = dependency_prefixes(config=args.config, shared=args.shared, asan=args.asan)
    configure = [cmake, "--preset", args.preset, *dependency_args(deps)]
    if args.trace is not None:
        configure.append(f"-DCYPYLOR_TRACE={'ON' if args.trace else 'OFF'}")
    if args.sdl3_dir:
        configure.append(f"-DCYPYLOR_SDL3_SOURCE_DIR={args.sdl3_dir}")
    if args.openxr_include:
        configure += ["-DCYPYLOR_ENABLE_OPENXR=ON", f"-DCYPYLOR_OPENXR_INCLUDE_DIR={args.openxr_include}"]
    if args.cyslyn:
        configure.append("-DCYPYLOR_ENABLE_CYSLYN=ON")
    run(configure)

    build_dir = ROOT / "build" / args.preset
    run([cmake, "--build", build_dir, "--config", args.config] + build_parallel_args())
    if args.install:
        run([cmake, "--install", build_dir, "--config", args.config, "--prefix", args.prefix])
    print(f"[build.py] {args.preset} ({args.config}) OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
