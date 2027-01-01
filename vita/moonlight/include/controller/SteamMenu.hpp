#pragma once

#include <cstdint>

// The two menus that the Steam Deck opens with its own buttons. From a gamepad,
// Steam opens them with Guide, and with Guide held while pressing A.
enum class SteamMenu
{
    None,
    Main,
    Quick,
};

// Buttons to hold "elapsedUs" after the request, in Moonlight's flag format. 0 means finished.
inline uint16_t steamMenuFlags(SteamMenu menu, uint64_t elapsedUs)
{
    constexpr uint16_t kGuide = 0x0400, kA = 0x1000;
    const uint64_t ms = elapsedUs / 1000;
    if (menu == SteamMenu::Main)
        return ms < 120 ? kGuide : 0;
    if (menu == SteamMenu::Quick)
        return ms < 120 ? kGuide : ms < 240 ? (kGuide | kA) : ms < 360 ? kGuide : 0;
    return 0;
}
