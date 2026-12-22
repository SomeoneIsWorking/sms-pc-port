"""Lays out what the player gets, and packs it. No game data goes in."""

from __future__ import annotations

import datetime
import json
import os
import re
import shutil
import subprocess
import tarfile
import zipfile
from pathlib import Path

import archives
import build

ROOT = build.ROOT
OUTPUT = build.WORK / "packages"
NEWEST_RUNTIME = {"GLIBC": (2, 35), "GLIBCXX": (3, 4, 30), "CXXABI": (1, 3, 13)}
VERSION_NEED = re.compile(r"\((GLIBC|GLIBCXX|CXXABI)_(\d+(?:\.\d+)*)\)")
LICENCES = {
    "LICENSE": ROOT / "LICENSE",
    "zstd.txt": ROOT / "zstd" / "LICENSE",
    "port-assets.txt": ROOT / "port-assets" / "LICENSE",
    "lucent.txt": ROOT / "lucent" / "LICENSE",
}
LIBRARY_LICENCES = {
    "SDL3.txt": (archives.SDL3, "LICENSE.txt"),
    "sdl2-compat.txt": (archives.SDL2_COMPAT, "LICENSE.txt"),
    "FreeType.txt": (archives.FREETYPE, "docs/FTL.TXT"),
    "RmlUi.txt": (archives.RMLUI, "LICENSE.txt"),
    "setup-ui.txt": (archives.SETUP_UI, "LICENSE"),
    "DejaVu.txt": (archives.DEJAVU, "LICENSE"),
}


def filled(template: str) -> str:
    product = build.product()
    text = (ROOT / "packaging" / template).read_text(encoding="utf-8")
    values = {"NAME": product["name"], "SLUG": build.slug(), "VERSION": product["version"],
              "REPOSITORY": product["repository"], "SUMMARY": product["summary"],
              "DATE": datetime.datetime.now(datetime.timezone.utc).date().isoformat()}
    values |= {f"DISC_{name.upper()}": str(value) for name, value in product["disc"].items()}
    for name, value in values.items():
        text = text.replace(f"@{name}@", value)
    return text


def launcher_file() -> str:
    """The repository's recomplauncher.json (launchers read it there too), which has to name the product as product.json does."""
    text = (ROOT / "recomplauncher.json").read_text(encoding="utf-8")
    product, disc = build.product(), build.product()["disc"]
    given = json.loads(text)
    game = given["inputs"][0]
    if ((given["name"], given["repo"]) != (product["name"], product["repository"])
            or game["check"]["ids"] != [disc["id"]]
            or game["dumps"] != [{"name": disc["edition"], "size": disc["size"], "crc32": disc["crc32"]}]
            or f"{build.slug()}.exe" not in given["start"]["program"]):
        raise SystemExit("[release] recomplauncher.json does not name the product or disc of packaging/product.json")
    return text


def check_readme() -> None:
    disc = build.product()["disc"]
    readme = (ROOT / "README.md").read_text(encoding="utf-8")
    for value in (disc["id"], disc["crc32"], disc["edition"]):
        if value not in readme:
            raise SystemExit(f"[release] README.md does not name the disc's {value} (packaging/product.json)")


def default_settings() -> str:
    """The checkout's settings.txt, drawing at the screen's own resolution."""
    text = (ROOT / "settings.txt").read_text(encoding="utf-8")
    changed = text.replace("# resolution = 1\n", "resolution = auto\n")
    if changed == text:
        raise SystemExit("[release] settings.txt has no '# resolution = 1' line to set")
    return changed


def beside_the_programs(folder: Path) -> None:
    """The files both systems' programs look for in their own folder."""
    check_readme()
    (folder / "default-settings.txt").write_text(default_settings(), encoding="utf-8")
    shutil.copy2(archives.unpack(archives.DEJAVU, build.DOWNLOADS) / "ttf" / "DejaVuSans.ttf", folder)


def licences(folder: Path) -> None:
    folder.mkdir(parents=True)
    for name, source in LICENCES.items():
        shutil.copy2(source, folder / name)
    for name, (archive, path) in LIBRARY_LICENCES.items():
        shutil.copy2(archives.unpack(archive, build.DOWNLOADS) / path, folder / name)


def package_name(system: str) -> str:
    return f"{build.slug()}-{build.product()['version']}-{system}"


def linux_folder(game: Path, setup: Path, prefix: Path) -> Path:
    """The AppDir, which the tarball holds as it is."""
    folder = build.WORK / "linux" / "package" / package_name("linux-x86_64")
    shutil.rmtree(folder.parent, ignore_errors=True)
    programs = folder / "usr" / "bin"
    programs.mkdir(parents=True)
    for program in (game / "sms", setup / "sms-setup"):
        subprocess.run(["strip", "--strip-debug", "-o", programs / program.name, program], check=True)
    beside_the_programs(programs)
    slug = build.slug()
    for path, text in {
        folder / "recomplauncher.json": launcher_file(),
        folder / "usr/share/applications" / f"{slug}.desktop": filled("game.desktop"),
        folder / "usr/share/metainfo" / "io.github.someoneisworking.sms_pc_port.appdata.xml": filled("game.metainfo.xml"),
        folder / "usr/share/icons/hicolor/scalable/apps" / f"{slug}.svg": filled("icon.svg"),
    }.items():
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    licences(folder / "usr" / "share" / "licenses" / slug)

    tools = build.DOWNLOADS / "tools"
    shutil.rmtree(tools, ignore_errors=True)
    tools.mkdir(parents=True)
    deployer = archives.fetch(archives.LINUXDEPLOY, build.DOWNLOADS)
    deployer.chmod(0o755)
    subprocess.run([deployer, "--appimage-extract"], cwd=tools, check=True, stdout=subprocess.DEVNULL)
    shutil.copy2(archives.unpack(archives.PATCHELF, build.DOWNLOADS) / "bin" / "patchelf",
                 tools / "squashfs-root" / "usr" / "bin" / "patchelf")
    # SDL2 opens SDL3 by name, which no dependency scan sees.
    build.run([tools / "squashfs-root" / "AppRun", "--appdir", folder,
               "--executable", programs / "sms", "--executable", programs / "sms-setup",
               "--library", prefix / "lib" / "libSDL3.so.0"],
              env={**os.environ, "NO_STRIP": "1", "LD_LIBRARY_PATH": str(prefix / "lib")})
    check_runtime(folder)
    return folder


def check_runtime(folder: Path) -> None:
    """Refuses a program or library that needs a newer C or C++ runtime than Ubuntu 22.04's."""
    problems = []
    for path in sorted(folder.rglob("*")):
        if path.is_symlink() or not path.is_file() or path.open("rb").read(4) != b"\x7fELF":
            continue
        listed = subprocess.run(["objdump", "-T", path], check=True, capture_output=True, text=True).stdout
        for name, version in set(VERSION_NEED.findall(listed)):
            if tuple(map(int, version.split("."))) > NEWEST_RUNTIME[name]:
                problems.append(f"{path.relative_to(folder)} needs {name}_{version}")
    if problems:
        raise SystemExit("[release] " + "\n[release] ".join(problems))


def linux_packages(folder: Path) -> list[Path]:
    OUTPUT.mkdir(parents=True, exist_ok=True)
    name = folder.name
    tarball = OUTPUT / f"{name}.tar.xz"
    with tarfile.open(tarball, "w:xz") as bundle:
        bundle.add(folder, name)
    tool = archives.fetch(archives.APPIMAGETOOL, build.DOWNLOADS)
    tool.chmod(0o755)
    owner, repository = build.product()["repository"].split("/")
    updates = f"gh-releases-zsync|{owner}|{repository}|latest|{build.slug()}-*-linux-x86_64.AppImage.zsync"
    image = OUTPUT / f"{name}.AppImage"
    build.run([tool, "--updateinformation", updates, folder, image], cwd=OUTPUT,
              env={**os.environ, "APPIMAGE_EXTRACT_AND_RUN": "1", "ARCH": "x86_64"})
    zsync = OUTPUT / f"{name}.AppImage.zsync"
    if not zsync.is_file():
        raise SystemExit("[release] appimagetool made no .zsync: is zsyncmake installed?")
    return [image, zsync, tarball]


def windows_package(game: Path, setup: Path, prefix: Path) -> list[Path]:
    OUTPUT.mkdir(parents=True, exist_ok=True)
    name = package_name("windows-x86_64")
    folder = build.WORK / "windows" / "package" / name
    shutil.rmtree(folder.parent, ignore_errors=True)
    folder.mkdir(parents=True)
    strip = archives.unpack(archives.LLVM_MINGW, build.DOWNLOADS) / "bin" / "x86_64-w64-mingw32-strip"
    for source, target in ((game / "sms.exe", f"{build.slug()}.exe"), (setup / "sms-setup.exe", "sms-setup.exe")):
        subprocess.run([strip, "--strip-debug", "-o", folder / target, source], check=True)
    for library in ("SDL3.dll", "SDL2.dll"):
        shutil.copy2(prefix / "bin" / library, folder / library)
    beside_the_programs(folder)
    (folder / "recomplauncher.json").write_text(launcher_file(), encoding="utf-8")
    licences(folder / "licenses")
    bundle = OUTPUT / f"{name}.zip"
    with zipfile.ZipFile(bundle, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for path in sorted(folder.rglob("*")):
            if path.is_file():
                archive.write(path, path.relative_to(folder))
    return [bundle]
