/*
    Volantis - finds the PC wherever the console is.

    SPDX-License-Identifier: GPL-3.0-only
*/
#pragma once

#include <string>

#include "model/HostStorage.hpp"

namespace network
{

enum class HostPresence
{
    Unreachable,
    Home,
    Away
};

struct HostStatus
{
    HostPresence presence = HostPresence::Unreachable;
    HostInfo endpoint; // Host with the address that answered.
    int roundTripMs = -1;
    bool busy       = false;
    // The home address answered, but it belongs to another PC.
    bool wrongPc = false;
};

std::string serverInfoUrl(const std::string& address, int port);
std::string extractXmlTag(const std::string& xml, const std::string& tag);

// Tries the home address first and the outside address afterwards. Blocking: call from a worker.
// While at home it also learns the outside address the PC publishes.
HostStatus locateHost(const HostInfo& host);

}
