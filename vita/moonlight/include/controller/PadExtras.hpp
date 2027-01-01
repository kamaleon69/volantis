/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

// What the gamepad adds on top of the buttons. No console headers, so it is tested on the PC.
namespace pad
{

// Two quick pushes of the stick forward press L3 (to run), until the stick stops pointing forward.
class Sprint
{
  public:
    // x and y from -1 to 1, forward being positive y.
    bool update(float x, float y, uint64_t ms)
    {
        if (running)
        {
            if (y < 0.5f)
                running = false;
            else
                return true;
        }
        if (!pushed && y >= 0.7f)
        {
            pushed  = true;
            running = armed && ms - releasedAt < WINDOW;
            armed   = false;
            since   = ms;
        }
        else if (pushed && std::hypot(x, y) < 0.35f)
        {
            pushed     = false;
            armed      = ms - since < WINDOW; // A long walk followed by a push is not a double push
            releasedAt = ms;
        }
        return running;
    }

    void reset() { pushed = armed = running = false; }

  private:
    static constexpr uint64_t WINDOW = 300;
    bool pushed = false, armed = false, running = false;
    uint64_t since = 0, releasedAt = 0;
};

// Shortcuts of two buttons. Once both are down the game stops seeing them until each is let go.
class Combos
{
  public:
    static constexpr std::size_t COUNT = 4;
    std::array<uint32_t, COUNT> masks {};

    // Gives back the buttons the game may see; `active` gets one bit per shortcut held down.
    uint32_t filter(uint32_t buttons, uint32_t& active)
    {
        active = 0;
        swallowed &= buttons;
        for (std::size_t i = 0; i < COUNT; ++i)
        {
            if (masks[i] && (buttons & masks[i]) == masks[i])
            {
                active |= 1u << i;
                swallowed |= masks[i];
            }
        }
        return buttons & ~swallowed;
    }

    void reset() { swallowed = 0; }

  private:
    uint32_t swallowed = 0;
};

} // namespace pad
