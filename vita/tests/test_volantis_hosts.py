"""Host-side tests for saved PCs and for finding them at home and away."""

import http.server
from pathlib import Path
import shutil
import subprocess
import tempfile
import threading
import unittest

ROOT = Path(__file__).resolve().parents[1]

STUB_CONFIG = r"""
#pragma once
#include <filesystem>
#include <string>
class ConfigManager
{
  public:
    bool load() { return true; }
    std::string getKeysDir() const { return KEYS_DIR; }
    bool ensureKeysDirExists() { return std::filesystem::create_directories(KEYS_DIR), true; }
    bool ensureKeyDirExists(const std::string& id) { return std::filesystem::create_directories(getKeysDir() + "/" + id), true; }
};
"""

STUB_DEBUG = r"""
#pragma once
namespace vita_log
{
template <typename... A> void info(A...) { }
template <typename... A> void warning(A...) { }
template <typename... A> void error(A...) { }
template <typename... A> void debug(A...) { }
}
"""

MAIN = r"""
#include "network/HostResolver.hpp"
#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <fstream>
using namespace network;
int main(int, char** argv)
{
    const int home = std::atoi(argv[1]), other = std::atoi(argv[2]);
    std::string address;
    int port = 0;
    assert(parseHostEndpoint("casa.example.org:5000", address, port) && address == "casa.example.org" && port == 5000);
    assert(parseHostEndpoint(" 83.45.12.7 ", address, port) && address == "83.45.12.7" && port == 47989);
    for (const char* bad : { "", "1.2.3", "300.1.1.1", "-a.com", "a..com", "a_b.com", "a.com:0", "a.com:70000", "a b" })
        assert(!parseHostEndpoint(bad, address, port));
    assert(extractXmlTag("<a><b>x</b></a>", "b") == "x" && extractXmlTag("<b>x", "b").empty());

    assert(serverInfoUrl("10.0.0.2", 47989).rfind("http://10.0.0.2:47989/serverinfo", 0) == 0);

    HostInfo pc;
    pc.name = pc.safeId = "Mi PC";
    pc.ip   = "127.0.0.1";
    pc.port = home;
    assert(HostStorage::addHost(pc));

    // First visit at home: learns the identity and the outside address.
    auto found = locateHost(*HostStorage::findHost("Mi PC"));
    assert(found.presence == HostPresence::Home && found.endpoint.external == "83.45.12.7" && found.busy);
    auto saved = HostStorage::findHost("Mi PC");
    assert(saved->external == "83.45.12.7" && saved->serverId == "ID-1");

    // Another PC answering on the home address is not ours; the outside one is.
    saved->port     = other;
    saved->external = "localhost:" + std::to_string(home);
    found           = locateHost(*saved);
    assert(found.wrongPc && found.presence == HostPresence::Away);
    assert(found.endpoint.ip == "localhost" && found.endpoint.port == home);

    // Nobody answers, or only strangers do.
    saved->external = "localhost:" + std::to_string(other);
    assert(locateHost(*saved).presence == HostPresence::Unreachable);

    // A domain typed by hand survives the address the PC publishes.
    assert(HostStorage::updateRemoteInfo("Mi PC", "casa.example.org", "ID-1"));
    locateHost(*HostStorage::findHost("Mi PC"));
    assert(HostStorage::findHost("Mi PC")->external == "casa.example.org");

    // Renaming keeps the certificates and everything learnt.
    std::ofstream(std::string(KEYS_DIR) + "/Mi PC/client.pem") << "cert";
    assert(HostStorage::renameHost("Mi PC", "Salón"));
    assert(!HostStorage::findHost("Mi PC"));
    saved = HostStorage::findHost("Salón");
    assert(saved && saved->external == "casa.example.org" && saved->serverId == "ID-1" && saved->port == home);
    assert(std::filesystem::exists(std::string(KEYS_DIR) + "/Salón/client.pem"));
    pc.name = pc.safeId = "Otro";
    assert(HostStorage::addHost(pc) && !HostStorage::renameHost("Otro", "Salón"));

    // Pairing again keeps the outside address.
    assert(HostStorage::savePairedHost("Salón", "127.0.0.1", home, true, "AA:BB", 48100));
    assert(HostStorage::findHost("Salón")->external == "casa.example.org");
    assert(HostStorage::updateHostEndpoint("Salón", "10.0.0.2", 47989));
    saved = HostStorage::findHost("Salón");
    assert(saved->ip == "10.0.0.2" && saved->external == "casa.example.org" && saved->serverId == "ID-1");
}
"""


def serve(unique_id, external):
    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            body = (f"<?xml version='1.0'?><root status_code=\"200\"><uniqueid>{unique_id}</uniqueid>"
                    f"<ExternalIP>{external}</ExternalIP><currentgame>7</currentgame></root>").encode()
            self.send_response(200)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, *_):
            pass

    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server


class VolantisHostTests(unittest.TestCase):
    def test_saved_hosts_and_resolver(self):
        compiler = shutil.which("g++")
        if compiler is None or not Path("/usr/include/x86_64-linux-gnu/curl/curl.h").exists():
            self.skipTest("Host compiler or curl unavailable")
        with tempfile.TemporaryDirectory() as directory:
            tmp = Path(directory)
            (tmp / "ConfigManager.hpp").write_text(STUB_CONFIG)
            (tmp / "debug.hpp").write_text(STUB_DEBUG)
            (tmp / "main.cpp").write_text(MAIN)
            subprocess.run([compiler, "-std=c++17", f'-DKEYS_DIR="{tmp}/devices"', f"-I{tmp}", f"-I{ROOT}/moonlight/include",
                            str(tmp / "main.cpp"), str(ROOT / "moonlight/src/model/HostStorage.cpp"),
                            str(ROOT / "moonlight/src/network/HostResolver.cpp"), "-lcurl", "-o", str(tmp / "t")], check=True)
            home, other = serve("ID-1", "83.45.12.7"), serve("ID-2", "1.1.1.1")
            try:
                subprocess.run([str(tmp / "t"), str(home.server_port), str(other.server_port)], check=True, timeout=60,
                               env={"no_proxy": "*"}, stdout=subprocess.DEVNULL)
            finally:
                home.shutdown()
                other.shutdown()


if __name__ == "__main__":
    unittest.main()
