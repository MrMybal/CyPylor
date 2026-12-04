"""CySkalyr / CySokl packages for a CyPylor build (never downloaded).

CyPylor always builds against the LATEST CySokl and CySkalyr: the version of the last commit of
the sibling repositories ../CySokl and ../CySkalyr, whatever it is (no minimum version is checked).

Release builds use the official packages installed next to the sibling sources:
  ../CySkalyr/build/install[-shared]            ../CySokl/build/install[-shared]            (Windows)
  ../CySkalyr/build/install-linux[-shared]      ../CySokl/build/install-linux[-shared]      (Linux)
  ../CySkalyr/build/install-android-<abi>[-shared]   ../CySokl/build/install-android-<abi>[-shared]
An official package whose version is not the one of the repository's last commit is refused:
reinstall it with that repository's scripts.

Configurations those packages cannot serve get packages of their own, built out of tree from the
last commit (`git archive HEAD`) into build/deps/ of THIS repository (nothing is written into
CySokl or CySkalyr, and a working tree half-way through a change is never used):
  - MSVC Debug: the debug CRT (/MDd) cannot link a Release (/MD) static library;
  - sanitizers: CySokl and CySkalyr must be instrumented as well.
A new commit in either repository rebuilds them on the next build.

Overrides: CYSKALYR_PREFIX / CYSOKL_PREFIX (installed packages, used as they are), or
CYSKALYR_SOURCE_DIR / CYSOKL_SOURCE_DIR (repositories to use; a directory that is not a git
repository is built as it is).
"""
import hashlib
import io
import os
import platform
import re
import shutil
import subprocess
import tarfile
from pathlib import Path

from _tools import ROOT, find_tool, run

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


def _check(prefix: Path, package: str) -> Path:
    if not prefix.exists() or _version(prefix, package) is None:
        raise SystemExit(f"error: no {package} package in {prefix}. "
                         f"Build it with that repository's scripts (or set {package.upper()}_PREFIX).")
    return prefix


def _latest_version(source: Path, package: str):
    """Version of the last commit of the repository (its working tree when it is not one)."""
    cmake_lists = (source / "CMakeLists.txt").read_text(encoding="utf-8")
    header = re.search(r'"\$\{CMAKE_CURRENT_SOURCE_DIR\}/([^"]*Version\.h)"', cmake_lists)
    if not header:
        return None
    commit = _head_commit(source)
    if commit:
        result = _git(source, "show", f"{commit}:{header.group(1)}")
        text = result.stdout.decode() if result.returncode == 0 else ""
    else:
        text = (source / header.group(1)).read_text(encoding="utf-8")
    parts = dict(re.findall(rf"^#define {package.upper()}_VERSION_(MAJOR|MINOR|PATCH) (\d+)$", text, re.M))
    return tuple(int(parts[k]) for k in ("MAJOR", "MINOR", "PATCH")) if len(parts) == 3 else None


def _official(package: str, name: str) -> Path:
    source = _source_dir(package)
    prefix = _check(source / "build" / name, package)
    installed, latest = _version(prefix, package), _latest_version(source, package)
    if latest and installed != latest:
        raise SystemExit(f"error: {prefix} holds {package} {'.'.join(map(str, installed))}, the last commit of "
                         f"{source} is {'.'.join(map(str, latest))}. Reinstall it with that repository's scripts "
                         f"(or set {package.upper()}_PREFIX).")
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
        return [_check(Path(explicit[0]).resolve(), "CySkalyr"), _check(Path(explicit[1]).resolve(), "CySokl")]

    windows = platform.system() == "Windows"
    if android_abi:
        name = f"install-android-{android_abi}" + ("-shared" if shared else "")
        return [_official("CySkalyr", name), _official("CySokl", name)]

    if not ((windows and config == "Debug") or asan):
        name = ("install" if windows else f"install-{_host_tag()}") + ("-shared" if shared else "")
        return [_official("CySkalyr", name), _official("CySokl", name)]

    generator = [] if windows else ["-G", "Ninja"]
    cysokl = _check(_build_variant("CySokl", _source_dir("CySokl"), config, shared, asan, generator, []), "CySokl")
    cyskalyr = _check(_build_variant("CySkalyr", _source_dir("CySkalyr"), config, shared, asan, generator, [cysokl]),
                      "CySkalyr")
    return [cyskalyr, cysokl]


def _config_dir(prefix: Path, package: str) -> Path:
    return next(Path(prefix).rglob(f"{package}ConfigVersion.cmake")).parent


def dependency_args(prefixes) -> list[str]:
    """CMake arguments selecting exactly these [CySkalyr, CySokl] packages.

    CySkalyr_DIR / CySokl_DIR are given explicitly: a build directory configured earlier keeps
    them in its cache, and would otherwise go on using an older package found there.
    """
    cyskalyr, cysokl = (Path(p) for p in prefixes)
    return ["-DCMAKE_PREFIX_PATH=" + ";".join(Path(p).as_posix() for p in prefixes),
            f"-DCySkalyr_DIR={_config_dir(cyskalyr, 'CySkalyr').as_posix()}",
            f"-DCySokl_DIR={_config_dir(cysokl, 'CySokl').as_posix()}"]
