import pathlib
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
CODE = """
#include <cassert>
#include "controller/SteamMenu.hpp"
int main() {
    const uint16_t guide = 0x0400, a = 0x1000;
    assert(steamMenuFlags(SteamMenu::None, 0) == 0);
    assert(steamMenuFlags(SteamMenu::Main, 0) == guide);
    assert(steamMenuFlags(SteamMenu::Main, 120000) == 0);
    bool sawBoth = false;
    for (uint64_t us = 0; us < 360000; us += 8000) {
        const uint16_t f = steamMenuFlags(SteamMenu::Quick, us);
        assert(f & guide); // A never goes alone: it would press a button in the game
        sawBoth |= f == (guide | a);
    }
    assert(sawBoth && steamMenuFlags(SteamMenu::Quick, 360000) == 0);
}
"""


class SteamMenuTest(unittest.TestCase):
    def test_button_sequence(self):
        with tempfile.TemporaryDirectory() as folder:
            source = pathlib.Path(folder, "t.cpp")
            source.write_text(CODE)
            binary = pathlib.Path(folder, "t")
            subprocess.run(["g++", "-std=c++17", "-I", ROOT / "moonlight/include", source, "-o", binary], check=True)
            subprocess.run([binary], check=True)


if __name__ == "__main__":
    unittest.main()
