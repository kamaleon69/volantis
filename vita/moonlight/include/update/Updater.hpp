/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#pragma once

#include <cstdint>
#include <functional>
#include <string>

#define VOLANTIS_VERSION "1.2.0"

// New versions are published next to the source code. The console reads a short text file with the
// newest one, downloads the package, checks it and leaves it ready; the next start puts it in place.
namespace update
{

struct Release
{
    std::string version;
    std::string file;
    std::string sha256;
    std::string notes;
    uint64_t size = 0;
};

// Text of "key=value" lines. False if it is not a complete and sane description of a Vita package.
bool parseRelease(const std::string& text, const std::string& language, Release& release);
bool isNewer(const std::string& candidate, const std::string& installed);

// Network errors return false and are only logged: nobody wants a warning for not being online.
bool findRelease(const std::string& language, Release& release);

// progress receives 0 to 100. On failure nothing is left ready.
bool prepare(const Release& release, const std::function<void(int)>& progress);

// Downloaded and checked package -> folder ready to install. Public for the tests.
bool unpack(const std::string& package, const std::string& folder);
// Copies the folder over the app, the executable last. Safe to repeat after a power cut.
bool install(const std::string& folder, const std::string& app);

// First thing when the app starts. If there is a version waiting, installs it and restarts.
void installPending();
void restart();

}
