"""The pinned downloads a release is built from, and how they are fetched and unpacked."""

from __future__ import annotations

import hashlib
import shutil
import tarfile
import urllib.request
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class Archive:
    name: str
    version: str
    url: str
    sha256: str


def github_commit(repository: str, commit: str, sha256: str) -> Archive:
    return Archive(repository.split("/")[1], commit[:12], f"https://github.com/{repository}/archive/{commit}.tar.gz", sha256)


# release-3.4.16 with a WM_NAME the AppImage catalog can find (fork branch xmen2/release-3.4.16)
SDL3 = github_commit("SomeoneIsWorking/SDL", "59848d8c7f9f5e1a742bac56d3838fb22e75eeb5",
                     "7bb8d349992074f41bf0aa1e73878e49379af7379e087412a270382e60b66071")
SDL2_COMPAT = Archive(
    "sdl2-compat", "2.32.74",
    "https://github.com/libsdl-org/sdl2-compat/releases/download/release-2.32.74/sdl2-compat-2.32.74.tar.gz",
    "ec68abde77e2e459c8abc4f9587b8976b5d2a657b2bfda2fb3a079b0f8924588")
FREETYPE = Archive(
    "freetype", "2.14.1",
    "https://github.com/freetype/freetype/archive/refs/tags/VER-2-14-1.tar.gz",
    "44bd69d1f0750603410cfd4f26f1c5523c5a3a087a2dfa8639b757dc7c6677be")
RMLUI = github_commit("mikke89/RmlUi", "ba95ffe8bfb6370efb2cdcca927eaad4710c5413",
                      "1541ef5577115e9368f8ed389b29f0925ef6572f326a33d378ea16c3cfa2cde8")
SETUP_UI = github_commit("SomeoneIsWorking/setup-ui", "068d38d7481fb7c92afc335bfd75f0a2bb9dd2e7",
                         "8893ee7def1dc74953dc888852eb1910cf01aae451942ae2040cc312af3192eb")
TARGET_PLATFORM = github_commit("SomeoneIsWorking/target-platform", "52ee8d91013a05b29de9e0c12a551309dabbf115",
                                "d16f30c22357fea3de1db46076544a0612de88ba3b8e775a07e02cc4c241aedd")
DEJAVU = Archive("dejavu-fonts", "2.37",
                 "https://github.com/dejavu-fonts/dejavu-fonts/releases/download/version_2_37/"
                 "dejavu-fonts-ttf-2.37.tar.bz2",
                 "fa9ca4d13871dd122f61258a80d01751d603b4d3ee14095d65453b4e846e17d7")

LLVM_MINGW = Archive(
    "llvm-mingw", "20260922",
    "https://github.com/mstorsjo/llvm-mingw/releases/download/20260922/"
    "llvm-mingw-20260922-ucrt-ubuntu-22.04-x86_64.tar.xz",
    "bb7bb7654b33d5aa8712acb837c963b2e0c56352560c76105270a3268c665c21")
LINUXDEPLOY = Archive(
    "linuxdeploy", "1-alpha-20251107-1",
    "https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/linuxdeploy-x86_64.AppImage",
    "c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d")
APPIMAGETOOL = Archive(
    "appimagetool", "1.9.1",
    "https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage",
    "ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0")
# linuxdeploy's own patchelf writes libraries that crash the loader; 0.19 and later do not.
PATCHELF = Archive(
    "patchelf", "0.19.1",
    "https://github.com/NixOS/patchelf/releases/download/0.19.1/patchelf-0.19.1-x86_64.tar.gz",
    "a6818fef80128fb354423234ecacdcca3e993913d774e5d8346bc63f70fed4cf")


def fetch(archive: Archive, cache: Path) -> Path:
    """The downloaded file, checked against its SHA-256."""
    cache.mkdir(parents=True, exist_ok=True)
    path = cache / f"{archive.name}-{archive.version}-{archive.url.rsplit('/', 1)[1]}"
    if not path.is_file():
        partial = path.with_name(path.name + ".part")
        print(f"[release] downloading {archive.url}", flush=True)
        with urllib.request.urlopen(archive.url) as response, partial.open("wb") as out:
            shutil.copyfileobj(response, out)
        partial.replace(path)
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    if digest != archive.sha256:
        raise SystemExit(f"[release] {path} has SHA-256 {digest}, not {archive.sha256}: delete it to download it again")
    return path


def unpack(archive: Archive, cache: Path) -> Path:
    """The archive's folder, unpacked once."""
    destination = cache / "unpacked" / f"{archive.name}-{archive.version}"
    if not destination.is_dir():
        partial = destination.with_name(destination.name + ".part")
        shutil.rmtree(partial, ignore_errors=True)
        with tarfile.open(fetch(archive, cache)) as bundle:
            bundle.extractall(partial, filter="data")
        partial.rename(destination)
    children = list(destination.iterdir())
    return children[0] if len(children) == 1 and children[0].is_dir() else destination
