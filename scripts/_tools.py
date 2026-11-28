"""Shared helpers for the CyPylor scripts (tool discovery, logging, command execution)."""
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

_VS_CMAKE_DIRS = [
    Path(r"C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"),
    Path(r"C:\Program Files\Microsoft Visual Studio\2022\Professional\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"),
    Path(r"C:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"),
]
_VS_NINJA_DIRS = [p.parent.parent / "Ninja" for p in _VS_CMAKE_DIRS]


def find_tool(name: str) -> str:
    """Finds cmake / ctest / ninja on PATH, then inside Visual Studio 2022."""
    found = shutil.which(name)
    if found:
        return found
    exe = f"{name}.exe"
    for directory in _VS_CMAKE_DIRS + _VS_NINJA_DIRS:
        candidate = directory / exe
        if candidate.exists():
            return str(candidate)
    raise RuntimeError(f"{name} not found (PATH or Visual Studio 2022)")


def default_preset() -> str:
    return "windows-msvc-release" if os.name == "nt" else "unix-release"


def run(cmd, cwd=ROOT, env=None) -> None:
    printable = " ".join(str(c) for c in cmd)
    print(f"[cypylor] $ {printable}", flush=True)
    result = subprocess.run([str(c) for c in cmd], cwd=str(cwd), env=env)
    if result.returncode != 0:
        print(f"[cypylor] FAILED ({result.returncode}): {printable}", flush=True)
        sys.exit(result.returncode)


def build_parallel_args() -> list:
    return ["--parallel", str(os.cpu_count() or 4)]
