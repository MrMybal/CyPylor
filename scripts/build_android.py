#!/usr/bin/env python3
"""Cross-compile CyPylor for Android with the NDK's CMake toolchain (Ninja).

  python scripts/build_android.py                       # arm64-v8a, API 28, Core + Sdl3Devices
  python scripts/build_android.py --abi x86_64 --no-sdl3
  python scripts/build_android.py --ndk <NDK>

NDK resolution: --ndk, ANDROID_NDK_HOME, ANDROID_NDK_ROOT, ANDROID_NDK, then the newest
<ANDROID_HOME|ANDROID_SDK_ROOT|%LOCALAPPDATA%/Android/Sdk>/ndk/<version>.
Tests are compiled but not run (they need a device: adb push + run).
On Android, SDL3 needs the Java glue (SDLActivity / SDL3.jar, see SDL's android-project) in
the host application to enumerate controllers.
"""
import argparse
import os
import sys
from pathlib import Path

from _deps import dependency_prefixes
from _tools import ROOT, build_parallel_args, find_tool, run


def find_ndk(explicit: str) -> Path:
    candidates = [explicit] if explicit else []
    candidates += [os.environ.get(v, "") for v in ("ANDROID_NDK_HOME", "ANDROID_NDK_ROOT", "ANDROID_NDK")]
    for c in candidates:
        if c and (Path(c) / "build" / "cmake" / "android.toolchain.cmake").exists():
            return Path(c)
    sdk_roots = [os.environ.get("ANDROID_HOME", ""), os.environ.get("ANDROID_SDK_ROOT", "")]
    if os.environ.get("LOCALAPPDATA"):
        sdk_roots.append(str(Path(os.environ["LOCALAPPDATA"]) / "Android" / "Sdk"))
    sdk_roots.append(str(Path.home() / "Android" / "Sdk"))
    for root in sdk_roots:
        ndk_dir = Path(root) / "ndk" if root else None
        if ndk_dir and ndk_dir.is_dir():
            versions = sorted((p for p in ndk_dir.iterdir() if (p / "build" / "cmake" / "android.toolchain.cmake").exists()),
                              key=lambda p: [int(x) if x.isdigit() else 0 for x in p.name.split(".")])
            if versions:
                return versions[-1]
    raise RuntimeError("Android NDK not found (use --ndk or ANDROID_NDK_HOME)")


def main() -> int:
    parser = argparse.ArgumentParser(description="Build CyPylor for Android")
    parser.add_argument("--ndk", default="")
    parser.add_argument("--abi", default="arm64-v8a", choices=["arm64-v8a", "armeabi-v7a", "x86_64", "x86"])
    parser.add_argument("--api", default="28")  # the API level of the CySkalyr / CySokl Android packages
    parser.add_argument("--config", default="Release")
    parser.add_argument("--sdl3-dir", default=str(ROOT.parent / "third_party" / "SDL3"))
    parser.add_argument("--no-sdl3", action="store_true")
    args = parser.parse_args()

    ndk = find_ndk(args.ndk)
    cmake = find_tool("cmake")
    ninja = find_tool("ninja")
    build_dir = ROOT / "build" / f"android-{args.abi}"
    print(f"[build_android.py] NDK {ndk}")
    deps = dependency_prefixes(android_abi=args.abi)
    configure = [
        cmake, "-S", ROOT, "-B", build_dir, "-G", "Ninja",
        f"-DCMAKE_MAKE_PROGRAM={ninja}",
        f"-DCMAKE_TOOLCHAIN_FILE={ndk / 'build' / 'cmake' / 'android.toolchain.cmake'}",
        f"-DANDROID_ABI={args.abi}",
        f"-DANDROID_PLATFORM=android-{args.api}",
        # The NDK toolchain searches packages under its sysroot only: point at the package
        # directories themselves (CySkalyr's config finds CySokl through CySokl_DIR).
        f"-DCySkalyr_DIR={(deps[0] / 'lib' / 'cmake' / 'CySkalyr').as_posix()}",
        f"-DCySokl_DIR={(deps[1] / 'lib' / 'cmake' / 'CySokl').as_posix()}",
        "-DANDROID_STL=c++_static",
        f"-DCMAKE_BUILD_TYPE={args.config}",
        "-DCYPYLOR_BUILD_TESTS=ON",
        "-DCYPYLOR_BUILD_EXAMPLES=OFF",
        "-DCYPYLOR_WARNINGS_AS_ERRORS=ON",
    ]
    if args.no_sdl3:
        configure.append("-DCYPYLOR_WITH_SDL3=OFF")
    else:
        configure.append(f"-DCYPYLOR_SDL3_SOURCE_DIR={args.sdl3_dir}")
    run(configure)
    run([cmake, "--build", build_dir] + build_parallel_args())
    print(f"[build_android.py] {args.abi} API {args.api} OK -> {build_dir}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
