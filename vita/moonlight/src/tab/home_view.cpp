/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#include "tab/home_view.hpp"

#include <thread>

#include "ConfigManager.hpp"
#include "controller/ControllerInput.hpp"
#include "session/session_app_select.hpp"
#include "settings.hpp"
#include "tab/add_host_tab.hpp"
#include "tab/host_menu_tab.hpp"
#include "tab/settings_tab.hpp"
#include "utils/dialog_utils.h"
#include "utils/wol.hpp"

namespace
{

// Kept between refreshes of the home screen: the network is asked once per start.
update::Release newest;
bool updateChecked = false;
bool updateOffered = false;

constexpr auto UPDATE_RETRY  = std::chrono::minutes(2);
constexpr auto STATUS_PERIOD = std::chrono::seconds(12);
constexpr auto WAKE_PERIOD   = std::chrono::seconds(3);
constexpr auto WAKE_LIMIT    = std::chrono::seconds(90);

constexpr const char* ICON_PLAY     = "\uE037";
constexpr const char* ICON_POWER    = "\uE8AC";
constexpr const char* ICON_MORE     = "\uE894";
constexpr const char* ICON_PAD      = "\uE338";
constexpr const char* ICON_SETTINGS = "\uE8B8";
constexpr const char* ICON_ADD      = "\uE145";
constexpr const char* ICON_ABOUT    = "\uE88E";
constexpr const char* ICON_UPDATE   = "\uE2C4";

const NVGcolor GREEN = nvgRGB(0x7f, 0xe0, 0x8f);
const NVGcolor AMBER = nvgRGB(0xf1, 0xb0, 0x4c);
const NVGcolor GREY  = nvgRGB(0x8f, 0x9f, 0x97);

std::string text(const std::string& key)
{
    return brls::getStr("volantis/home/" + key);
}

brls::Label* muted(const std::string& value, float size)
{
    auto* label = new brls::Label();
    label->setText(value);
    label->setFontSize(size);
    label->setTextColor(nvgRGB(0xa9, 0xc8, 0xb7));
    return label;
}

bool actionControls()
{
    ConfigManager config;
    config.load();
    return config.getVideoSettings().swap_shoulder_buttons;
}

// Remembers the PC used last, so it is the one shown when the app opens.
std::string lastHostName()
{
    ConfigManager config;
    config.load();
    return config.get("general", "last_host", "");
}

void rememberHost(const std::string& name)
{
    ConfigManager config;
    config.load();
    if (config.get("general", "last_host", "") == name)
        return;
    config.set("general", "last_host", name);
    config.save();
}

}

HomeView::HomeView()
    : brls::Box(brls::Axis::COLUMN)
{
    this->setPadding(24, 52, 20, 52);
    hosts                  = HostStorage::loadHosts();
    const std::string last = lastHostName();
    for (std::size_t i = 0; i < hosts.size(); ++i)
    {
        if (hosts[i].name == last)
            current = i;
    }

    auto* header = new brls::Box(brls::Axis::ROW);
    header->setAlignItems(brls::AlignItems::CENTER);
    header->setHeight(84);
    auto* emblem = new brls::Image();
    emblem->setImageFromRes("img/volantis/emblema.png");
    emblem->setWidth(80);
    emblem->setHeight(80);
    emblem->setMarginRight(20);
    header->addView(emblem);
    auto* names = new brls::Box(brls::Axis::COLUMN);
    names->setGrow(1.0f);
    auto* title = new volantis::TitleLabel("Volantis", 46);
    title->setTextColor(nvgRGB(0xf1, 0xcd, 0x7a));
    names->addView(title);
    names->addView(muted(text("tagline"), 20));
    header->addView(names);
    updateButton = new volantis::ActionButton(ICON_UPDATE, brls::getStr("volantis/update/button"), volantis::ButtonLook::Gold, [this]()
        { this->offerUpdate(); });
    updateButton->setMarginRight(20);
    updateButton->setVisibility(brls::Visibility::GONE);
    header->addView(updateButton);
    counter = muted("", 20);
    header->addView(counter);
    this->addView(header);

    auto* card = new brls::Box(brls::Axis::ROW);
    card->setGrow(1.0f);
    card->setMargins(18, 0, 18, 0);
    card->setPadding(28, 44, 28, 44);
    card->setAlignItems(brls::AlignItems::CENTER);
    if (hosts.empty())
        buildWelcomeCard(card);
    else
        buildHostCard(card);
    this->addView(card);

    auto* tiles = new brls::Box(brls::Axis::ROW);
    controls    = new volantis::TileButton(ICON_PAD, text("controls"),
           text(actionControls() ? "controls_action" : "controls_classic"), [this]()
           { this->toggleControls(); });
    controls->setMarginRight(16);
    tiles->addView(controls);
    auto* add = new volantis::TileButton(ICON_ADD, text("add"), text("add_caption"), openAddHost);
    add->setMarginRight(16);
    tiles->addView(add);
    auto* settings = new volantis::TileButton(ICON_SETTINGS, text("settings"), text("settings_caption"), openSettings);
    settings->setMarginRight(16);
    tiles->addView(settings);
    about = new volantis::TileButton(ICON_ABOUT, text("about"), text("about_caption") + " · " VOLANTIS_VERSION, openAbout);
    tiles->addView(about);
    this->addView(tiles);

    // Nothing to go back to from here; a refresh may have left the old home screen underneath.
    this->registerAction("", brls::BUTTON_B, [](brls::View*) { return true; }, true, false, brls::SOUND_NONE);

    if (hosts.size() > 1)
    {
        this->registerAction(text("previous_pc"), brls::BUTTON_LB, [this](brls::View*)
            {
            this->selectHost(-1);
            return true; });
        this->registerAction(text("next_pc"), brls::BUTTON_RB, [this](brls::View*)
            {
            this->selectHost(1);
            return true; });
    }
    if (!hosts.empty())
        showHost();
}

HomeView::~HomeView()
{
    worker->alive.store(false);
}

brls::View* HomeView::create()
{
    return new HomeView();
}

void HomeView::buildHostCard(brls::Box* card)
{
    auto* texts = new brls::Box(brls::Axis::COLUMN);
    texts->setGrow(1.0f);
    texts->setShrink(1.0f);

    hostName = new volantis::TitleLabel("", 50);
    texts->addView(hostName);

    auto* statusRow = new brls::Box(brls::Axis::ROW);
    statusRow->setAlignItems(brls::AlignItems::CENTER);
    statusRow->setMarginTop(12);
    statusDot = new brls::Rectangle();
    statusDot->setWidth(16);
    statusDot->setHeight(16);
    statusDot->setCornerRadius(8);
    statusDot->setMarginRight(12);
    statusRow->addView(statusDot);
    statusLabel = new brls::Label();
    statusLabel->setFontSize(26);
    statusRow->addView(statusLabel);
    texts->addView(statusRow);

    hintLabel = muted("", 21);
    hintLabel->setMarginTop(10);
    hintLabel->setMarginBottom(26);
    texts->addView(hintLabel);

    auto* buttons = new brls::Box(brls::Axis::ROW);
    auto* play    = new volantis::ActionButton(ICON_PLAY, text("play"), volantis::ButtonLook::Gold, [this]()
           { this->play(); });
    play->setMarginRight(18);
    buttons->addView(play);
    wakeButton = new volantis::ActionButton(ICON_POWER, text("wake"), volantis::ButtonLook::Quiet, [this]()
        { this->wake(); });
    wakeButton->setMarginRight(18);
    buttons->addView(wakeButton);
    buttons->addView(new volantis::ActionButton(ICON_MORE, text("more"), volantis::ButtonLook::Quiet, [this]()
        {
        auto* frame = new brls::AppletFrame(HostMenuTab::create(hosts[current]));
        frame->setTitle(hosts[current].name);
        brls::Application::pushActivity(new brls::Activity(frame)); }));
    texts->addView(buttons);
    card->addView(texts);

    auto* picture = new brls::Image();
    picture->setImageFromRes("img/volantis/mesa.png");
    picture->setWidth(330);
    picture->setHeight(260);
    picture->setScalingType(brls::ImageScalingType::FIT);
    picture->setMarginLeft(24);
    card->addView(picture);
}

void HomeView::buildWelcomeCard(brls::Box* card)
{
    auto* texts = new brls::Box(brls::Axis::COLUMN);
    texts->setGrow(1.0f);
    texts->setShrink(1.0f);
    texts->addView(new volantis::TitleLabel(text("welcome"), 42));
    for (const char* key : { "step1", "step2", "step3" })
    {
        auto* step = muted(text(key), 23);
        step->setTextColor(nvgRGB(0xf7, 0xef, 0xdc));
        step->setMarginTop(12);
        texts->addView(step);
    }
    auto* row = new brls::Box(brls::Axis::ROW);
    row->setMarginTop(24);
    row->addView(new volantis::ActionButton(ICON_ADD, text("add"), volantis::ButtonLook::Gold, openAddHost));
    texts->addView(row);
    card->addView(texts);

    auto* picture = new brls::Image();
    picture->setImageFromRes("img/volantis/mesa.png");
    picture->setWidth(330);
    picture->setHeight(260);
    picture->setScalingType(brls::ImageScalingType::FIT);
    picture->setMarginLeft(24);
    card->addView(picture);
}

void HomeView::selectHost(int step)
{
    const int count = static_cast<int>(hosts.size());
    current         = static_cast<std::size_t>((static_cast<int>(current) + step + count) % count);
    rememberHost(hosts[current].name);
    waking = false;
    showHost();
}

void HomeView::showHost()
{
    hostName->setText(hosts[current].name);
    if (hosts.size() > 1)
        counter->setText(text("pc") + " " + std::to_string(current + 1) + " / " + std::to_string(hosts.size()));
    statusKnown = false;
    statusDot->setColor(GREY);
    statusLabel->setText(text("searching"));
    hintLabel->setText(text("searching_hint"));
    nextCheck = {};
}

void HomeView::showStatus(const network::HostStatus& status)
{
    using network::HostPresence;
    statusKnown = true;
    if (status.presence == HostPresence::Unreachable)
    {
        statusDot->setColor(GREY);
        if (waking && std::chrono::steady_clock::now() < wakeDeadline)
        {
            statusLabel->setText(text("waking"));
            hintLabel->setText(text("waking_hint"));
            return;
        }
        waking = false;
        statusLabel->setText(text("off"));
        hintLabel->setText(text(status.wrongPc ? "wrong_pc_hint" : hosts[current].external.empty() ? "off_hint_no_external" : "off_hint"));
        return;
    }

    waking            = false;
    const bool isHome = status.presence == HostPresence::Home;
    const int ping    = std::max(1, status.roundTripMs);
    const bool slow   = ping > 45;
    statusDot->setColor(slow ? AMBER : GREEN);
    statusLabel->setText(text(isHome ? "at_home" : "away") + " · " + std::to_string(ping) + " ms");
    hintLabel->setText(text(slow ? "slow_hint" : status.busy ? "busy_hint" : isHome ? "at_home_hint" : "away_hint"));
}

void HomeView::requestStatus()
{
    if (worker->busy.exchange(true))
        return;
    std::thread([this, state = worker, host = hosts[current]]()
        {
        const network::HostStatus status = network::locateHost(host);
        brls::sync([this, state, status, name = host.name]()
            {
            state->busy.store(false);
            if (!state->alive.load() || hosts[current].name != name)
                return;
            hosts[current].external = status.endpoint.external;
            hosts[current].serverId = status.endpoint.serverId;
            this->showStatus(status);
            nextCheck = std::chrono::steady_clock::now() + (waking ? WAKE_PERIOD : STATUS_PERIOD); }); })
        .detach();
}

void HomeView::play()
{
    rememberHost(hosts[current].name);
    auto* frame = new brls::AppletFrame(new SessionAppSelect(hosts[current].name));
    frame->setTitle(hosts[current].name);
    brls::Application::pushActivity(new brls::Activity(frame));
}

void HomeView::wake()
{
    const HostInfo& host = hosts[current];
    if (host.mac.empty() || host.mac == "00:00:00:00:00:00" || !utils::sendWOLPacket(host.mac, host.ip))
    {
        brls::Application::notify(text("wake_failed"));
        return;
    }
    waking       = true;
    wakeDeadline = std::chrono::steady_clock::now() + WAKE_LIMIT;
    nextCheck    = {};
    statusLabel->setText(text("waking"));
    hintLabel->setText(text("waking_hint"));
}

void HomeView::toggleControls()
{
    const bool action = !actionControls();
    ConfigManager config;
    config.updateVideoSettings([action](VideoSettings& settings)
        {
        settings.swap_shoulder_buttons = action;
        if (action)
            settings.rear_touch.enabled = true; });
    if (g_controllerInput)
        g_controllerInput->setSwapShoulderButtons(action);
    controls->setCaption(text(action ? "controls_action" : "controls_classic"));
    brls::Application::notify(text(action ? "controls_action_detail" : "controls_classic_detail"));
}

void HomeView::checkForUpdate()
{
    if (updateChecked)
    {
        const bool available = update::isNewer(newest.version, VOLANTIS_VERSION);
        updateButton->setVisibility(available ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
        // Only over a quiet home screen, and once: afterwards the button stays there.
        if (available && !updateOffered && !brls::Application::isInputBlocks() && brls::Application::getActivitiesStack().size() == 1)
            offerUpdate();
        return;
    }
    if (std::chrono::steady_clock::now() < nextUpdateCheck || worker->checkingUpdate.exchange(true))
        return;
    nextUpdateCheck = std::chrono::steady_clock::now() + UPDATE_RETRY;
    std::thread([state = worker, language = brls::Application::getLocale()]()
        {
        update::Release release;
        const bool found = update::findRelease(language, release);
        brls::sync([state, found, release]()
            {
            state->checkingUpdate.store(false);
            if (!found)
                return;
            newest        = release;
            updateChecked = true; }); })
        .detach();
}

void HomeView::offerUpdate()
{
    updateOffered       = true;
    std::string message = brls::getStr("volantis/update/title") + " " + newest.version;
    if (!newest.notes.empty())
        message += "\n\n" + newest.notes;
    auto* dialog = new brls::Dialog(message);
    dialog->addButton(brls::getStr("volantis/update/later"), []() { });
    dialog->addButton(brls::getStr("volantis/update/now"), [this, state = worker]()
        {
        if (state->alive.load())
            this->installUpdate(); });
    dialog->open();
}

void HomeView::installUpdate()
{
    auto* dialog = createLoadingDialog(brls::getStr("volantis/update/downloading") + " 0 %");
    std::thread([dialog, release = newest]()
        {
        const bool ready = update::prepare(release, [dialog](int percent)
            { brls::sync([dialog, percent]()
                  { updateLoadingDialogText(dialog, percent < 100 ? brls::getStr("volantis/update/downloading") + " " + std::to_string(percent) + " %" : brls::getStr("volantis/update/installing")); }); });
        brls::sync([dialog, ready]()
            {
            if (ready)
            {
                update::restart(); // The new version is put in place when the app starts
                return;
            }
            dialog->close();
            brls::Application::notify(brls::getStr("volantis/update/failed")); }); })
        .detach();
}

void HomeView::openSettings()
{
    moonlight::settings::pushView(SettingsTab::create(), text("settings"));
}

void HomeView::openAddHost()
{
    moonlight::settings::pushView(AddHostTab::create(), text("add"));
}

void HomeView::openAbout()
{
    moonlight::settings::pushView(brls::View::createFromXMLResource("views/about.xml"), text("about"));
}

void HomeView::willAppear(bool resetState)
{
    brls::Box::willAppear(resetState);
    controls->setCaption(text(actionControls() ? "controls_action" : "controls_classic"));
    nextCheck = {};
}

void HomeView::draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style, brls::FrameContext* ctx)
{
    volantis::paintTable(vg, x, y, width, height);
    brls::View* card = this->getChildren()[1];
    volantis::paintPanel(vg, card->getX(), card->getY(), card->getWidth(), card->getHeight(), 26.0f);
    brls::Box::draw(vg, x, y, width, height, style, ctx);

    checkForUpdate();
    if (!hosts.empty() && !worker->busy.load() && std::chrono::steady_clock::now() >= nextCheck)
        requestStatus();
}
