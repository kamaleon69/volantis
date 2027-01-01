#include "tab/edit_host_tab.hpp"

#include <borealis/core/application.hpp>
#include <borealis/core/logger.hpp>
#include <borealis/views/cells/cell_input.hpp>

#include "model/HostStorage.hpp"
#include "tab/hosts_tab.hpp"

using namespace brls::literals;

EditHostTab::EditHostTab(const HostInfo& hostToEdit)
    : originalHost(hostToEdit)
{
    this->inflateFromXMLRes("xml/tabs/edit_host.xml");

    this->nameField->init(brls::getStr("volantis/edit/name"), originalHost.name, [](std::string) { }, "", "", 50);
    this->ipField->init(brls::getStr("volantis/edit/home_address"), originalHost.ip, [](std::string) { }, "192.168.1.100", "", 64);
    this->externalField->init(brls::getStr("volantis/edit/away_address"), originalHost.external, [](std::string) { }, "—", brls::getStr("volantis/edit/away_hint"), 128);
    this->portField->init(brls::getStr("volantis/edit/port"), originalHost.port, [](long) { }, brls::getStr("host_dialog/edit_host_port_hint"), 5);
    this->saveButton->registerClickAction([this](brls::View*)
        {
        this->saveChanges();
        return true; });
}

EditHostTab::~EditHostTab()
{
}

brls::View* EditHostTab::create(const HostInfo& hostToEdit)
{
    return new EditHostTab(hostToEdit);
}

void EditHostTab::saveChanges()
{
    const std::string newName     = this->nameField->getValue();
    const std::string newExternal = this->externalField->getValue();
    const int newPort             = static_cast<int>(this->portField->getValue());
    std::string newIp, parsed;
    int ignoredPort     = DEFAULT_GAMESTREAM_HTTP_PORT;
    const char* problem = nullptr;
    if (newName.empty())
        problem = "host_dialog/edit_host_name_empty_error";
    else if (!parseHostEndpoint(this->ipField->getValue(), newIp, ignoredPort))
        problem = "host_dialog/edit_host_ip_invalid_error";
    else if (newPort < 1 || newPort > 65535)
        problem = "host_dialog/edit_host_port_invalid_error";
    else if (!newExternal.empty() && !parseHostEndpoint(newExternal, parsed, ignoredPort))
        problem = "volantis/edit/away_invalid";
    if (problem)
    {
        brls::Application::notify(brls::getStr(problem));
        return;
    }

    const bool renamed = newName != originalHost.name;
    const bool moved   = newIp != originalHost.ip || newPort != originalHost.port;
    const bool remote  = newExternal != originalHost.external;
    if (!renamed && !moved && !remote)
    {
        brls::Application::notify(brls::getStr("volantis/edit/no_changes"));
        return;
    }

    std::string name = originalHost.name;
    bool saved       = !renamed || HostStorage::renameHost(originalHost.name, newName);
    if (saved && renamed)
        name = makeSafeHostId(newName);
    if (saved && moved)
        saved = HostStorage::updateHostEndpoint(name, newIp, newPort);
    if (saved && remote)
        saved = HostStorage::updateRemoteInfo(name, newExternal, originalHost.serverId);

    brls::Application::notify(brls::getStr(saved ? "host_dialog/edit_host_success" : "host_dialog/edit_host_failure"));
    if (saved)
        HostsTab::requestGlobalRefresh();
}
