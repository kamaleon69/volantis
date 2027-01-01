import pathlib
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
CODE = r"""
#include <cstdio>
#include <string>
#include <vector>
#include "controller/PcControls.hpp"
using namespace pc;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("line %d: %s\n   log: %s\n", __LINE__, #c, out.log.c_str()); ++failures; } } while (0)
struct Log : Output {
    std::string log; int x = 0, y = 0, up = 0, right = 0;
    void move(int dx, int dy) override { x += dx; y += dy; }
    void button(int b, bool d) override { log += (d ? "+b" : "-b") + std::to_string(b) + " "; }
    void scroll(int u, int r) override { up += u; right += r; }
    void key(int k, bool d) override { char t[16]; std::snprintf(t, 16, "%ck%02X ", d ? '+' : '-', k); log += t; }
    void openKeyboard() override { log += "kb "; }
};
struct Hand {
    Log out; Touchpad pad; TouchpadSettings cfg; uint64_t t = 1000;
    void at(std::vector<Finger> f, int ms = 8) { t += ms; pad.update(f.data(), (int)f.size(), t, cfg, out); }
    // n fingers from one place to another, opening "open" units between the first two
    void drag(int n, float dx, float dy, int ms = 160, float open = 0, bool liftAfter = true) {
        for (int k = 0; k <= ms / 8; ++k) { std::vector<Finger> f; const float p = k * 8.0f / ms;
            for (int i = 0; i < n; ++i) f.push_back({ i, 600 + i * 150 + dx * p + (i == 1 ? open * p : 0), 500 + dy * p }); at(f); }
        if (liftAfter) at({});
    }
    void tap(int n) { drag(n, 0, 0, 80); }
    void rest(int ms) { for (int i = 0; i < ms; i += 8) at({}); }
};
int main() {
    { Hand h; Log& out = h.out; h.drag(1, 400, 0); h.rest(100); CHECK(out.x > 200 && out.y == 0 && out.log.empty()); }
    { Hand h; Log& out = h.out; h.drag(1, 60, 0, 1600); CHECK(out.x > 5 && out.x < 60); } // slow: precise
    { Hand h; Log& out = h.out; h.tap(1); h.rest(60); CHECK(out.log == "+b1 -b1 " && out.x == 0); }
    { Hand h; Log& out = h.out; h.tap(1); h.rest(60); h.tap(1); h.rest(60); CHECK(out.log == "+b1 -b1 +b1 -b1 "); }
    { Hand h; Log& out = h.out; h.tap(1); h.rest(60); h.drag(1, 400, 0, 400, 0, false); CHECK(out.log == "+b1 -b1 +b1 " && out.x > 100); h.at({}); CHECK(out.log == "+b1 -b1 +b1 -b1 "); }
    { Hand h; Log& out = h.out; h.tap(2); h.rest(60); CHECK(out.log == "+b3 -b3 "); }
    { Hand h; Log& out = h.out; h.tap(3); h.rest(60); CHECK(out.log == "+b2 -b2 "); }
    { Hand h; Log& out = h.out; h.drag(2, 0, 300); const int held = out.up; h.rest(1500); CHECK(held > 200 && out.up > held && out.right == 0 && out.x == 0 && out.log.empty()); const int end = out.up; h.rest(500); CHECK(out.up == end); }
    { Hand h; Log& out = h.out; h.cfg.naturalScroll = false; h.drag(2, 0, 300); CHECK(out.up < -200); }
    { Hand h; Log& out = h.out; h.drag(2, 300, 0); CHECK(out.right < -200 && out.up == 0); }
    { Hand h; Log& out = h.out; h.drag(2, 0, 300); h.at({ { 0, 600, 500 } }); const int u = out.up; h.rest(40); CHECK(out.up == u); } // a touch stops it
    { Hand h; Log& out = h.out; h.drag(2, 0, 0, 240, 400); CHECK(out.up >= 240 && out.up % 120 == 0 && out.log == "+kA2 -kA2 "); }
    { Hand h; Log& out = h.out; h.drag(3, 300, 0); CHECK(out.log == "+b4 -b4 "); }
    { Hand h; Log& out = h.out; h.drag(3, -300, 0); CHECK(out.log == "+b5 -b5 "); }
    { Hand h; Log& out = h.out; h.drag(3, 0, -300); CHECK(out.log == "+k5B +k09 -k09 -k5B "); }
    { Hand h; Log& out = h.out; h.drag(3, 0, 300); CHECK(out.log == "+k5B +k44 -k44 -k5B "); }
    { Hand h; Log& out = h.out; h.drag(4, 300, 0); CHECK(out.log == "+kA4 +k09 -k09 -kA4 "); }
    { Hand h; Log& out = h.out; h.cfg.gestures = false; h.drag(3, 300, 0); h.tap(3); h.drag(2, 0, 0, 240, 400); CHECK(out.log.empty() && out.up == 0); } // games
    { // fingers landing and leaving one by one
        Hand h; Log& out = h.out; h.at({ { 0, 600, 500 } }); h.at({ { 0, 610, 500 } }); h.at({ { 0, 610, 500 }, { 1, 760, 500 } }); h.at({ { 1, 760, 500 } }); h.at({}); h.rest(60);
        CHECK(out.log == "+b3 -b3 " && out.x == 0); }
    { Hand h; Log& out = h.out; h.tap(1); h.rest(60); h.drag(1, 400, 0, 400, 0, false); h.pad.reset(out); CHECK(out.log == "+b1 -b1 +b1 -b1 "); }

    struct P { Log out; Pad pad; uint64_t t = 1000; void hold(uint32_t b, int ms, float lx = 0, float ly = 0, float rx = 0, float ry = 0) { for (int i = 0; i < ms; i += 8) { t += 8; pad.update(b, lx, ly, rx, ry, t, 1, out); } } };
    { P p; Log& out = p.out; p.hold(PAD_CROSS, 80); CHECK(out.log == "+b1 "); p.hold(0, 8); CHECK(out.log == "+b1 -b1 "); }
    { P p; Log& out = p.out; p.hold(PAD_DOWN, 80); p.hold(0, 8); p.hold(PAD_CROSS, 80); p.hold(0, 8); CHECK(out.log == "+k28 -k28 +k0D -k0D "); out.log.clear(); p.hold(0, 80, 1); p.hold(PAD_CROSS, 8); p.hold(0, 8); CHECK(out.log == "+b1 -b1 "); }
    { P p; Log& out = p.out; p.hold(PAD_DOWN, 800); int n = 0; for (size_t i = 0; (i = out.log.find("+k28", i)) != std::string::npos; ++i) ++n; CHECK(n >= 5 && n <= 9); }
    { P p; Log& out = p.out; p.hold(PAD_CIRCLE, 100); p.hold(0, 8); CHECK(out.log == "+b4 -b4 "); out.log.clear(); p.hold(PAD_CIRCLE, 700); p.hold(0, 8); CHECK(out.log == "+k1B -k1B "); }
    { P p; Log& out = p.out; p.hold(PAD_TRIANGLE, 80); p.hold(PAD_SQUARE, 80); p.hold(PAD_R, 80); CHECK(out.log == "+b3 -b3 kb +kA2 +k09 -k09 -kA2 "); }
    { P p; Log& out = p.out; p.hold(PAD_START, 80); CHECK(out.log.empty()); p.hold(0, 8); CHECK(out.log == "+k5B -k5B "); }
    { P p; Log& out = p.out; p.hold(PAD_SELECT, 40); p.hold(PAD_SELECT | PAD_START, 80); p.hold(PAD_START, 40); p.hold(0, 40); CHECK(out.log.empty()); } // the app's menu
    { P p; Log& out = p.out; p.hold(0, 200, 0.1f, 0.1f); CHECK(out.x == 0); p.hold(0, 400, 1, 0); CHECK(out.x > 400 && out.y == 0); p.hold(0, 400, 0, 0, 0, 1); CHECK(out.up < -500); }
    { P p; Log& out = p.out; p.hold(PAD_LEFT | PAD_CROSS, 40); p.pad.reset(out); CHECK(out.log == "+k25 +k0D -k25 -k0D "); p.hold(0, 40); CHECK(out.log == "+k25 +k0D -k25 -k0D "); }
    { P p; Log& out = p.out; p.hold(PAD_START | PAD_LEFT, 40); p.hold(PAD_START, 40); p.hold(0, 40); CHECK(out.log == "+k25 -k25 "); } // the keyboard's shortcut
    { Log out; MenuCombo m; uint64_t t = 1000; auto run = [&](uint32_t b, int ms) { uint32_t seen = 0; for (int i = 0; i < ms; i += 8) seen |= m.filter(b, t += 8); return seen; };
      CHECK(run(PAD_SELECT | PAD_CROSS, 48) == PAD_CROSS); CHECK(run(PAD_SELECT | PAD_START, 200) == 0); CHECK(run(PAD_START, 200) == 0); CHECK(run(0, 100) == 0);
      CHECK(run(PAD_START, 200) == PAD_START); CHECK(run(0, 100) == 0); CHECK(run(PAD_START, 24) == 0); CHECK(run(0, 40) == PAD_START); run(0, 40); CHECK(run(0, 40) == 0); }
    return failures;
}
"""


class PcControlsTest(unittest.TestCase):
    def test_gestures_and_buttons(self):
        with tempfile.TemporaryDirectory() as folder:
            source = pathlib.Path(folder, "t.cpp")
            source.write_text(CODE)
            binary = pathlib.Path(folder, "t")
            subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-I", ROOT / "moonlight/include", source, "-o", binary], check=True)
            result = subprocess.run([binary], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout)


if __name__ == "__main__":
    unittest.main()
