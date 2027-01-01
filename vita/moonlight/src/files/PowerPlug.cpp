/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#include "files/PowerPlug.hpp"

#include <curl/curl.h>

#include <algorithm>
#include <cstdio>
#include <sstream>

#include "debug.hpp"
#include "files/FileShare.hpp"

#ifndef VOLANTIS_SHELLY_SCHEME
#define VOLANTIS_SHELLY_SCHEME "https://"
#endif

namespace
{

bool only(const std::string& value, const char* allowed, std::size_t shortest, std::size_t longest)
{
    return value.size() >= shortest && value.size() <= longest && value.find_first_not_of(allowed) == std::string::npos;
}

// The key only ever travels to Shelly.
bool shellyServer(const std::string& server)
{
    const std::string host = server.substr(0, server.find(':'));
    const std::string end  = ".shelly.cloud";
    return only(host, "abcdefghijklmnopqrstuvwxyz0123456789.-", end.size() + 1, 100)
        && host.compare(host.size() - end.size(), end.size(), end) == 0
        && (host.size() == server.size() || only(server.substr(host.size() + 1), "0123456789", 2, 5));
}

std::size_t discard(char*, std::size_t size, std::size_t count, void*)
{
    return size * count;
}

}

namespace files::plug
{

bool parse(const std::string& text, Plug& plug)
{
    std::stringstream in(text);
    if (!std::getline(in, plug.server) || !std::getline(in, plug.key) || !std::getline(in, plug.id))
        return false;
    return shellyServer(plug.server)
        && only(plug.key, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=_-", 20, 400)
        && only(plug.id, "abcdefghijklmnopqrstuvwxyz0123456789", 6, 32);
}

bool load(const std::string& file, Plug& plug)
{
    FILE* in = std::fopen(file.c_str(), "rb");
    if (!in)
        return false;
    char text[600];
    const std::size_t length = std::fread(text, 1, sizeof(text), in);
    std::fclose(in);
    return parse(std::string(text, length), plug);
}

void learn(const std::string& address, const std::string& keyDir, const std::string& file)
{
    std::string body;
    const Result result = fetchText(address, keyDir, "/enchufe", body);
    Plug plug;
    if (result == Result::Ok && parse(body, plug))
    {
        if (FILE* out = std::fopen(file.c_str(), "wb"))
        {
            std::fwrite(body.data(), 1, body.size(), out);
            std::fclose(out);
        }
    }
    // Only the PC saying it has none forgets it; any other failure says nothing about the plug.
    else if (result == Result::Missing)
        std::remove(file.c_str());
}

bool powerCycle(const Plug& plug, const std::string& certificates)
{
    CURL* curl = curl_easy_init();
    if (!curl)
        return false;
    char* key             = curl_easy_escape(curl, plug.key.c_str(), static_cast<int>(plug.key.size()));
    const std::string url = VOLANTIS_SHELLY_SCHEME + plug.server + "/v2/devices/api/set/switch?auth_key=" + (key ? key : "");
    curl_free(key);
    const std::string body = "{\"id\":\"" + plug.id + "\",\"channel\":0,\"on\":false,\"toggle_after\":10}";
    curl_slist* headers    = curl_slist_append(nullptr, "Content-Type: application/json");
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, discard);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    if (!certificates.empty())
        curl_easy_setopt(curl, CURLOPT_CAINFO, certificates.c_str());
    long status         = 0;
    const CURLcode code = curl_easy_perform(curl);
    if (code == CURLE_OK)
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    else
        vita_log::warning("[Plug] %s", curl_easy_strerror(code));
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return status == 200;
}

}
