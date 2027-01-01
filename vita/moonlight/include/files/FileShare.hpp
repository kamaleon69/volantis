/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// Files hung on the PC for 48 hours, fetched over the home network. The console signs every request
// with the key it paired with; the first time, the PC asks its owner whether to let it in.
namespace files
{

struct Entry
{
    std::string id;
    std::string name;
    std::string sha256;
    std::uint64_t size = 0;
    std::uint32_t left = 0; // Seconds before the PC deletes it
};

enum class Result
{
    Ok,
    Pending,     // The PC has not allowed this console yet
    Unreachable, // Volantis on the PC does not answer
    Missing, // The PC says there is no such thing
    Failed,
};

// One line per file: id, size, seconds left, SHA-256 and name, separated by tabs.
std::vector<Entry> parseList(const std::string& body);
// A name that is safe to write on the memory card.
std::string safeName(const std::string& name);

// keyDir holds client.pem and key.pem.
// A signed request whose answer is a short text.
Result fetchText(const std::string& address, const std::string& keyDir, const std::string& path, std::string& body);
Result list(const std::string& address, const std::string& keyDir, std::vector<Entry>& entries);
// progress receives 0 to 100. `saved` is where it ended up; nothing is left behind on failure.
Result download(const std::string& address, const std::string& keyDir, const Entry& entry, const std::string& folder,
    const std::function<void(int)>& progress, std::string& saved);

}
