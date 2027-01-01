/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#pragma once

#include <string>

// The Shelly plug that feeds the PC. The console learns it from the PC while at home and, away, asks
// Shelly's cloud to cut the power for a few seconds: a PC set to start when power returns switches on.
namespace files::plug
{

struct Plug
{
    std::string server; // «shelly-49-eu.shelly.cloud»
    std::string key;
    std::string id;
};

// Three lines: server, key and id. False if any of them is not what it should be.
bool parse(const std::string& text, Plug& plug);
// Asks the PC and keeps what it says in `file`; a PC with no plug makes the file go away.
void learn(const std::string& address, const std::string& keyDir, const std::string& file);
bool load(const std::string& file, Plug& plug);
// Off now, back on by itself ten seconds later: the timer runs in the plug.
bool powerCycle(const Plug& plug, const std::string& certificates);

}
