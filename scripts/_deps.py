"""CySkalyr / CySokl packages for a CyPylor build (never downloaded).

Release builds use the packages installed next to the sibling sources:
  ../CySkalyr/build/install[-shared]            ../CySokl/build/install[-shared]            (Windows)
  ../CySkalyr/build/install-linux[-shared]      ../CySokl/build/install-linux[-shared]      (Linux)
  ../CySkalyr/build/install-android-<abi>       ../CySokl/build/install-android-<abi>       (Android)

Configurations those packages cannot serve get packages of their own, built out of tree from the
sibling repositories into build/deps/ of THIS repository (nothing is written into CySokl or
CySkalyr):
  - MSVC Debug: the debug CRT (/MDd) cannot link a Release (/MD) static library;
  - sanitizers: CySokl and CySkalyr must be instrumented as well.
They are built from the LAST COMMIT of each repository (git archive HEAD), never from its working
tree, which may be half-way through a change; a new commit rebuilds them.
Overrides: CYSKALYR_PREFIX / CYSOKL_PREFIX (installed packages, used as they are), or
CYSKALYR_SOURCE_DIR / CYSOKL_SOURCE_DIR (repositories to build the variants from; a directory that
is not a git repository is built as it is).
"""
import hashlib
import io
import os
import platform
import shutil
import subprocess
import tarfile
from pathlib import Path

from _tools import ROOT, find_tool, run

REQUIRED_CYSKALYR = (0, 6)
REQUIRED_CYSOKL = (0, 2)


def _version(prefix: Path, package: str):
    for version_file in prefix.rglob(f"{package}ConfigVersion.cmake"):
        for line in version_file.read_text(encoding="utf-8").splitlines():
            if line.startswith('set(PACKAGE_VERSION "'):
                return tuple(int(x) for x in line.split('"')[1].split("."))
    return None


def _host_tag() -> str:
    return {"Windows": "windows", "Linux": "linux", "Darwin": "macos"}.get(platform.system(), platform.system().lower())


def _source_dir(package: str) -> Path:
    explicit = os.environ.get(f"{package.upper()}_SOURCE_DIR")
    path = Path(explicit).resolve() if explicit else (ROOT.parent / package)
    if not (path / "CMakeLists.txt").exists():
        raise SystemExit(f"error: {package} sources not found at {path} (set {package.upper()}_SOURCE_DIR)")
    return path


def _git(source: Path, *args: str) -> subprocess.CompletedProcess:
    # safe.directory: the repository may belong to another user (a Windows drive seen from WSL);
    # it is only read.
    return subprocess.run(["git", "-c", f"safe.directory={source.as_posix()}", "-C", str(source), *args],
                          capture_output=True)


def _head_commit(source: Path) -> str | None:
    if shutil.which("git") is None:
        return None
    result = _git(source, "rev-parse", "--verify", "HEAD")
    return result.stdout.decode().strip() if result.returncode == 0 else None


def _export_commit(source: Path, commit: str, destination: Path) -> None:
    result = _git(source, "archive", "--format=tar", commit)
    if result.returncode != 0:
        raise SystemExit(f"error: git archive {commit} failed in {source}: {result.stderr.decode().strip()}")
    destination.mkdir(parents=True)
    with tarfile.open(fileobj=io.BytesIO(result.stdout)) as archive:
        if hasattr(tarfile, "data_filter"):
            archive.extractall(destination, filter="data")
        else:
            archive.extractall(destination)


def _fingerprint(source: Path) -> str:
    digest = hashlib.sha256()
    files = [source / "CMakeLists.txt", *sorted((source / "cmake").rglob("*")),
             *sorted((source / "include").rglob("*.h")), *sorted((source / "src").rglob("*"))]
    for path in files:
        if path.is_file():
            digest.update(path.relative_to(source).as_posix().encode())
            digest.update(path.read_bytes())
    return digest.hexdigest()


def _check(prefix: Path, package: str, required) -> Path:
    version = _version(prefix, package) if prefix.exists() else None
    if version is None or version[0] != required[0] or version[:2] < required:
        found = ".".join(map(str, version)) if version else "nothing"
        raise SystemExit(f"error: {package} >= {required[0]}.{required[1]} needed in {prefix}, found {found}. "
                         f"Rebuild it with that repository's scripts/build.py (or build_android.py).")
    return prefix


def _build_variant(package: str, source: Path, config: str, shared: bool, asan: bool, generator: list,
                   prefix_path: list) -> Path:
    parts = [package.lower(), _host_tag(), config.lower()]
    parts += [flag for flag, on in (("shared", shared), ("asan", asan)) if on]
    variant = ROOT / "build" / "deps" / "-".join(parts)
    prefix = variant / "prefix"
    stamp = variant / "fingerprint.txt"
    commit = _head_commit(source)
    fingerprint = f"commit {commit}" if commit else _fingerprint(source)
    if stamp.exists() and stamp.read_text(encoding="utf-8").strip() == fingerprint and _version(prefix, package):
        return prefix
    origin = f"commit {commit[:12]}" if commit else "working tree (not a git repository)"
    print(f"[cypylor] building {package} ({'-'.join(parts[1:])}) from {origin} into {variant.relative_to(ROOT)}",
          flush=True)
    for stale in (variant / "src", variant / "build", prefix):
        if stale.exists():
            shutil.rmtree(stale)
    if commit:
        _export_commit(source, commit, variant / "src")
        source = variant / "src"
    cmake = find_tool("cmake")
    key = package.upper()
    cmd = [cmake, "-S", source, "-B", variant / "build", f"-DCMAKE_BUILD_TYPE={config}",
           f"-D{key}_BUILD_TESTS=OFF", f"-D{key}_BUILD_EXAMPLES=OFF", f"-D{key}_BUILD_MEASUREMENTS=OFF",
           f"-D{key}_INSTALL=ON", f"-D{key}_BUILD_SHARED={'ON' if shared else 'OFF'}",
           f"-D{key}_SANITIZE_ADDRESS={'ON' if asan else 'OFF'}", *generator]
    if prefix_path:
        cmd.append("-DCMAKE_PREFIX_PATH=" + ";".join(p.as_posix() for p in prefix_path))
    run(cmd)
    run([cmake, "--build", variant / "build", "--config", config, "--parallel"])
    run([cmake, "--install", variant / "build", "--config", config, "--prefix", prefix])
    stamp.write_text(fingerprint + "\n", encoding="utf-8")
    return prefix


def dependency_prefixes(*, config: str = "Release", shared: bool = False, asan: bool = False,
                        android_abi: str | None = None) -> list[Path]:
    """[CySkalyr prefix, CySokl prefix] for this configuration (building variants when needed)."""
    explicit = (os.environ.get("CYSKALYR_PREFIX"), os.environ.get("CYSOKL_PREFIX"))
    if all(explicit):
        return [_check(Path(explicit[0]).resolve(), "CySkalyr", REQUIRED_CYSKALYR),
                _check(Path(explicit[1]).resolve(), "CySokl", REQUIRED_CYSOKL)]

    if android_abi:
        name = f"install-android-{android_abi}" + ("-shared" if shared else "")
        return [_check(_source_dir("CySkalyr") / "build" / name, "CySkalyr", REQUIRED_CYSKALYR),
                _check(_source_dir("CySokl") / "build" / name, "CySokl", REQUIRED_CYSOKL)]

    windows = platform.system() == "Windows"
    if not ((windows and config == "Debug") or asan):
        name = ("install" if windows else f"install-{_host_tag()}") + ("-shared" if shared else "")
        return [_check(_source_dir("CySkalyr") / "build" / name, "CySkalyr", REQUIRED_CYSKALYR),
                _check(_source_dir("CySokl") / "build" / name, "CySokl", REQUIRED_CYSOKL)]

    generator = [] if windows else ["-G", "Ninja"]
    cysokl = _check(_build_variant("CySokl", _source_dir("CySokl"), config, shared, asan, generator, []),
                    "CySokl", REQUIRED_CYSOKL)
    cyskalyr = _check(_build_variant("CySkalyr", _source_dir("CySkalyr"), config, shared, asan, generator, [cysokl]),
                      "CySkalyr", REQUIRED_CYSKALYR)
    return [cyskalyr, cysokl]


def prefix_path_arg(prefixes) -> str:
    return "-DCMAKE_PREFIX_PATH=" + ";".join(Path(p).as_posix() for p in prefixes)
