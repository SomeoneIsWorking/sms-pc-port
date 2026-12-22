#!/usr/bin/env python3
"""Builds the release packages into build/release/packages. No game data goes in them.

  linux    the AppImage (with its .zsync) and the tarball, inside the shared Ubuntu 22.04 image
  windows  the zip, cross-compiled with llvm-mingw

The Linux build needs podman and a checkout of github.com/SomeoneIsWorking/ubuntu-build-image
(--image-dir). Downloads are pinned in archives.py and kept in build/release/downloads.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

import archives
import build
import package

INSIDE = "linux-inside"


def linux(image_dir: Path, jobs: int) -> None:
    sys.path.insert(0, str(image_dir))
    import ubuntu_build_image

    tag = ubuntu_build_image.ensure("podman")
    home = build.WORK / "linux-home"
    home.mkdir(parents=True, exist_ok=True)
    build.run(["podman", "run", "--rm", *ubuntu_build_image.run_options("podman"),
               "-v", f"{build.ROOT}:{build.ROOT}", "-w", build.ROOT, "-e", f"HOME={home}",
               tag, "python3", "tools/release/release.py", INSIDE, "--jobs", str(jobs)])


def linux_inside(jobs: int) -> None:
    # Ubuntu 22.04's libstdc++ has no <format>; libc++ goes into each program.
    system = build.System("linux", jobs, ("-DCMAKE_CXX_FLAGS=-stdlib=libc++",
                                          "-DCMAKE_EXE_LINKER_FLAGS=-stdlib=libc++ -static-libstdc++"))
    game, setup = build.programs(system)
    report(package.linux_packages(package.linux_folder(game, setup, system.prefix)))


def windows(jobs: int) -> None:
    compiler = archives.unpack(archives.LLVM_MINGW, build.DOWNLOADS)
    toolchain = build.ROOT / "cmake" / "toolchains" / "llvm-mingw-x86_64.cmake"
    system = build.System("windows", jobs, (f"-DCMAKE_TOOLCHAIN_FILE={toolchain}", f"-DLLVM_MINGW_ROOT={compiler}",
                                            f"-DTARGET_PLATFORM_DIR={archives.unpack(archives.TARGET_PLATFORM, build.DOWNLOADS)}"))
    game, setup = build.programs(system)
    report(package.windows_package(game, setup, system.prefix))


def report(packages: list[Path]) -> None:
    for path in packages:
        print(f"[release] {path.relative_to(build.ROOT)} ({path.stat().st_size / 1e6:.1f} MB)")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("system", choices=("linux", "windows", INSIDE))
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--image-dir", type=Path, default=build.ROOT.parent / "shared" / "ubuntu-build-image")
    args = parser.parse_args()
    if args.system == "linux":
        linux(args.image_dir, args.jobs)
    elif args.system == "windows":
        windows(args.jobs)
    else:
        linux_inside(args.jobs)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
