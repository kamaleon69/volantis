"""Host-side tests for the in-app update: reading, downloading, checking and installing."""

import hashlib
import http.server
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import threading
import unittest
import zipfile

from test_volantis_hosts import STUB_DEBUG

ROOT = Path(__file__).resolve().parents[1]
MAIN = r"""
#include "update/Updater.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace update;
int main(int argc, char** argv)
{
    const std::string sha(64, 'a');
    const std::string good = "version=1.2.0\r\nvita.file=Volantis-Vita-1.2.0.vpk\nvita.size=10\nvita.sha256=" + sha + "\nnotes.es=Hola = ya\nnotes.en=Hi\nfuture=1\nandroid.file=Volantis.apk\nandroid.size=5\n";
    Release r;
    assert(parseRelease(good, "es", r) && r.version == "1.2.0" && r.notes == "Hola = ya" && r.size == 10);
    assert(parseRelease(good, "fr", r) && r.notes == "Hi");
    for (auto change : { std::pair<const char*, const char*> { "1.2.0\r", "1.2" }, { "Volantis-Vita", "../x" }, { "Volantis-Vita", "a/b" }, { "size=10", "size=0" }, { "size=10", "size=999999999" }, { "aaaa", "zz" } })
    {
        std::string bad = good;
        bad.replace(bad.find(change.first), std::strlen(change.first), change.second);
        assert(!parseRelease(bad, "es", r));
    }
    assert(!parseRelease("<html>404</html>", "es", r));
    assert(isNewer("1.10.0", "1.9.9") && !isNewer("1.1.0", "1.1.0") && !isNewer("1.0.9", "1.1.0") && !isNewer("x", "1.0.0"));
    const std::string mode = argv[1];
    if (mode == "prepare")
    {
        int last = -1;
        if (!findRelease("es", r)) return 2;
        if (!prepare(r, [&](int p) { assert(p > last && p <= 100); last = p; })) return 3;
        assert(last == 100);
        return install(VOLANTIS_DATA "/update", VOLANTIS_APP) ? 0 : 4;
    }
    if (mode == "unpack") return unpack(argv[2], argv[3]) ? 0 : 1;
    if (mode == "install") return install(argv[2], argv[3]) ? 0 : 1;
}
"""


class Handler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_GET(self):
        if self.path == "/volantis.txt":
            self.send_response(302)
            self.send_header("Location", "/real/volantis.txt")
            self.end_headers()
        else:
            super().do_GET()


@unittest.skipUnless(shutil.which("g++"), "g++ is required")
class UpdateTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.dir = Path(cls.temp.name)
        cls.site = cls.dir / "site"
        cls.server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), lambda *a: Handler(*a, directory=str(cls.site)))
        threading.Thread(target=cls.server.serve_forever, daemon=True).start()
        (cls.dir / "debug.hpp").write_text(STUB_DEBUG)
        (cls.dir / "main.cpp").write_text(MAIN)
        defines = {"URL": f"http://127.0.0.1:{cls.server.server_port}", "D": str(cls.dir / "data"), "A": str(cls.dir / "app")}
        subprocess.run(["g++", "-std=c++17", "-g", "-fsanitize=address,undefined", f"-I{cls.dir}", f"-I{ROOT}/moonlight/include",
                        f'-DVOLANTIS_UPDATE_URL="{defines["URL"]}"', f'-DVOLANTIS_DATA="{defines["D"]}"', f'-DVOLANTIS_APP="{defines["A"]}"',
                        str(cls.dir / "main.cpp"), f"{ROOT}/moonlight/src/update/Updater.cpp", "-o", str(cls.dir / "t"), "-lcurl", "-lcrypto", "-lz"], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.server.server_close()
        cls.temp.cleanup()

    def setUp(self):
        for name in ("data", "app", "site"):
            shutil.rmtree(self.dir / name, ignore_errors=True)
            (self.dir / name).mkdir()
        self.files = {"eboot.bin": os.urandom(300_000), "sce_sys/param.sfo": b"sfo", "resources/a/b.txt": b"x" * 200_000, "empty": b""}
        (self.dir / "app/eboot.bin").write_bytes(b"old")
        self.vpk = self.publish(self.files)

    def publish(self, files):
        folder = self.site
        (folder / "real").mkdir(exist_ok=True)
        vpk = folder / "H.vpk"
        with zipfile.ZipFile(vpk, "w", zipfile.ZIP_DEFLATED) as z:
            for i, (name, data) in enumerate(files.items()):
                z.writestr(name, data, zipfile.ZIP_STORED if i % 2 else zipfile.ZIP_DEFLATED)
        data = vpk.read_bytes()
        (folder / "real/volantis.txt").write_text(f"version=1.2.0\nvita.file=H.vpk\nvita.size={len(data)}\nvita.sha256={hashlib.sha256(data).hexdigest()}\n")
        return vpk

    def run_mode(self, *args):
        r = subprocess.run([str(self.dir / "t"), *map(str, args)], capture_output=True, text=True, timeout=30, env={**os.environ, "no_proxy": "*"})
        self.assertNotIn("Sanitizer", r.stderr)
        self.assertNotIn("Assertion", r.stderr)
        return r.returncode

    def installed(self):
        return {k: (self.dir / "app" / k).read_bytes() for k in self.files}

    def test_downloads_and_installs(self):
        self.assertEqual(self.run_mode("prepare"), 0)
        self.assertEqual(self.installed(), self.files)
        self.assertFalse((self.dir / "data/update.vpk").exists())
        self.assertFalse((self.dir / "data/update/ready.txt").exists())
        self.assertFalse((self.dir / "app/eboot.new").exists())

    def test_changed_package_is_rejected(self):
        data = bytearray(self.vpk.read_bytes())
        data[1000] ^= 1
        self.vpk.write_bytes(data)
        self.assertEqual(self.run_mode("prepare"), 3)
        self.vpk.write_bytes(data[:5000])
        self.assertEqual(self.run_mode("prepare"), 3)
        self.assertFalse((self.dir / "data/update/ready.txt").exists())
        self.assertEqual((self.dir / "app/eboot.bin").read_bytes(), b"old")

    def test_bad_archives(self):
        good = self.vpk.read_bytes()
        bad = self.dir / "bad.vpk"
        for data in (b"", b"PK", good[: len(good) // 2], good[:2000] + b"\0" * 50 + good[2050:]):
            bad.write_bytes(data)
            self.assertEqual(self.run_mode("unpack", bad, self.dir / "data/u"), 1)
        for names in ({"a": b"1"}, {"eboot.bin": b"1", "../x": b"2"}, {"eboot.bin": b"1", "ux0:x": b"2"}):
            self.publish(names)
            self.assertEqual(self.run_mode("unpack", self.vpk, self.dir / "data/u"), 1, names)
        self.assertFalse((self.dir / "data/x").exists())

    def test_interrupted_install_keeps_the_old_app_and_resumes(self):
        staging = self.dir / "data/u"
        self.assertEqual(self.run_mode("unpack", self.vpk, staging), 0)
        held = (staging / "resources/a/b.txt")
        held.rename(self.dir / "held")
        self.assertEqual(self.run_mode("install", staging, self.dir / "app"), 1)
        self.assertEqual((self.dir / "app/eboot.bin").read_bytes(), b"old")
        (self.dir / "held").rename(held)
        self.assertEqual(self.run_mode("install", staging, self.dir / "app"), 0)
        self.assertEqual(self.installed(), self.files)


if __name__ == "__main__":
    unittest.main()
