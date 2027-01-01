#pragma once

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>

// Driving Windows from the console: the front screen as a laptop touchpad, and the
// sticks and buttons as mouse and keyboard. Plain logic, so it can be tested on a PC.
namespace pc
{

enum MouseButton
{
    MOUSE_LEFT   = 1,
    MOUSE_MIDDLE = 2,
    MOUSE_RIGHT  = 3,
    MOUSE_BACK   = 4,
    MOUSE_FORWARD = 5
};

// Windows virtual keys.
enum Key
{
    KEY_TAB   = 0x09,
    KEY_ENTER = 0x0D,
    KEY_ESC   = 0x1B,
    KEY_LEFT  = 0x25,
    KEY_UP    = 0x26,
    KEY_RIGHT = 0x27,
    KEY_DOWN  = 0x28,
    KEY_D     = 0x44,
    KEY_WIN   = 0x5B,
    KEY_MENU  = 0x5D,
    KEY_SHIFT = 0xA0,
    KEY_CTRL  = 0xA2,
    KEY_ALT   = 0xA4
};

// Receives what has to be sent to the PC.
struct Output
{
    virtual ~Output()                         = default;
    virtual void move(int dx, int dy)         = 0;
    virtual void button(int which, bool down) = 0;
    virtual void scroll(int up, int right)    = 0; // 120 is one wheel step
    virtual void key(int vk, bool down)       = 0;
    virtual void openKeyboard()               = 0;

    void click(int which)
    {
        button(which, true);
        button(which, false);
    }
    void chord(std::initializer_list<int> keys)
    {
        for (int k : keys)
            key(k, true);
        for (auto k = keys.end(); k != keys.begin();)
            key(*--k, false);
    }
};

// Keeps the fraction that does not fit in a whole step, so slow movements are not lost.
class Remainder
{
  public:
    int take(float value)
    {
        rest += value;
        const int whole = static_cast<int>(rest);
        rest -= static_cast<float>(whole);
        return whole;
    }
    void clear() { rest = 0; }

  private:
    float rest = 0;
};

struct Finger
{
    int id;
    float x, y; // Panel units: 1920 x 1088
};

struct TouchpadSettings
{
    float speed         = 1.0f;
    float deadZone      = 50.0f;
    bool rightClick     = true; // Two-finger tap
    bool scroll         = true;
    bool naturalScroll  = true; // The page follows the fingers
    bool gestures       = true; // Zoom, and three or four fingers
};

// One finger moves, taps click, tap and hold drags. Two fingers scroll, pinch to zoom and
// right-click. Three go back or forward, or show the windows or the desktop. Four switch window.
class Touchpad
{
  public:
    void update(const Finger* fingers, int count, uint64_t ms, const TouchpadSettings& cfg, Output& out)
    {
        const float dt = lastMs == 0 || ms <= lastMs ? 8.0f : std::fmin(50.0f, static_cast<float>(ms - lastMs));
        lastMs         = ms;
        if (heldClick && ms >= releaseAt)
            releaseClick(out);

        if (count <= 0)
        {
            if (mode != Mode::Idle)
                lift(ms, cfg, out);
            glide(dt, out);
            return;
        }

        float x = 0, y = 0;
        for (int i = 0; i < count; ++i)
        {
            x += fingers[i].x / static_cast<float>(count);
            y += fingers[i].y / static_cast<float>(count);
        }
        const float spread = count >= 2 ? std::hypot(fingers[0].x - fingers[1].x, fingers[0].y - fingers[1].y) : 0;

        if (mode == Mode::Idle)
        {
            mode      = Mode::Deciding;
            startMs   = ms;
            dragArmed = count == 1 && lastTapMs != 0 && ms - lastTapMs < 250;
            speedX = speedY = 0;
            anchor(fingers, count, x, y, spread);
        }
        else if (count > peak && (mode == Mode::Deciding || mode == Mode::Pointer || (ms - startMs < 200 && mode == Mode::Scroll)))
        {
            // Fingers never land at the same instant.
            mode      = Mode::Deciding;
            dragArmed = false;
            anchor(fingers, count, x, y, spread);
        }

        if (count != peak)
        {
            // Lifting one by one must not move anything.
            if (count < peak && (mode == Mode::Scroll || mode == Mode::Zoom))
                finish(out);
            return;
        }
        if (fingers[0].id != firstId)
            anchor(fingers, count, x, y, spread);

        if (mode == Mode::Deciding)
            decide(ms, x - baseX, y - baseY, spread - baseSpread, cfg, out);

        const float dx = x - prevX, dy = y - prevY;
        switch (mode)
        {
            case Mode::Pointer:
            case Mode::Drag:
            {
                // Slow is precise, fast crosses the screen.
                const float gain = cfg.speed * (0.4f + std::fmin(1.0f, std::hypot(dx, dy) / dt / 5.0f));
                const int mx = moveX.take(dx * gain), my = moveY.take(dy * gain);
                if (mx || my)
                    out.move(mx, my);
                break;
            }
            case Mode::Scroll:
            {
                const float sign = cfg.naturalScroll ? 1.2f : -1.2f;
                const bool tall = std::fabs(y - baseY) >= std::fabs(x - baseX);
                const float up = tall ? dy * sign : 0, right = tall ? 0 : -dx * sign;
                speedY = speedY * 0.6f + up / dt * 0.4f;
                speedX = speedX * 0.6f + right / dt * 0.4f;
                roll(up, right, out);
                break;
            }
            case Mode::Zoom:
            {
                const int steps = zoom.take((spread - prevSpread) / 70.0f);
                if (steps)
                    out.scroll(steps * 120, 0);
                break;
            }
            default:
                break;
        }
        if (mode != Mode::Deciding)
        {
            prevX      = x;
            prevY      = y;
            prevSpread = spread;
        }
    }

    // Lets go of everything, for example when the pause menu opens.
    void reset(Output& out)
    {
        finish(out);
        if (heldClick)
            releaseClick(out);
        mode   = Mode::Idle;
        speedX = speedY = 0;
        lastTapMs       = 0;
    }

  private:
    enum class Mode
    {
        Idle,
        Deciding,
        Pointer,
        Drag,
        Scroll,
        Zoom,
        Done
    };

    void anchor(const Finger* fingers, int count, float x, float y, float spread)
    {
        peak    = count;
        firstId = fingers[0].id;
        baseX = prevX = x;
        baseY = prevY = y;
        baseSpread = prevSpread = spread;
        moveX.clear();
        moveY.clear();
        wheelX.clear();
        wheelY.clear();
        zoom.clear();
    }

    void decide(uint64_t ms, float dx, float dy, float opened, const TouchpadSettings& cfg, Output& out)
    {
        const float travel = std::hypot(dx, dy);
        const bool late    = ms - startMs > 250;
        const float enough = late ? std::fmin(8.0f, cfg.deadZone) : cfg.deadZone;

        if (peak == 1)
        {
            if (dragArmed && (travel > enough || late))
            {
                if (heldClick)
                    releaseClick(out);
                out.button(MOUSE_LEFT, true);
                mode = Mode::Drag;
            }
            else if (!dragArmed && travel > enough)
                mode = Mode::Pointer;
            return;
        }
        if (peak == 2)
        {
            if (cfg.gestures && std::fabs(opened) > cfg.deadZone && std::fabs(opened) > travel * 1.5f)
            {
                out.key(KEY_CTRL, true);
                mode = Mode::Zoom;
            }
            else if (travel > enough)
                mode = cfg.scroll ? Mode::Scroll : Mode::Done;
            return;
        }
        if (travel < 150.0f)
            return;
        mode = Mode::Done;
        if (!cfg.gestures)
            return;
        const bool sideways = std::fabs(dx) > std::fabs(dy);
        if (peak >= 4 && sideways)
            out.chord({ KEY_ALT, KEY_TAB });
        else if (sideways)
            out.click(dx > 0 ? MOUSE_BACK : MOUSE_FORWARD);
        else if (dy < 0)
            out.chord({ KEY_WIN, KEY_TAB });
        else
            out.chord({ KEY_WIN, KEY_D });
    }

    void lift(uint64_t ms, const TouchpadSettings& cfg, Output& out)
    {
        const bool tap = mode == Mode::Deciding && ms - startMs <= 250;
        finish(out);
        mode      = Mode::Idle;
        lastTapMs = 0;
        if (!tap || (peak == 2 && !cfg.rightClick) || (peak == 3 && !cfg.gestures) || peak > 3)
            return;
        if (heldClick)
            releaseClick(out);
        heldClick = peak == 1 ? MOUSE_LEFT : peak == 2 ? MOUSE_RIGHT : MOUSE_MIDDLE;
        releaseAt = ms + 40;
        out.button(heldClick, true);
        if (peak == 1)
            lastTapMs = ms;
    }

    void finish(Output& out)
    {
        if (mode == Mode::Drag)
            out.button(MOUSE_LEFT, false);
        if (mode == Mode::Zoom)
            out.key(KEY_CTRL, false);
        if (mode != Mode::Idle)
            mode = Mode::Done;
    }

    void releaseClick(Output& out)
    {
        out.button(heldClick, false);
        heldClick = 0;
    }

    void roll(float up, float right, Output& out)
    {
        const int v = wheelY.take(up), h = wheelX.take(right);
        if (v || h)
            out.scroll(v, h);
    }

    // The page keeps rolling for a moment after the fingers leave.
    void glide(float dt, Output& out)
    {
        if (std::fabs(speedX) < 0.1f && std::fabs(speedY) < 0.1f)
        {
            speedX = speedY = 0;
            return;
        }
        roll(speedY * dt, speedX * dt, out);
        const float fade = std::exp(-dt / 300.0f);
        speedX *= fade;
        speedY *= fade;
    }

    Mode mode = Mode::Idle;
    int peak = 0, firstId = 0, heldClick = 0;
    bool dragArmed  = false;
    uint64_t lastMs = 0, startMs = 0, lastTapMs = 0, releaseAt = 0;
    float baseX = 0, baseY = 0, baseSpread = 0, prevX = 0, prevY = 0, prevSpread = 0;
    float speedX = 0, speedY = 0;
    Remainder moveX, moveY, wheelX, wheelY, zoom;
};

// Same values as the console's own button flags.
enum PadButton : uint32_t
{
    PAD_SELECT   = 0x0001,
    PAD_START    = 0x0008,
    PAD_UP       = 0x0010,
    PAD_RIGHT    = 0x0020,
    PAD_DOWN     = 0x0040,
    PAD_LEFT     = 0x0080,
    PAD_L        = 0x0400,
    PAD_R        = 0x0800,
    PAD_TRIANGLE = 0x1000,
    PAD_CIRCLE   = 0x2000,
    PAD_CROSS    = 0x4000,
    PAD_SQUARE   = 0x8000
};

// Cross accepts, circle goes back (held, it closes), triangle opens the options and square the
// keyboard. The left stick points, the right one scrolls, the arrows are arrows, L and R change tab,
// START opens the Windows menu and SELECT shows the open windows.
class Pad
{
  public:
    // Sticks from -1 to 1, with down and right positive.
    void update(uint32_t now, float lx, float ly, float rx, float ry, uint64_t ms, float speed, Output& out)
    {
        const float dt = lastMs == 0 || ms <= lastMs ? 8.0f : std::fmin(50.0f, static_cast<float>(ms - lastMs));
        lastMs         = ms;
        const uint32_t pressed = now & ~before, released = before & ~now;
        before = now;

        const float point = curve(lx, ly), wheel = curve(rx, ry);
        if (point > 0)
        {
            arrows       = false;
            const int mx = moveX.take(lx * point * dt * 1.5f * speed), my = moveY.take(ly * point * dt * 1.5f * speed);
            if (mx || my)
                out.move(mx, my);
        }
        if (wheel > 0)
        {
            const int up = wheelY.take(-ry * wheel * dt * 2.0f), right = wheelX.take(rx * wheel * dt * 2.0f);
            if (up || right)
                out.scroll(up, right);
        }

        static constexpr struct
        {
            uint32_t pad;
            int key;
        } kArrows[4] = { { PAD_UP, KEY_UP }, { PAD_DOWN, KEY_DOWN }, { PAD_LEFT, KEY_LEFT }, { PAD_RIGHT, KEY_RIGHT } };
        for (int i = 0; i < 4; ++i)
        {
            if (pressed & kArrows[i].pad)
            {
                arrows = true;
                out.key(kArrows[i].key, true);
                repeatAt[i] = ms + 400;
            }
            else if (released & kArrows[i].pad)
                out.key(kArrows[i].key, false);
            else if ((now & kArrows[i].pad) && ms >= repeatAt[i])
            {
                out.key(kArrows[i].key, true);
                repeatAt[i] = ms + 60;
            }
        }

        // After the arrows there is something highlighted: cross opens that, not what is under the pointer.
        if (pressed & PAD_CROSS)
        {
            crossIsEnter = arrows;
            crossDown    = true;
            cross(out, true);
        }
        if ((released & PAD_CROSS) && crossDown)
        {
            crossDown = false;
            cross(out, false);
        }
        if (pressed & PAD_TRIANGLE)
        {
            if (arrows)
                out.chord({ KEY_MENU });
            else
                out.click(MOUSE_RIGHT);
        }
        if (pressed & PAD_SQUARE)
            out.openKeyboard();
        if (pressed & PAD_L)
            out.chord({ KEY_CTRL, KEY_SHIFT, KEY_TAB });
        if (pressed & PAD_R)
            out.chord({ KEY_CTRL, KEY_TAB });

        if (pressed & PAD_CIRCLE)
            circleAt = ms;
        if (circleAt && (now & PAD_CIRCLE) && ms - circleAt >= 500)
        {
            circleAt = 0;
            out.chord({ KEY_ESC });
        }
        if ((released & PAD_CIRCLE) && circleAt)
        {
            circleAt = 0;
            out.click(MOUSE_BACK);
        }

        // These two open the app's menu together, so each one waits until it is released alone.
        if (pressed & (PAD_START | PAD_SELECT))
            alone = pressed & (PAD_START | PAD_SELECT);
        if ((now & PAD_START) && (now & PAD_SELECT))
            alone = 0;
        if (now & ~(PAD_START | PAD_SELECT)) // Part of another shortcut, such as the keyboard's
            alone = 0;
        if (released & alone & PAD_START)
            out.chord({ KEY_WIN });
        if (released & alone & PAD_SELECT)
            out.chord({ KEY_WIN, KEY_TAB });
        alone &= now;
    }

    void pointerMoved() { arrows = false; }

    void reset(Output& out)
    {
        static constexpr uint32_t pads[4] = { PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT };
        static constexpr int keys[4]      = { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT };
        for (int i = 0; i < 4; ++i)
            if (before & pads[i])
                out.key(keys[i], false);
        if (crossDown)
            cross(out, false);
        crossDown = false;
        before    = 0;
        alone     = 0;
        circleAt  = 0;
    }

  private:
    void cross(Output& out, bool down)
    {
        if (crossIsEnter)
            out.key(KEY_ENTER, down);
        else
            out.button(MOUSE_LEFT, down);
    }

    // 0 inside the dead zone; then it grows gently, for precision near the centre.
    static float curve(float x, float y)
    {
        const float size = std::fmin(1.0f, std::hypot(x, y));
        if (size < 0.15f)
            return 0;
        const float t = (size - 0.15f) / 0.85f;
        return (0.08f + 0.92f * t * t) / size;
    }

    uint32_t before = 0, alone = 0;
    bool arrows = false, crossIsEnter = false, crossDown = false;
    uint64_t lastMs = 0, circleAt = 0, repeatAt[4] = {};
    Remainder moveX, moveY, wheelX, wheelY;
};

// SELECT and START together open the app's menu, and a game must not see half of that: each one
// waits a moment for the other, and a tap shorter than the wait is sent when it ends.
class MenuCombo
{
  public:
    uint32_t filter(uint32_t buttons, uint64_t ms)
    {
        static constexpr uint32_t both = PAD_SELECT | PAD_START;
        static constexpr uint32_t pads[2] = { PAD_SELECT, PAD_START };
        if ((buttons & both) == both)
            blocked = true;
        else if (!(buttons & both))
            blocked = false;
        uint32_t result = buttons & ~both;
        for (int i = 0; i < 2; ++i)
        {
            const bool held = buttons & pads[i];
            if (blocked)
                since[i] = until[i] = 0;
            else if (held)
            {
                if (!since[i])
                    since[i] = ms;
                if (ms - since[i] >= 70)
                    result |= pads[i];
            }
            else if (since[i])
            {
                if (ms - since[i] < 70)
                    until[i] = ms + 50;
                since[i] = 0;
            }
            if (!held && ms < until[i])
                result |= pads[i];
        }
        return result;
    }

  private:
    bool blocked = false;
    uint64_t since[2] = {}, until[2] = {};
};

} // namespace pc
