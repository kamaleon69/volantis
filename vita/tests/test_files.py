"""Host-side test of the console's file downloads against the real server of the PC app."""

import hashlib
import http.server
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import threading
import unittest

from test_volantis_hosts import STUB_DEBUG

ROOT = Path(__file__).resolve().parents[1]
PC = Path(os.environ.get("VOLANTIS_PC", ROOT.parent / "pc"))
MAIN = r"""
#include "files/FileShare.hpp"
#include "files/PowerPlug.hpp"
#include <cassert>
#include <cstdio>
using namespace files;
int main(int, char** argv)
{
    const std::string sha(64, 'a');
    const auto parsed = parseList("ab12\t10\t60\t" + sha + "\t../..:evil\nzz\t1\t1\t" + sha + "\tx\nab\t0\t1\t" + sha + "\tx\nhalf\n");
    assert(parsed.size() == 1 && parsed[0].name == "_._.._evil" && parsed[0].size == 10 && parsed[0].left == 60);
    assert(safeName("") == "file" && safeName(".hidden") == "_hidden");

    const std::string keys = argv[1], folder = argv[2];
    std::vector<Entry> entries;
    assert(list("127.0.0.1", keys, entries) == Result::Pending);
    std::puts("pending");
    std::fflush(stdout);
    std::getchar(); // Until the PC allows it
    assert(list("127.0.0.1", keys, entries) == Result::Ok && entries.size() == 1 && entries[0].name == "game.vpk");
    assert(entries[0].left > 47 * 3600);
    int last = -1;
    std::string saved;
    assert(download("127.0.0.1", keys, entries[0], folder, [&](int p) { assert(p > last && p <= 100); last = p; }, saved) == Result::Ok);
    assert(last == 100 && saved == folder + "/game.vpk");
    assert(download("127.0.0.1", keys, entries[0], folder, [](int) {}, saved) == Result::Ok && saved == folder + "/game (2).vpk");
    Entry bad = entries[0];
    bad.sha256 = sha;
    assert(download("127.0.0.1", keys, bad, folder, [](int) {}, saved) == Result::Failed);
    assert(list("127.0.0.2", keys, entries) != Result::Failed);

    plug::Plug p;
    const std::string good = "shelly-49-eu.shelly.cloud\n" + std::string(40, 'A') + "\na1b2c3d4e5f6\n";
    for (const char* bad : { "evil.com", "shelly.cloud.evil.com", "a.shelly.cloud@evil.com", "a.shelly.cloud:1/x" })
        assert(!plug::parse(bad + good.substr(good.find('\n')), p));
    const std::string file = folder + "/plug.txt";
    plug::learn("127.0.0.1", keys, file);
    assert(plug::load(file, p) && p.id == "a1b2c3d4e5f6");
    plug::learn("127.0.0.3", "/nowhere", file); // A PC that does not answer changes nothing
    assert(plug::load(file, p));
    assert(plug::powerCycle(p, ""));
    std::remove(file.c_str());
}
"""
SERVER = r"""
const { Archivos } = require(process.argv[1] + '/src/nucleo/archivos.js');
const datos = { enchufe: { servidor: 'shelly-49-eu.shelly.cloud', clave: 'A'.repeat(40), id: 'a1b2c3d4e5f6' } };
const a = new Archivos({ almacen: { leer: (k) => datos[k], guardar: (k, v) => { datos[k] = v; } }, carpeta: process.argv[2] + '/hung',
  alPedirPermiso: () => setImmediate(() => { a.permitir(a.esperando()[0].huella, true); console.log('allowed'); }) });
a.colgar(process.argv[2] + '/game.vpk').then(() => a.escuchar()).then(() => console.log('ready'));
"""


@unittest.skipUnless(shutil.which("node") and (PC / "src/nucleo/archivos.js").exists(), "needs node and the PC app")
class FilesTest(unittest.TestCase):
    def test_pending_allowed_and_downloaded(self):
        with tempfile.TemporaryDirectory() as temp:
            work = Path(temp)
            (work / "debug.hpp").write_text(STUB_DEBUG)
            (work / "main.cpp").write_text(MAIN)
            subprocess.run(["g++", "-std=c++17", "-g", "-fsanitize=address,undefined", f"-I{work}", f"-I{ROOT}/moonlight/include",
                            str(work / "main.cpp"), f"{ROOT}/moonlight/src/files/FileShare.cpp", "-o", str(work / "t"), "-lcurl", "-lcrypto", f"{ROOT}/moonlight/src/files/PowerPlug.cpp", "-DVOLANTIS_SHELLY_SCHEME=\"http://\""], check=True)
            data = os.urandom(3_000_000)
            (work / "game.vpk").write_bytes(data)
            subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "1", "-subj", "/CN=Vita",
                            "-keyout", str(work / "key.pem"), "-out", str(work / "client.pem")], check=True, capture_output=True)
            asked = []

            class Shelly(http.server.BaseHTTPRequestHandler):
                def log_message(self, *args):
                    pass

                def do_POST(self):
                    asked.append((self.path, self.rfile.read(int(self.headers["Content-Length"]))))
                    self.send_response(200)
                    self.end_headers()

            shelly = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Shelly)
            threading.Thread(target=shelly.serve_forever, daemon=True).start()
            self.addCleanup(shelly.server_close)
            self.addCleanup(shelly.shutdown)
            server = subprocess.Popen(["node", "-e", SERVER, str(PC), temp], stdout=subprocess.PIPE, text=True)
            try:
                self.assertEqual(server.stdout.readline().strip(), "ready")
                client = subprocess.Popen([str(work / "t"), temp, str(work / "down")], stdin=subprocess.PIPE,
                                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
                                          env={**os.environ, "http_proxy": f"http://127.0.0.1:{shelly.server_port}"})
                first = client.stdout.readline().strip()
                self.assertEqual(first, "pending", client.communicate(timeout=10)[1] if first != "pending" else "")
                self.assertEqual(server.stdout.readline().strip(), "allowed")
                _, errors = client.communicate("\n", timeout=60)
                self.assertEqual(client.returncode, 0, errors)
                self.assertEqual(sorted(p.name for p in (work / "down").iterdir()), ["game (2).vpk", "game.vpk"])
                (path, body), = asked
                self.assertEqual(path, "http://shelly-49-eu.shelly.cloud/v2/devices/api/set/switch?auth_key=" + "A" * 40)
                self.assertEqual(json.loads(body), {"id": "a1b2c3d4e5f6", "channel": 0, "on": False, "toggle_after": 10})
                self.assertEqual(hashlib.sha256((work / "down/game.vpk").read_bytes()).digest(), hashlib.sha256(data).digest())
            finally:
                server.kill()
                server.wait()
                server.stdout.close()


if __name__ == "__main__":
    unittest.main()
