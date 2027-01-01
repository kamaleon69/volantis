/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#include "tab/home_view.hpp"

#include <algorithm>
#include <cmath>
#include <thread>

#include "ConfigManager.hpp"
#include "session/session_app_select.hpp"
#include "settings.hpp"
#include "tab/add_host_tab.hpp"
#include "tab/controls_view.hpp"
#include "tab/files_view.hpp"
#include "files/PowerPlug.hpp"
#include "GameStreamClient.hpp"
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

// The screen is laid out on 1280 x 720 and shown on the 960 x 544 panel.
constexpr float ARCH_W = 176.0f;
constexpr float ARCH_H = 248.0f;
constexpr float ARCH_Y = 384.0f;
constexpr float GAP    = 27.0f;
constexpr float LEFT   = 66.0f;
constexpr float GROWTH = 0.22f;
constexpr float PI     = 3.14159265f;

std::string text(const std::string& key)
{
    return brls::getStr("volantis/home/" + key);
}

// Remembers the PC used last, so it is the one shown when the app opens.
std::string setting(const std::string& key)
{
    ConfigManager config;
    config.load();
    return config.get("general", key, "");
}

void remember(const std::string& key, const std::string& value)
{
    ConfigManager config;
    config.load();
    if (config.get("general", key, "") == value)
        return;
    config.set("general", key, value);
    config.save();
}

// Same sequence on every run: the particles need no state of their own.
float scatter(int i, int salt)
{
    const float v = std::sin(static_cast<float>(i * 127 + salt * 311)) * 43758.5453f;
    return v - std::floor(v);
}

void write(NVGcontext* vg, int font, float size, NVGcolor color, float x, float y, const std::string& value, int align = NVG_ALIGN_LEFT)
{
    nvgFontFaceId(vg, font);
    nvgFontSize(vg, size);
    nvgFillColor(vg, color);
    nvgTextAlign(vg, align | NVG_ALIGN_BASELINE);
    nvgText(vg, x, y, value.c_str(), nullptr);
}

void fill(NVGcontext* vg, float x, float y, float width, float height, NVGpaint paint)
{
    nvgBeginPath(vg);
    nvgRect(vg, x, y, width, height);
    nvgFillPaint(vg, paint);
    nvgFill(vg);
}

}

HomeView::HomeView()
{
    hosts                  = HostStorage::loadHosts();
    const std::string last = setting("last_host");
    for (std::size_t i = 0; i < hosts.size(); ++i)
    {
        if (hosts[i].name == last)
            current = i;
    }

    this->setGrow(1.0f);
    this->setFocusable(true);
    this->setHideHighlight(true);
    this->setHideHighlightBackground(true);
    this->setHideHighlightBorder(true);
    this->setHideClickAnimation(true);

    this->registerClickAction([this](brls::View*)
        {
        this->activate();
        return true; });
    this->registerAction("", brls::BUTTON_NAV_LEFT, [this](brls::View*)
        { this->move(-1); return true; }, true, true);
    this->registerAction("", brls::BUTTON_NAV_RIGHT, [this](brls::View*)
        { this->move(1); return true; }, true, true);
    this->registerAction("", brls::BUTTON_NAV_UP, [](brls::View*) { return true; }, true, true);
    this->registerAction("", brls::BUTTON_NAV_DOWN, [](brls::View*) { return true; }, true, true);
    // Nothing to go back to from here; a refresh may have left the old home screen underneath.
    this->registerAction("", brls::BUTTON_B, [](brls::View*) { return true; }, true);
    this->registerAction("", brls::BUTTON_Y, [](brls::View*)
        { ControlsView::open(); return true; }, true);
    this->registerAction("", brls::BUTTON_START, [](brls::View*)
        { openSettings(); return true; }, true);
    for (const auto& pc : { std::make_pair(brls::BUTTON_X, 1), std::make_pair(brls::BUTTON_RB, 1), std::make_pair(brls::BUTTON_LB, -1) })
    {
        const int step = pc.second;
        this->registerAction("", pc.first, [this, step](brls::View*)
            { this->selectHost(step); return true; }, true);
    }
    this->addGestureRecognizer(new brls::TapGestureRecognizer([this](brls::TapGestureStatus status, brls::Sound*)
        {
        if (status.state == brls::GestureState::END)
            this->tapped(status.position.x - this->getX(), status.position.y - this->getY()); }));

    if (!hosts.empty())
        showHost();
    else
    {
        state = State::Asleep;
        buildItems();
    }
}

HomeView::~HomeView()
{
    worker->alive.store(false);
}

brls::View* HomeView::create()
{
    return new HomeView();
}

// The arches on offer depend on whether the PC answers.
void HomeView::buildItems()
{
    const bool had  = selected < items.size();
    const Tile kept = had ? items[selected].kind : Tile::Games;
    items.clear();
    auto add = [this](Tile kind, const std::string& key, const std::string& art)
    { items.push_back({ kind, text(key), text(key + "_caption"), art }); };

    if (!hosts.empty() && state != State::Asleep)
    {
        const std::string game = setting("last_game");
        if (!game.empty())
            items.push_back({ Tile::Continue, game, text("continue_caption"), "a_partida.png" });
        add(Tile::Games, "games", "a_juegos.png");
        add(Tile::Steam, "steam", "a_arena.png");
        add(Tile::Desktop, "desktop", "a_ciudadela.png");
        add(Tile::Controls, "controls", "a_mandos.png");
        add(Tile::Files, "files", "a_mesa_juegos.png");
    }
    else if (!hosts.empty())
    {
        add(Tile::Wake, "wake", "a_dragon.png");
        files::plug::Plug plug;
        if (files::plug::load(plugFile(), plug))
            add(Tile::Power, "power", "a_partida.png");
    }
    add(Tile::Add, "add", "a_cuervo.png");
    if (!hosts.empty())
        add(Tile::Host, "host", "a_torre.png");
    add(Tile::Settings, "settings", "a_fragua.png");
    add(Tile::About, "about", "a_cronica.png");
    items.back().subtitle += std::string(" · " VOLANTIS_VERSION);
    if (updateChecked && update::isNewer(newest.version, VOLANTIS_VERSION))
        items.push_back({ Tile::Update, brls::getStr("volantis/update/button"), brls::getStr("volantis/update/title") + " " + newest.version, "a_mesa_juegos.png" });

    // The same arch stays chosen; after a change of state it starts at the first one.
    selected = 0;
    for (std::size_t i = 0; had && i < items.size(); ++i)
    {
        if (items[i].kind == kept)
            selected = i;
    }
    shown = static_cast<float>(selected);
}

void HomeView::move(int step)
{
    const int next = static_cast<int>(selected) + step;
    if (next < 0 || next >= static_cast<int>(items.size()))
        return;
    selected = static_cast<std::size_t>(next);
    brls::Application::getAudioPlayer()->play(brls::SOUND_FOCUS_CHANGE);
}

void HomeView::activate()
{
    switch (items[selected].kind)
    {
        case Tile::Continue:
            play(items[selected].title);
            break;
        case Tile::Games:
            play("");
            break;
        case Tile::Steam:
            play("Modo Steam");
            break;
        case Tile::Desktop:
            play("Escritorio del PC");
            break;
        case Tile::Controls:
            ControlsView::open();
            break;
        case Tile::Files:
            FilesView::open(hosts[current]);
            break;
        case Tile::Power:
            powerOn();
            break;
        case Tile::Wake:
            wake();
            break;
        case Tile::Add:
            openAddHost();
            break;
        case Tile::Host:
            openHost();
            break;
        case Tile::Settings:
            openSettings();
            break;
        case Tile::About:
            openAbout();
            break;
        case Tile::Update:
            installUpdate();
            break;
    }
}

// Touch: a first tap chooses the arch, a second one opens it.
void HomeView::tapped(float x, float y)
{
    if (y < ARCH_Y - ARCH_H * GROWTH || y > ARCH_Y + ARCH_H)
        return;
    for (std::size_t i = 0; i < items.size(); ++i)
    {
        const float left  = tileLeft(i);
        const float width = ARCH_W * (i == selected ? 1.0f + GROWTH : 1.0f);
        if (x < left || x > left + width)
            continue;
        if (i == selected)
            activate();
        else
            selected = i;
        return;
    }
}

void HomeView::selectHost(int step)
{
    const int count = static_cast<int>(hosts.size());
    if (count < 2)
        return;
    current = static_cast<std::size_t>((static_cast<int>(current) + step + count) % count);
    remember("last_host", hosts[current].name);
    waking = false;
    showHost();
}

void HomeView::showHost()
{
    state = State::Searching;
    where = hosts[current].name;
    warning.clear();
    nextCheck = {};
    buildItems();
}

void HomeView::showStatus(const network::HostStatus& status)
{
    using network::HostPresence;
    const State before = state;
    if (status.presence == HostPresence::Unreachable)
    {
        if (waking && std::chrono::steady_clock::now() < wakeDeadline)
            return;
        waking  = false;
        state   = State::Asleep;
        where   = hosts[current].name + ", " + text("asleep");
        warning = text(status.wrongPc ? "wrong_pc_hint" : hosts[current].external.empty() ? "off_hint_no_external" : "off_hint");
    }
    else
    {
        waking             = false;
        state              = State::Awake;
        const bool isHome  = status.presence == HostPresence::Home;
        const int ping     = std::max(1, status.roundTripMs);
        where              = hosts[current].name + ", " + text(isHome ? "at_home" : "away") + " · " + std::to_string(ping) + " ms";
        warning            = ping > 45 ? text("slow_hint") : status.busy ? text("busy_hint") : "";
        if (isHome && std::chrono::steady_clock::now() - plugAsked > std::chrono::minutes(1))
        {
            plugAsked = std::chrono::steady_clock::now();
            learnPlug(hosts[current]);
        }
    }
    if (state != before && (state == State::Asleep || before == State::Asleep))
    {
        selected = items.size(); // Starts again at the first arch
        buildItems();
    }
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

void HomeView::play(const std::string& app)
{
    remember("last_host", hosts[current].name);
    auto* frame = new brls::AppletFrame(new SessionAppSelect(hosts[current].name, app));
    frame->setTitle(hosts[current].name);
    brls::Application::pushActivity(new brls::Activity(frame));
}

void HomeView::openHost()
{
    auto* frame = new brls::AppletFrame(HostMenuTab::create(hosts[current]));
    frame->setTitle(hosts[current].name);
    brls::Application::pushActivity(new brls::Activity(frame));
}

std::string HomeView::plugFile() const
{
    return "ux0:data/volantis/plug-" + files::safeName(hosts[current].name) + ".txt";
}

// At home the PC says which plug feeds it, to be able to switch it on from elsewhere.
void HomeView::learnPlug(const HostInfo& host)
{
    std::thread([host, file = plugFile()]()
        {
        if (GameStreamClient::instance().getKeyDirFor(host.ip).empty())
            GameStreamClient::instance().verifyPairing(host);
        const std::string keyDir = GameStreamClient::instance().getKeyDirFor(host.ip);
        if (!keyDir.empty())
            files::plug::learn(host.ip, keyDir, file); })
        .detach();
}

void HomeView::powerOn()
{
    files::plug::Plug plug;
    if (!files::plug::load(plugFile(), plug))
        return;
    auto* confirm = new brls::Dialog(text("power_confirm"));
    confirm->addButton(text("power_no"), []() { });
    confirm->addButton(text("power_yes"), [this, state = worker, plug]()
        {
        brls::Application::notify(text("powering"));
        std::thread([this, state, plug]()
            {
            const bool sent = files::plug::powerCycle(plug, "app0:resources/cacert.pem");
            brls::sync([this, state, sent]()
                {
                if (!sent)
                {
                    brls::Application::notify(text("power_failed"));
                    return;
                }
                if (!state->alive.load())
                    return;
                waking       = true;
                wakeDeadline = std::chrono::steady_clock::now() + std::chrono::minutes(3);
                nextCheck    = {};
                warning      = text("powering_hint"); }); })
            .detach(); });
    confirm->open();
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
    warning      = text("waking_hint");
    brls::Application::notify(text("waking"));
}

void HomeView::checkForUpdate()
{
    if (updateChecked)
    {
        // Only over a quiet home screen, and once: afterwards its arch stays there.
        if (!updateOffered && update::isNewer(newest.version, VOLANTIS_VERSION) && !brls::Application::isInputBlocks()
            && brls::Application::getActivitiesStack().size() == 1)
        {
            updateOffered = true;
            if (setting("update_tried") == newest.version)
                return;
            remember("update_tried", newest.version);
            installUpdate();
        }
        return;
    }
    if (std::chrono::steady_clock::now() < nextUpdateCheck || worker->checkingUpdate.exchange(true))
        return;
    nextUpdateCheck = std::chrono::steady_clock::now() + UPDATE_RETRY;
    std::thread([this, state = worker, language = brls::Application::getLocale()]()
        {
        update::Release release;
        const bool found = update::findRelease(language, release);
        brls::sync([this, state, found, release]()
            {
            state->checkingUpdate.store(false);
            if (!found)
                return;
            newest        = release;
            updateChecked = true;
            if (state->alive.load())
                this->buildItems(); }); })
        .detach();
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
            // A failed download is tried again on the next start.
            remember("update_tried", "");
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
    if (!items.empty())
        buildItems(); // The last game may have changed
    nextCheck = {};
}

// Where an arch starts, following the selection as it moves.
float HomeView::tileLeft(std::size_t tile) const
{
    const float step   = ARCH_W + GAP;
    const float scroll = std::max(0.0f, std::min((shown - 3.0f) * step, (static_cast<float>(items.size()) - 5.0f) * step - 53.0f));
    float left         = LEFT - std::max(0.0f, scroll);
    for (std::size_t i = 0; i < tile; ++i)
    {
        const float chosen = std::max(0.0f, 1.0f - std::fabs(static_cast<float>(i) - shown));
        left += ARCH_W * (1.0f + GROWTH * chosen) + GAP;
    }
    return left;
}

void HomeView::drawTile(NVGcontext* vg, std::size_t tile)
{
    const float chosen = std::max(0.0f, 1.0f - std::fabs(static_cast<float>(tile) - shown));
    const float grow   = 1.0f + GROWTH * chosen;
    const float width  = ARCH_W * grow;
    const float height = ARCH_H * grow;
    const float x      = tileLeft(tile);
    const float y      = ARCH_Y + ARCH_H - height;
    if (x > 1280.0f || x + width < 0.0f)
        return;

    // Engravings are printed on sand; asleep they take the colour of ice.
    const float ice = 1.0f - fire;
    fill(vg, x, y, width, height, nvgImagePattern(vg, x, y, width, height, 0, volantis::picture(vg, items[tile].picture), 1.0f));

    nvgBeginPath(vg);
    nvgMoveTo(vg, x, y + height);
    nvgLineTo(vg, x, y + width * 0.5f);
    nvgArc(vg, x + width * 0.5f, y + width * 0.5f, width * 0.5f, PI, 2.0f * PI, NVG_CW);
    nvgLineTo(vg, x + width, y + height);
    nvgClosePath(vg);
    nvgFillColor(vg, nvgRGBA(0x30, 0x70, 0x90, static_cast<unsigned char>(70 * ice)));
    nvgFill(vg);
    nvgFillColor(vg, nvgRGBA(0x08, 0x02, 0x03, static_cast<unsigned char>(125 * (1.0f - chosen))));
    nvgFill(vg);

    if (chosen > 0.01f)
    {
        NVGcolor line = nvgLerpRGBA(volantis::ICE, volantis::EMBER, fire);
        line.a        = chosen;
        nvgBeginPath(vg);
        nvgRect(vg, x, ARCH_Y + ARCH_H + 9.0f, width, 3.0f);
        nvgFillColor(vg, line);
        nvgFill(vg);
    }
}

// Snow while the PC sleeps, embers when it is awake.
void HomeView::drawParticles(NVGcontext* vg, bool embers, float amount)
{
    const int count = embers ? 34 : 60;
    for (int i = 0; i < count; ++i)
    {
        const float speed = (embers ? 0.05f : 0.08f) + scatter(i, 3) * 0.09f;
        float fall        = std::fmod(scatter(i, 2) + seconds * speed, 1.0f);
        const float sway  = std::sin(seconds * 1.1f + scatter(i, 4) * 6.0f) * 16.0f;
        const float x     = embers ? 500.0f + scatter(i, 1) * 780.0f + sway : std::fmod(scatter(i, 1) * 1460.0f - seconds * 30.0f + sway + 14600.0f, 1460.0f) - 80.0f;
        const float y     = embers ? (1.0f - fall) * 560.0f : fall * 720.0f;
        const float alpha = embers ? std::min(1.0f, (1.0f - fall) * 3.0f) * (0.6f + fall * 0.4f) : 0.75f;
        NVGcolor color    = embers ? nvgRGB(0xff, 0xa0, 0x5a) : nvgRGB(0xe6, 0xf2, 0xf7);
        color.a           = alpha * amount;
        nvgBeginPath(vg);
        nvgRect(vg, x, y, 1.5f + scatter(i, 5) * 2.5f, 1.5f + scatter(i, 5) * 2.5f);
        nvgFillColor(vg, color);
        nvgFill(vg);
    }
}

void HomeView::drawHints(NVGcontext* vg)
{
    const int font = brls::Application::getDefaultFont();
    const float y  = 688.0f;
    float x        = 68.0f;
    nvgStrokeColor(vg, volantis::SAND);
    auto circle = [vg, y](float cx)
    {
        nvgBeginPath(vg);
        nvgCircle(vg, cx, y - 8.0f, 13.0f);
        nvgStrokeWidth(vg, 1.4f);
        nvgStroke(vg);
        nvgBeginPath(vg);
        nvgStrokeWidth(vg, 2.0f);
    };
    auto label = [vg, font, y, &x](const std::string& value)
    {
        write(vg, font, 24.0f, volantis::SAND, x + 40.0f, y, value);
        float bounds[4];
        nvgTextBounds(vg, 0, 0, value.c_str(), nullptr, bounds);
        x += 40.0f + bounds[2] - bounds[0] + 40.0f;
    };

    const float cy = y - 8.0f;
    circle(x + 13.0f);
    nvgMoveTo(vg, x + 8.0f, cy - 5.0f);
    nvgLineTo(vg, x + 18.0f, cy + 5.0f);
    nvgMoveTo(vg, x + 18.0f, cy - 5.0f);
    nvgLineTo(vg, x + 8.0f, cy + 5.0f);
    nvgStroke(vg);
    label(text("choose"));
    if (!hosts.empty() && state != State::Asleep)
    {
        circle(x + 13.0f);
        nvgMoveTo(vg, x + 13.0f, cy - 7.0f);
        nvgLineTo(vg, x + 19.5f, cy + 4.5f);
        nvgLineTo(vg, x + 6.5f, cy + 4.5f);
        nvgClosePath(vg);
        nvgStroke(vg);
        label(text("controls"));
    }
    if (hosts.size() > 1)
    {
        circle(x + 13.0f);
        nvgRect(vg, x + 8.0f, cy - 5.0f, 10.0f, 10.0f);
        nvgStroke(vg);
        label(text("change_pc"));
    }

    nvgBeginPath(vg);
    const float end = 1214.0f;
    float bounds[4];
    nvgFontFaceId(vg, font);
    nvgFontSize(vg, 24.0f);
    nvgTextBounds(vg, 0, 0, text("settings").c_str(), nullptr, bounds);
    const float pill = end - (bounds[2] - bounds[0]) - 98.0f;
    nvgRoundedRect(vg, pill, y - 22.0f, 80.0f, 28.0f, 14.0f);
    nvgStrokeWidth(vg, 1.4f);
    nvgStroke(vg);
    write(vg, font, 18.0f, volantis::SAND, pill + 40.0f, y - 2.0f, "START", NVG_ALIGN_CENTER);
    write(vg, font, 24.0f, volantis::SAND, end, y, text("settings"), NVG_ALIGN_RIGHT);
}

void HomeView::draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style, brls::FrameContext* ctx)
{
    const auto now = std::chrono::steady_clock::now();
    const float dt = lastFrame == std::chrono::steady_clock::time_point {}
        ? 0.0f
        : std::min(0.05f, std::chrono::duration<float>(now - lastFrame).count());
    lastFrame = now;
    seconds += dt;
    shown += (static_cast<float>(selected) - shown) * std::min(1.0f, dt * 14.0f);
    // The fire spreads when the PC answers and dies out when it stops doing so.
    const float target = state == State::Awake ? 1.0f : 0.0f;
    fire               = target > fire ? std::min(target, fire + dt / 1.1f) : std::max(target, fire - dt / 0.6f);

    nvgSave(vg);
    nvgTranslate(vg, x, y);
    const float sway = std::sin(seconds * 0.3f) * 8.0f;
    auto backdrop    = [&](const char* name)
    { return nvgImagePattern(vg, -16.0f + sway, -8.0f, width + 32.0f, height + 16.0f, 0, volantis::picture(vg, name), 1.0f); };
    if (fire < 1.0f)
    {
        fill(vg, 0, 0, width, height, backdrop("hielo.jpg"));
        drawParticles(vg, false, 1.0f - fire);
    }
    if (fire > 0.0f)
    {
        const float spread = fire * fire * (3.0f - 2.0f * fire);
        const float radius = spread * 1500.0f;
        if (fire < 1.0f)
        {
            nvgBeginPath(vg);
            nvgCircle(vg, 175.0f, 520.0f, radius);
            nvgFillPaint(vg, backdrop("fuego.jpg"));
            nvgFill(vg);
            // The burning edge of the circle
            nvgBeginPath(vg);
            nvgCircle(vg, 175.0f, 520.0f, radius);
            nvgStrokeWidth(vg, 18.0f);
            nvgStrokeColor(vg, nvgRGBA(0xff, 0x9a, 0x40, 150));
            nvgStroke(vg);
            nvgStrokeWidth(vg, 4.0f);
            nvgStrokeColor(vg, nvgRGB(0xff, 0xe2, 0xa8));
            nvgStroke(vg);
        }
        else
            fill(vg, 0, 0, width, height, backdrop("fuego.jpg"));
        drawParticles(vg, true, fire);
    }

    const int title = volantis::titleFont();
    const int body  = brls::Application::getDefaultFont();
    fill(vg, 66.0f, 34.0f, 44.0f, 44.0f, nvgImagePattern(vg, 66.0f, 34.0f, 44.0f, 44.0f, 0, volantis::picture(vg, "emblema.png"), 1.0f));
    write(vg, title, 34.0f, volantis::CREAM, 124.0f, 68.0f, "Volantis");
    if (!where.empty())
        write(vg, body, 24.0f, volantis::SAND, 1214.0f, 66.0f, where, NVG_ALIGN_RIGHT);

    if (!items.empty())
    {
        const Item& item = items[selected];
        // The words follow the arch as it settles.
        const float off  = static_cast<float>(selected) - shown;
        const float fade = std::max(0.0f, 1.0f - std::fabs(off) * 1.4f);
        nvgSave(vg);
        nvgGlobalAlpha(vg, fade);
        nvgFontFaceId(vg, title);
        float size = 99.0f;
        float bounds[4];
        nvgFontSize(vg, size);
        nvgTextBounds(vg, 0, 0, item.title.c_str(), nullptr, bounds);
        if (bounds[2] - bounds[0] > 1150.0f)
            size *= 1150.0f / (bounds[2] - bounds[0]);
        write(vg, title, size, volantis::CREAM, 62.0f + off * 40.0f, 246.0f, item.title);
        const std::string subtitle = waking && item.kind == Tile::Wake ? text("waking") : item.subtitle;
        write(vg, body, 28.0f, volantis::SAND, 67.0f + off * 40.0f, 290.0f, subtitle);
        nvgRestore(vg);
        if (state == State::Searching)
            write(vg, body, 21.0f, volantis::SAND, 67.0f, 322.0f, text("searching"));
        else if (!warning.empty())
            write(vg, body, 21.0f, volantis::SAND, 67.0f, 322.0f, warning);
        for (std::size_t i = 0; i < items.size(); ++i)
            drawTile(vg, i);
        drawHints(vg);
    }
    nvgRestore(vg);

    checkForUpdate();
    if (!hosts.empty() && !worker->busy.load() && std::chrono::steady_clock::now() >= nextCheck)
        requestStatus();
}
