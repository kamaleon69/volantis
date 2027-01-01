import pathlib
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
CODE = r"""
#include <cstdio>
#include "controller/PadExtras.hpp"
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
struct Stick {
    pad::Sprint s; uint64_t t = 1000; bool on = false;
    void hold(float y, int ms, float x = 0) { for (int i = 0; i < ms; i += 8) { t += 8; on = s.update(x, y, t); } }
};
int main() {
    { Stick k; k.hold(1, 100); CHECK(!k.on); k.hold(0, 80); k.hold(1, 16); CHECK(k.on); k.hold(1, 2000); CHECK(k.on); k.hold(0, 16); CHECK(!k.on); }
    { Stick k; k.hold(1, 100); k.hold(0, 500); k.hold(1, 100); CHECK(!k.on); }      // too slow
    { Stick k; k.hold(1, 900); k.hold(0, 40); k.hold(1, 100); CHECK(!k.on); }       // after walking
    { Stick k; k.hold(1, 100); k.hold(0.6f, 40); k.hold(1, 40); CHECK(!k.on); }     // never let go
    { Stick k; k.hold(1, 100); k.hold(0, 80); k.hold(1, 40); k.hold(0.3f, 16, 0.9f); CHECK(!k.on); } // turning aside
    { pad::Combos c; uint32_t a = 0; c.masks = { 0x500, 0, 0, 0 };
      CHECK(c.filter(0x400, a) == 0x400 && a == 0);
      CHECK(c.filter(0x500, a) == 0 && a == 1);
      CHECK(c.filter(0x400, a) == 0 && a == 0);          // still held: the game does not see it
      CHECK(c.filter(0x4000, a) == 0x4000);
      CHECK(c.filter(0x400, a) == 0x400); }
    return failures ? 1 : 0;
}
"""


class PadExtrasTests(unittest.TestCase):
    def test_sprint_and_combos(self):
        with tempfile.TemporaryDirectory() as folder:
            source = pathlib.Path(folder) / "t.cpp"
            source.write_text(CODE)
            binary = pathlib.Path(folder) / "t"
            subprocess.run(["g++", "-std=c++17", "-Wall", "-I", str(ROOT / "moonlight/include"), str(source), "-o", str(binary)], check=True)
            result = subprocess.run([str(binary)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout)


if __name__ == "__main__":
    unittest.main()
