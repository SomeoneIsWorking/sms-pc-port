"""Builds the game and its disc window for one system, with SDL built from pinned sources."""

from __future__ import annotations

import json
import subprocess
from dataclasses import dataclass
from pathlib import Path

import archives

ROOT = Path(__file__).resolve().parents[2]
WORK = ROOT / "build" / "release"
DOWNLOADS = WORK / "downloads"

LIBRARIES = (
    (archives.SDL3, ("-DSDL_SHARED=ON", "-DSDL_STATIC=OFF", "-DSDL_TESTS=OFF", "-DSDL_TEST_LIBRARY=OFF",
                     "-DSDL_EXAMPLES=OFF", "-DSDL_INSTALL=ON")),
    (archives.SDL2_COMPAT, ("-DSDL2COMPAT_TESTS=OFF", "-DSDL2COMPAT_INSTALL=ON")),
    (archives.FREETYPE, ("-DBUILD_SHARED_LIBS=OFF", "-DFT_DISABLE_BZIP2=ON", "-DFT_DISABLE_BROTLI=ON",
                         "-DFT_DISABLE_HARFBUZZ=ON", "-DFT_DISABLE_PNG=ON", "-DFT_DISABLE_ZLIB=ON")),
)


@dataclass(frozen=True)
class System:
    """A system to build for: its folder under build/release and the CMake options that select its compiler."""

    name: str
    jobs: int
    options: tuple[str, ...]

    @property
    def folder(self) -> Path:
        return WORK / self.name

    @property
    def prefix(self) -> Path:
        return self.folder / "libraries"


def product() -> dict[str, str]:
    return json.loads((ROOT / "packaging" / "product.json").read_text(encoding="utf-8"))


def slug() -> str:
    return product()["name"].replace(" ", "-")


def run(command: list[str | Path], **options) -> None:
    print("+", *command, flush=True)
    subprocess.run([str(part) for part in command], check=True, **options)


def cmake(system: System, source: Path, build: Path, options: list[str], target: str) -> None:
    run(["cmake", "-S", source, "-B", build, "-G", "Ninja", f"-DCMAKE_PREFIX_PATH={system.prefix}",
         f"-DCMAKE_FIND_ROOT_PATH={system.prefix}", "-DCMAKE_INSTALL_LIBDIR=lib", *system.options, *options])
    run(["cmake", "--build", build, "--parallel", str(system.jobs), "--target", target])


def libraries(system: System) -> None:
    """SDL3, the SDL2 the game links (which runs on SDL3) and FreeType, once per pin."""
    pins = system.prefix / "pins.json"
    wanted = json.dumps([[library.sha256, *options] for library, options in LIBRARIES])
    if pins.is_file() and pins.read_text(encoding="utf-8") == wanted:
        return
    for library, options in LIBRARIES:
        cmake(system, archives.unpack(library, DOWNLOADS), system.folder / library.name,
              ["-DCMAKE_BUILD_TYPE=Release", f"-DCMAKE_INSTALL_PREFIX={system.prefix}", *options], "install")
    pins.write_text(wanted, encoding="utf-8")


def programs(system: System) -> tuple[Path, Path]:
    """The game and its disc window; returns their build folders."""
    libraries(system)
    game, setup = system.folder / "game", system.folder / "setup"
    cmake(system, ROOT, game, ["-DCMAKE_BUILD_TYPE=RelWithDebInfo", "-DSMS_ARCH=64"], "sms")
    cmake(system, ROOT / "setup", setup,
          ["-DCMAKE_BUILD_TYPE=Release", f"-DSETUP_UI_DIR={archives.unpack(archives.SETUP_UI, DOWNLOADS)}",
           f"-DSETUP_UI_RMLUI_DIR={archives.unpack(archives.RMLUI, DOWNLOADS)}"], "sms-setup")
    return game, setup
