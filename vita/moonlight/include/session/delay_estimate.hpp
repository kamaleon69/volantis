/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#pragma once

#include <atomic>
#include <cstdint>

// Smoothed pieces of the delay between an action and its picture, in microseconds.
namespace session_delay
{

inline std::atomic<std::uint32_t> hostUs { 0 };
inline std::atomic<std::uint32_t> screenUs { 0 };

inline void add(std::atomic<std::uint32_t>& average, std::uint32_t sample)
{
    const std::uint32_t old = average.load(std::memory_order_relaxed);
    average.store(old == 0 ? sample : old - old / 16 + sample / 16, std::memory_order_relaxed);
}

inline void reset()
{
    hostUs.store(0);
    screenUs.store(0);
}

// Round trip + PC capture and encoding + console decoding + wait for the screen.
// The game's own delay and the video frame cadence are not included.
inline std::uint32_t estimateMs(std::uint32_t roundTripMs, std::uint32_t decodeMs)
{
    return roundTripMs + decodeMs + (hostUs.load() + screenUs.load() + 500) / 1000;
}

}
