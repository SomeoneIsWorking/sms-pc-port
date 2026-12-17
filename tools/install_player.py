#!/usr/bin/env python3
"""Install a Linux build as a player folder, on this computer or another one over ssh.

usage: tools/install_player.py --disc IMAGE [--build DIR] [--dest DIR] [--host HOST] [--icon PNG]

Copies the build's `sms` and the checkout's assets/ and mods/ into DEST, adds settings.txt and
bindings.txt only where DEST has none (the player's own are kept), and writes a menu entry
(~/.local/share/applications/sms-pc-port.desktop) and a Desktop entry that run `sms IMAGE` in
DEST, where the game finds its assets, mods and settings. IMAGE and DEST are paths on the computer
installed to; `~` there is that computer's home. The icon is the game's memory-card Mario head:
--icon, else made from IMAGE by tools/extract_icon.py (an .iso, .gcm or .ciso on this computer).
With --host the files go over rsync and the entries over ssh; HOST needs rsync.
"""
import argparse
import os
import shlex
import subprocess
import sys
import tempfile

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)
SCRATCH = os.path.join(ROOT, "scratch", "install-player")
ENTRY_NAME = "sms-pc-port.desktop"
KEEP_PLAYER_FILES = ("settings.txt", "bindings.txt")
TREES = ("assets", "mods")


class Target:
    """The computer installed to: this one, or HOST over ssh."""

    def __init__(self, host):
        self.host = host

    def shell(self, script, data=None):
        argv = ["ssh", self.host, script] if self.host else ["sh", "-c", script]
        return subprocess.run(argv, input=data, check=True, capture_output=True).stdout.decode().strip()

    def expand(self, path):
        if path == "~" or path.startswith("~/"):
            return self.shell('printf %s "$HOME"') + path[1:]
        return path

    def desktop_dir(self):
        return self.shell('xdg-user-dir DESKTOP 2>/dev/null || printf %s "$HOME/Desktop"')

    def copy(self, sources, dest, extra=()):
        where = f"{self.host}:{dest}" if self.host else dest
        subprocess.run(["rsync", "-a", "-s", *extra, *sources, where], check=True)

    def write(self, path, text, mode="644"):
        q = shlex.quote(path)
        self.shell(f"mkdir -p \"$(dirname {q})\" && cat > {q} && chmod {mode} {q}", text.encode())


def icon_png(args, scratch):
    if args.icon:
        return args.icon
    if args.host or not os.path.isfile(args.disc):
        sys.exit("install_player: --icon PNG is needed when IMAGE is on another computer")
    out = os.path.join(scratch, "sms.png")
    subprocess.run([sys.executable, os.path.join(TOOLS, "extract_icon.py"), "--disc", args.disc, "--png", out],
                   check=True)
    return out


def exec_arg(arg):
    """One Exec argument, quoted as the Desktop Entry specification asks."""
    for c in '\\"`$':
        arg = arg.replace(c, "\\" + c)
    return f'"{arg}"'.replace("\\", "\\\\")


def entry(dest, disc):
    exe = os.path.join(dest, "sms")
    return "\n".join([
        "[Desktop Entry]",
        "Type=Application",
        "Name=Super Mario Sunshine",
        "Comment=Super Mario Sunshine native PC port, playing the disc image in place",
        f"Exec={exec_arg(exe)} {exec_arg(disc)}",
        f"TryExec={exe}",
        f"Path={dest}",
        f"Icon={os.path.join(dest, 'sms.png')}",
        "Terminal=false",
        "Categories=Game;",
        "",
    ])


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0], epilog=__doc__.split("\n", 2)[2],
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--disc", required=True, help="the GMSE01 disc image the entries play, on the target")
    ap.add_argument("--build", default=os.path.join(ROOT, "build", "linux-64"),
                    help="the build folder holding sms (default: build/linux-64)")
    ap.add_argument("--dest", default="~/Games/sms-pc-port", help="the player folder (default: ~/Games/sms-pc-port)")
    ap.add_argument("--host", help="install on this ssh host instead of this computer")
    ap.add_argument("--icon", help="the icon PNG (default: made from --disc)")
    args = ap.parse_args()

    exe = os.path.join(args.build, "sms")
    if not os.access(exe, os.X_OK):
        sys.exit(f"install_player: no build at {exe}; run ./build.sh first")
    checkout = os.path.dirname(os.path.dirname(os.path.abspath(args.build)))
    target = Target(args.host)
    dest = target.expand(args.dest).rstrip("/")
    disc = target.expand(args.disc)
    target.shell(f"mkdir -p {shlex.quote(dest)}")
    os.makedirs(SCRATCH, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=SCRATCH) as scratch:
        target.copy([icon_png(args, scratch)], dest + "/sms.png")
    target.copy([exe], dest + "/")
    for tree in TREES:
        target.copy([os.path.join(checkout, tree) + "/"], f"{dest}/{tree}/")
    keep = [os.path.join(checkout, f) for f in KEEP_PLAYER_FILES if os.path.isfile(os.path.join(checkout, f))]
    target.copy(keep, dest + "/", extra=["--ignore-existing"])
    text = entry(dest, disc)
    menu = target.expand("~/.local/share/applications/" + ENTRY_NAME)
    desktop = os.path.join(target.desktop_dir(), ENTRY_NAME)
    target.write(menu, text)
    target.write(desktop, text, mode="755")
    print(f"installed {dest} ({args.host or 'this computer'}); entries {menu}, {desktop}")


if __name__ == "__main__":
    main()
