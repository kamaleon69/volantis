/*
    Volantis - finds the PC wherever the console is.

    SPDX-License-Identifier: GPL-3.0-only
*/
#include "network/HostResolver.hpp"

#include <curl/curl.h>

#include "debug.hpp"

namespace network
{

namespace
{
    constexpr long HOME_TIMEOUT_MS = 1500;
    constexpr long AWAY_TIMEOUT_MS = 4000;
    constexpr std::size_t MAX_RESPONSE = 64 * 1024;

    size_t appendResponse(void* contents, size_t size, size_t count, void* target)
    {
        auto* response = static_cast<std::string*>(target);
        if (response->size() + size * count > MAX_RESPONSE)
            return 0;
        response->append(static_cast<char*>(contents), size * count);
        return size * count;
    }

    bool fetchServerInfo(const std::string& address, int port, long timeoutMs, std::string& response, int& roundTripMs)
    {
        response.clear();
        CURL* curl = curl_easy_init();
        if (!curl)
            return false;
        const std::string url = serverInfoUrl(address, port);
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, timeoutMs);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, timeoutMs * 2);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, appendResponse);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
        const CURLcode result = curl_easy_perform(curl);
        double lookup = 0, connect = 0;
        curl_easy_getinfo(curl, CURLINFO_NAMELOOKUP_TIME, &lookup);
        curl_easy_getinfo(curl, CURLINFO_CONNECT_TIME, &connect);
        curl_easy_cleanup(curl);
        if (result != CURLE_OK)
            vita_log::info("[HostResolver] No answer: %s (%d)", curl_easy_strerror(result), static_cast<int>(result));
        // Opening the connection takes exactly one round trip.
        roundTripMs = static_cast<int>((connect - lookup) * 1000.0 + 0.5);
        return result == CURLE_OK && response.find("<root") != std::string::npos;
    }
}

std::string serverInfoUrl(const std::string& address, int port)
{
    // The port is always spelled out: a bare address would mean port 80 here.
    return "http://" + address + ":" + std::to_string(port) + "/serverinfo?uniqueid=0123456789ABCDEF";
}

std::string extractXmlTag(const std::string& xml, const std::string& tag)
{
    const std::string open = "<" + tag + ">";
    const auto start       = xml.find(open);
    if (start == std::string::npos)
        return {};
    const auto end = xml.find("</" + tag + ">", start + open.size());
    return end == std::string::npos ? std::string() : xml.substr(start + open.size(), end - start - open.size());
}

HostStatus locateHost(const HostInfo& host)
{
    HostStatus status;
    status.endpoint = host;
    std::string xml;

    auto accept = [&](HostPresence presence)
    {
        status.presence = presence;
        status.busy     = !extractXmlTag(xml, "currentgame").empty() && extractXmlTag(xml, "currentgame") != "0";
    };

    if (!host.ip.empty() && fetchServerInfo(host.ip, host.port, HOME_TIMEOUT_MS, xml, status.roundTripMs))
    {
        const std::string serverId = extractXmlTag(xml, "uniqueid");
        if (host.serverId.empty() || serverId == host.serverId)
        {
            accept(HostPresence::Home);
            const std::string external = extractXmlTag(xml, "ExternalIP");
            std::string address;
            int port = host.port;
            // An address written by hand (a domain name) is kept: it follows the router by itself.
            const bool manual = parseHostEndpoint(host.external, address, port) && !isIpv4Address(address);
            std::string published;
            int ignoredPort = 0;
            if (!parseHostEndpoint(external, published, ignoredPort))
                published.clear();
            const bool useful = !published.empty() && (!manual || !isIpv4Address(published));
            if (useful && (published != address || serverId != host.serverId))
            {
                HostStorage::updateRemoteInfo(host.name, published, serverId);
                status.endpoint.external = published;
                status.endpoint.serverId = serverId;
            }
            return status;
        }
        vita_log::warning("[HostResolver] %s answers as another PC", host.ip.c_str());
        status.wrongPc = true;
    }

    std::string address;
    int port = host.port;
    if (parseHostEndpoint(host.external, address, port)
        && fetchServerInfo(address, port, AWAY_TIMEOUT_MS, xml, status.roundTripMs)
        && (host.serverId.empty() || extractXmlTag(xml, "uniqueid") == host.serverId))
    {
        accept(HostPresence::Away);
        status.endpoint.ip   = address;
        status.endpoint.port = port;
        return status;
    }

    status.roundTripMs = -1;
    return status;
}

}
