"""The game's HD movie installer against patches made and checked by tools/media, served from this computer.

Usage: test_movie_installer.py PROGRAM, the built sms_movie_installer_test.
"""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import unittest

MEDIA = Path(__file__).resolve().parents[4] / "tools" / "media"
sys.path[:0] = [str(MEDIA), str(MEDIA / "tests")]
from install_cutscenes import installed
from movie_patch import make
from test_movie_patch import movie

NAMES = ("one", "two", "three")


class Handler(SimpleHTTPRequestHandler):
    """Serves a file from the byte asked for, at most `limit` bytes before the line breaks."""
    served = []
    limit = None

    def do_GET(self):
        data = (Path(self.directory) / self.path[1:]).read_bytes()
        asked = self.headers.get("Range")
        start = int(asked.removeprefix("bytes=").removesuffix("-")) if asked else 0
        self.served.append((self.path, start))
        self.send_response(206 if asked else 200)
        if asked:
            self.send_header("Content-Range", "bytes %d-%d/%d" % (start, len(data) - 1, len(data)))
        self.send_header("Content-Length", str(len(data) - start))
        self.end_headers()
        self.wfile.write(data[start:][:self.limit])

    def log_message(self, *_):
        pass


class InstallerTests(unittest.TestCase):
    program = None

    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.out = self.root / "pack"
        self.patches = self.root / "patches"
        data = self.root / "disc" / "data"
        data.mkdir(parents=True)
        enhanced = self.root / "hd.thp"
        enhanced.write_bytes(movie(True))
        server = ThreadingHTTPServer(("127.0.0.1", 0), partial(Handler, directory=self.patches))
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        Handler.served.clear()
        Handler.limit = None
        movies = []
        for name in NAMES:
            original = data / (name + ".thp")
            original.write_bytes(movie())
            identity = make(original, enhanced, self.patches / name)
            url = "http://127.0.0.1:%d/%s" % (server.server_port, name)
            movies.append(dict(identity, disc_path="data/%s.thp" % name, patch_file=name, url=url))
        self.catalog = dict(schema=1, release="test", movies=movies)
        (self.root / "catalog.json").write_text(json.dumps(self.catalog))

    def install(self):
        run = subprocess.run([self.program, self.root / "catalog.json", self.root / "disc", self.out],
                             capture_output=True, text=True, timeout=30)
        return run.returncode, run.stdout.strip()

    def test_the_pack_is_the_one_the_tools_make(self):
        self.assertEqual(self.install(), (0, ""))
        self.assertTrue(installed(self.out, self.catalog))
        self.assertEqual(len([p for p in self.out.rglob("*") if p.is_file()]), len(NAMES) + 2)

    def test_a_failed_install_goes_on_where_it_stopped(self):
        patch = self.patches / "two"
        good = patch.read_bytes()
        patch.write_bytes(good[:-1] + b"X")
        self.assertEqual(self.install(), (1, "No download"))
        self.assertFalse(installed(self.out, self.catalog))
        patch.write_bytes(good)
        Handler.served.clear()
        self.assertEqual(self.install(), (0, ""))
        self.assertEqual(Handler.served, [("/two", 0), ("/three", 0)])
        self.assertTrue(installed(self.out, self.catalog))

    def test_a_line_that_breaks_goes_on_from_the_byte_it_reached(self):
        Handler.limit = 500
        self.assertEqual(self.install(), (0, ""))
        self.assertTrue(installed(self.out, self.catalog))
        self.assertEqual(Handler.served[:2], [("/one", 0), ("/one", 500)])

    def test_another_disc_is_refused(self):
        (self.root / "disc" / "data" / "one.thp").write_bytes(movie() + b"other")
        self.assertEqual(self.install(), (1, "Other disc"))
        self.assertEqual(Handler.served, [])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("program", type=Path)
    InstallerTests.program = parser.parse_args().program.resolve()
    unittest.main(argv=sys.argv[:1])
