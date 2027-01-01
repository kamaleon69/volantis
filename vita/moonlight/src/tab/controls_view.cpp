/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#include "tab/controls_view.hpp"

#include <psp2/ctrl.h>
#include <psp2/touch.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "controller/ControllerInput.hpp"
#include "controller/input_types.hpp"
#include "shortcuts/shortcut_manager.hpp"
#include "view/volantis_style.hpp"

namespace
{

using volantis::CREAM;
using volantis::EMBER;
using volantis::SAND;

constexpr int MODES       = 3; // Classic, action and made to measure
constexpr int ENTRIES     = 6;
constexpr int VISIBLE     = 7;
constexpr float ROW_H     = 54.0f;
constexpr float ROW_TOP   = 156.0f;
constexpr float PI        = 3.14159265f;
const NVGcolor FAINT      = nvgRGB(0xc9, 0xa8, 0x93);
const NVGcolor DARK       = nvgRGB(0x2a, 0x0e, 0x0e);
const char* const MENU[]  = { "classic", "action", "custom", "touch", "shortcuts", "test" };
constexpr int SHORTCUTS   = 6; // Menu, keyboard and four of the player's own

// Buttons a shortcut can be made of, in the order they are named.
struct Physical
{
    std::uint32_t mask;
    const char* name; // Without one it is translated from "key_..."
    const char* key;
};
const Physical PHYSICAL[] = { { SCE_CTRL_SELECT, "SELECT", nullptr }, { SCE_CTRL_START, "START", nullptr }, { SCE_CTRL_L1, "L", nullptr },
    { SCE_CTRL_R1, "R", nullptr }, { SCE_CTRL_UP, nullptr, "up" }, { SCE_CTRL_DOWN, nullptr, "down" }, { SCE_CTRL_LEFT, nullptr, "left" },
    { SCE_CTRL_RIGHT, nullptr, "right" }, { SCE_CTRL_TRIANGLE, nullptr, "triangle" }, { SCE_CTRL_CIRCLE, nullptr, "circle" },
    { SCE_CTRL_CROSS, nullptr, "cross" }, { SCE_CTRL_SQUARE, nullptr, "square" } };
const char* const CONTROL[] = { "l", "r", "rear_nw", "rear_ne", "rear_sw", "rear_se", "cross", "circle", "square", "triangle" };

struct Choice
{
    const char* key; // Name in the translations; without one, the label is used as it is
    const char* label;
    std::uint32_t code;
};

constexpr std::uint32_t PAD    = controller::INPUT_TYPE_GAMEPAD;
constexpr std::uint32_t ANALOG = controller::INPUT_TYPE_ANALOG;

const Choice CHOICES[] = {
    { "a", "A", PAD | 0x1000 }, { "b", "B", PAD | 0x2000 }, { "x", "X", PAD | 0x4000 }, { "y", "Y", PAD | 0x8000 },
    { nullptr, "L1", PAD | 0x0100 }, { nullptr, "R1", PAD | 0x0200 },
    { "l2", "L2", ANALOG | controller::ANALOG_LEFT_TRIGGER }, { "r2", "R2", ANALOG | controller::ANALOG_RIGHT_TRIGGER },
    { nullptr, "L3", PAD | 0x0040 }, { nullptr, "R3", PAD | 0x0080 },
    { nullptr, "Start", PAD | 0x0010 }, { nullptr, "Select", PAD | 0x0020 },
    { "guide", "", PAD | 0x0400 }, { "nothing", "", 0 }
};
constexpr int CHOICE_COUNT = static_cast<int>(sizeof(CHOICES) / sizeof(CHOICES[0]));

std::string text(const std::string& key)
{
    return brls::getStr("volantis/pad/" + key);
}

int choiceOf(std::uint32_t code)
{
    for (int i = 0; i < CHOICE_COUNT; ++i)
    {
        if (CHOICES[i].code == code)
            return i;
    }
    return CHOICE_COUNT - 1;
}

std::string nameOf(std::uint32_t code)
{
    const Choice& choice = CHOICES[choiceOf(code)];
    return choice.key ? text(std::string("send_") + choice.key) : std::string(choice.label);
}

void write(NVGcontext* vg, int font, float size, NVGcolor color, float x, float y, const std::string& value, int align = NVG_ALIGN_LEFT)
{
    nvgFontFaceId(vg, font);
    nvgFontSize(vg, size);
    nvgFillColor(vg, color);
    nvgTextAlign(vg, align | NVG_ALIGN_BASELINE);
    nvgText(vg, x, y, value.c_str(), nullptr);
}

float widthOf(NVGcontext* vg, int font, float size, const std::string& value)
{
    float bounds[4];
    nvgFontFaceId(vg, font);
    nvgFontSize(vg, size);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
    nvgTextBounds(vg, 0, 0, value.c_str(), nullptr, bounds);
    return bounds[2] - bounds[0];
}

// A button of the console and what it does here: 'X', 'O', 'S' (square) or 'T' (triangle).
void hint(NVGcontext* vg, float& x, char glyph, const std::string& value)
{
    const float y  = 688.0f;
    const float cy = y - 8.0f;
    const float cx = x + 13.0f;
    nvgBeginPath(vg);
    nvgCircle(vg, cx, cy, 13.0f);
    nvgStrokeColor(vg, SAND);
    nvgStrokeWidth(vg, 1.4f);
    nvgStroke(vg);
    nvgBeginPath(vg);
    if (glyph == 'X')
    {
        nvgMoveTo(vg, cx - 5, cy - 5);
        nvgLineTo(vg, cx + 5, cy + 5);
        nvgMoveTo(vg, cx + 5, cy - 5);
        nvgLineTo(vg, cx - 5, cy + 5);
    }
    else if (glyph == 'O')
        nvgCircle(vg, cx, cy, 6.0f);
    else if (glyph == 'S')
        nvgRect(vg, cx - 5, cy - 5, 10, 10);
    else
    {
        nvgMoveTo(vg, cx, cy - 7);
        nvgLineTo(vg, cx + 6.5f, cy + 4.5f);
        nvgLineTo(vg, cx - 6.5f, cy + 4.5f);
        nvgClosePath(vg);
    }
    nvgStrokeWidth(vg, 2.0f);
    nvgStroke(vg);
    const int font = brls::Application::getDefaultFont();
    write(vg, font, 24.0f, SAND, x + 40.0f, y, value);
    x += 40.0f + widthOf(vg, font, 24.0f, value) + 40.0f;
}

std::string comboName(std::uint32_t mask)
{
    std::string name;
    for (const auto& button : PHYSICAL)
    {
        if (mask & button.mask)
            name += (name.empty() ? "" : " + ") + (button.name ? std::string(button.name) : text(std::string("key_") + button.key));
    }
    return name.empty() ? text("unset") : name;
}

// What the app's own shortcuts (menu and keyboard) are made of.
std::uint32_t appCombo(int row)
{
    const auto config   = shortcuts::ShortcutManager::instance().getConfig();
    std::uint32_t mask  = 0;
    for (std::uint32_t button : (row == 0 ? config.pause : config.keyboard).buttons)
        mask |= button;
    return mask;
}

void setAppCombo(int row, std::uint32_t first, std::uint32_t second)
{
    shortcuts::ShortcutCombo combo;
    combo.buttons = { first, second, 0 };
    shortcuts::ShortcutManager::instance().setActionCombo(row == 0 ? shortcuts::ShortcutAction::Pause : shortcuts::ShortcutAction::Keyboard, combo, true);
}

// Physical controls held now, as bits in the order of `button_map`.
unsigned held()
{
    SceCtrlData pad {};
    sceCtrlPeekBufferPositive(0, &pad, 1);
    unsigned bits = 0;
    const std::pair<int, unsigned> buttons[] = { { 0, SCE_CTRL_LTRIGGER | SCE_CTRL_L1 }, { 1, SCE_CTRL_RTRIGGER | SCE_CTRL_R1 },
        { 6, SCE_CTRL_CROSS }, { 7, SCE_CTRL_CIRCLE }, { 8, SCE_CTRL_SQUARE }, { 9, SCE_CTRL_TRIANGLE } };
    for (const auto& button : buttons)
    {
        if (pad.buttons & button.second)
            bits |= 1u << button.first;
    }
    SceTouchData back {};
    sceTouchPeek(SCE_TOUCH_PORT_BACK, &back, 1);
    for (unsigned i = 0; i < back.reportNum; ++i)
    {
        const bool left = back.report[i].x < 960;
        const bool top  = back.report[i].y < 544;
        bits |= 1u << (top ? (left ? 2 : 3) : (left ? 4 : 5));
    }
    return bits;
}

}

ControlsView::ControlsView()
{
    ConfigManager config;
    config.load();
    settings = config.getVideoSettings();
    selected = mode();
    sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START);

    this->setGrow(1.0f);
    this->setFocusable(true);
    this->setHideHighlight(true);
    this->setHideHighlightBackground(true);
    this->setHideHighlightBorder(true);
    this->setHideClickAnimation(true);
    this->registerClickAction([this](brls::View*)
        { this->accept(); return true; });
    this->registerAction("", brls::BUTTON_NAV_UP, [this](brls::View*)
        { this->move(-1); return true; }, true, true);
    this->registerAction("", brls::BUTTON_NAV_DOWN, [this](brls::View*)
        { this->move(1); return true; }, true, true);
    this->registerAction("", brls::BUTTON_NAV_LEFT, [this](brls::View*)
        { this->change(-1); return true; }, true, true);
    this->registerAction("", brls::BUTTON_NAV_RIGHT, [this](brls::View*)
        { this->change(1); return true; }, true, true);
    this->registerAction("", brls::BUTTON_B, [this](brls::View*)
        { this->back(); return true; }, true);
    this->registerAction("", brls::BUTTON_X, [this](brls::View*)
        { this->square(); return true; }, true);
    this->registerAction("", brls::BUTTON_Y, [this](brls::View*)
        { this->capture(); return true; }, true);
    this->addGestureRecognizer(new brls::TapGestureRecognizer([this](brls::TapGestureStatus status, brls::Sound*)
        {
        if (status.state == brls::GestureState::END)
            this->tapped(status.position.x - this->getX(), status.position.y - this->getY()); }));
}

void ControlsView::open()
{
    brls::Application::pushActivity(new brls::Activity(new ControlsView()));
}

int ControlsView::mode() const
{
    return settings.custom_buttons ? 2 : settings.swap_shoulder_buttons ? 1 : 0;
}

int ControlsView::rows() const
{
    return page == Page::Menu ? ENTRIES : page == Page::Custom ? 10 : page == Page::Touch ? 7 : page == Page::Shortcuts ? SHORTCUTS : 0;
}

void ControlsView::move(int step)
{
    const int count = rows();
    if (capturing || count == 0)
        return;
    const int next = std::max(0, std::min(count - 1, selected + step));
    if (next == selected)
        return;
    selected = next;
    first    = std::max(selected - VISIBLE + 1, std::min(first, selected));
    brls::Application::getAudioPlayer()->play(brls::SOUND_FOCUS_CHANGE);
}

// Left and right on a row of one of the tables.
void ControlsView::change(int step)
{
    if (capturing)
        return;
    if (page == Page::Custom)
    {
        auto& code = settings.button_map[selected];
        code       = CHOICES[(choiceOf(code) + step + CHOICE_COUNT) % CHOICE_COUNT].code;
    }
    else if (page == Page::Touch)
    {
        auto scale = [step](float value)
        { return std::max(0.2f, std::min(3.0f, std::round((value + 0.2f * step) * 5.0f) / 5.0f)); };
        switch (selected)
        {
            case 0:
                settings.enable_motion_controls = !settings.enable_motion_controls;
                break;
            case 1:
                settings.motion_controls_scalar_x = scale(settings.motion_controls_scalar_x);
                break;
            case 2:
                settings.motion_controls_scalar_y = scale(settings.motion_controls_scalar_y);
                break;
            case 3:
                settings.trackpad_pointer_speed = std::max(20, std::min(200, settings.trackpad_pointer_speed + 10 * step));
                break;
            case 4:
                settings.trackpad_invert_scroll = !settings.trackpad_invert_scroll;
                break;
            case 5:
                settings.rear_touch.enabled = !settings.rear_touch.enabled;
                break;
            case 6:
                settings.sprint_double_tap = !settings.sprint_double_tap;
                break;
        }
    }
    else if (page == Page::Shortcuts && selected >= 2)
    {
        auto& code = settings.combo_actions[selected - 2];
        code       = CHOICES[(choiceOf(code) + step + CHOICE_COUNT) % CHOICE_COUNT].code;
    }
    else
        return;
    save();
}

void ControlsView::accept()
{
    if (capturing)
        return;
    if (page == Page::Shortcuts)
    {
        capturing = true;
        released  = false;
        waited    = 0;
        return;
    }
    if (page != Page::Menu)
    {
        change(1);
        return;
    }
    if (selected < MODES)
    {
        settings.custom_buttons        = selected == 2;
        settings.swap_shoulder_buttons = selected == 1;
        if (selected != 0)
            settings.rear_touch.enabled = true;
        save();
        if (selected == 2)
            square();
        return;
    }
    page       = selected == 3 ? Page::Touch : selected == 4 ? Page::Shortcuts : Page::Test;
    selected   = 0;
    first      = 0;
    holdCircle = 0;
}

void ControlsView::back()
{
    if (capturing || page == Page::Test) // The test leaves by holding the button
        return;
    if (page == Page::Menu)
    {
        brls::Application::popActivity();
        return;
    }
    selected = page == Page::Custom ? 2 : page == Page::Touch ? 3 : 4;
    page     = Page::Menu;
    first    = 0;
}

// On the menu, edits the table of «A mi gusto»; on the table, goes back to the factory one.
void ControlsView::square()
{
    if (capturing)
        return;
    if (page == Page::Menu)
    {
        page     = Page::Custom;
        selected = 0;
        first    = 0;
    }
    else if (page == Page::Custom)
    {
        settings.button_map = controller::DEFAULT_BUTTON_MAP;
        save();
        brls::Application::notify(text("restored"));
    }
    else if (page == Page::Shortcuts)
    {
        // The app's shortcuts go back to the factory ones; the player's are removed.
        if (selected == 0)
            setAppCombo(0, SCE_CTRL_SELECT, SCE_CTRL_START);
        else if (selected == 1)
            setAppCombo(1, SCE_CTRL_START, SCE_CTRL_LEFT);
        else
        {
            settings.combo_buttons[selected - 2] = 0;
            settings.combo_actions[selected - 2] = 0;
            save();
        }
    }
}

void ControlsView::capture()
{
    if (page != Page::Custom || capturing)
        return;
    capturing = true;
    released  = false;
}

// Two buttons held together become the shortcut of the chosen row.
void ControlsView::record(unsigned buttons)
{
    std::uint32_t pair[2] = {};
    int count             = 0;
    for (const auto& button : PHYSICAL)
    {
        if ((buttons & button.mask) && count++ < 2)
            pair[count - 1] = button.mask;
    }
    if (count < 2)
        return;
    const std::uint32_t mask = pair[0] | pair[1];
    capturing                = false;
    released                 = false;
    for (int row = 0; row < SHORTCUTS; ++row)
    {
        const std::uint32_t other = row < 2 ? appCombo(row) : settings.combo_buttons[row - 2];
        if (row != selected && other == mask)
        {
            brls::Application::notify(text("taken"));
            return;
        }
    }
    if (selected < 2)
        setAppCombo(selected, pair[0], pair[1]);
    else
    {
        settings.combo_buttons[selected - 2] = mask;
        if (!settings.combo_actions[selected - 2])
            settings.combo_actions[selected - 2] = PAD | 0x0040; // L3, to run
        save();
    }
}

void ControlsView::tapped(float x, float y)
{
    if (capturing || page == Page::Test)
        return;
    if (page == Page::Menu)
    {
        if (x > 600.0f)
            return;
        float top = 142.0f;
        for (int i = 0; i < ENTRIES; ++i)
        {
            const float height = i == selected ? 144.0f : 66.0f;
            if (y >= top && y < top + height)
            {
                if (i == selected)
                    accept();
                else
                    selected = i;
                return;
            }
            top += height;
        }
        return;
    }
    const int row = first + static_cast<int>(std::floor((y - ROW_TOP) / ROW_H));
    if (x > 600.0f || y < ROW_TOP || row >= std::min(rows(), first + VISIBLE))
        return;
    if (row == selected)
        change(1);
    else
        selected = row;
}

void ControlsView::save()
{
    const VideoSettings chosen = settings;
    ConfigManager config;
    config.updateVideoSettings([&chosen](VideoSettings& stored)
        {
        stored.custom_buttons           = chosen.custom_buttons;
        stored.button_map               = chosen.button_map;
        stored.sprint_double_tap        = chosen.sprint_double_tap;
        stored.combo_buttons            = chosen.combo_buttons;
        stored.combo_actions            = chosen.combo_actions;
        stored.swap_shoulder_buttons    = chosen.swap_shoulder_buttons;
        stored.rear_touch.enabled       = chosen.rear_touch.enabled;
        stored.enable_motion_controls   = chosen.enable_motion_controls;
        stored.motion_controls_scalar_x = chosen.motion_controls_scalar_x;
        stored.motion_controls_scalar_y = chosen.motion_controls_scalar_y;
        stored.trackpad_pointer_speed   = chosen.trackpad_pointer_speed;
        stored.trackpad_invert_scroll   = chosen.trackpad_invert_scroll; });
    if (g_controllerInput)
    {
        g_controllerInput->applyRearTouchSettings(chosen.rear_touch);
        g_controllerInput->applyButtonSettings(chosen);
    }
}

void ControlsView::drawConsole(NVGcontext* vg, float x, float y, unsigned lit)
{
    // Drawn 640 wide and 192 high, from the top of the shoulder buttons.
    nvgSave(vg);
    nvgTranslate(vg, x, y);
    nvgStrokeWidth(vg, 2.0f);
    nvgStrokeColor(vg, CREAM);
    auto part = [vg](bool on)
    {
        if (on)
        {
            nvgFillColor(vg, nvgRGBA(0xf0, 0x66, 0x2f, 130));
            nvgFill(vg);
        }
        nvgStrokeColor(vg, on ? EMBER : CREAM);
        nvgStroke(vg);
    };
    for (int side = 0; side < 2; ++side)
    {
        const float left = side == 0 ? 46.0f : 456.0f;
        nvgBeginPath(vg);
        nvgRoundedRectVarying(vg, left, 0, 118, 16, side == 0 ? 16.0f : 2.0f, side == 0 ? 2.0f : 16.0f, 0, 0);
        part(lit & (1u << side));
    }
    nvgBeginPath(vg);
    nvgRoundedRect(vg, 0, 14, 620, 192, 96);
    part(false);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, 139, 30, 342, 160, 4);
    part(false);
    // The four zones of the rear panel, seen through the screen.
    for (int i = 0; i < 4; ++i)
    {
        if (!(lit & (1u << (2 + i))))
            continue;
        nvgBeginPath(vg);
        nvgRect(vg, 141.0f + (i % 2) * 169.0f, 32.0f + (i / 2) * 78.0f, 169, 78);
        part(true);
    }
    // Directions and sticks
    nvgBeginPath(vg);
    const float dx = 74, dy = 71, a = 8, b = 23;
    nvgMoveTo(vg, dx - a, dy - b);
    nvgLineTo(vg, dx + a, dy - b);
    nvgLineTo(vg, dx + a, dy - a);
    nvgLineTo(vg, dx + b, dy - a);
    nvgLineTo(vg, dx + b, dy + a);
    nvgLineTo(vg, dx + a, dy + a);
    nvgLineTo(vg, dx + a, dy + b);
    nvgLineTo(vg, dx - a, dy + b);
    nvgLineTo(vg, dx - a, dy + a);
    nvgLineTo(vg, dx - b, dy + a);
    nvgLineTo(vg, dx - b, dy - a);
    nvgLineTo(vg, dx - a, dy - a);
    nvgClosePath(vg);
    part(false);
    for (float sx : { 86.0f, 534.0f })
        for (float r : { 17.0f, 8.0f })
        {
            nvgBeginPath(vg);
            nvgCircle(vg, sx, 139, r);
            part(false);
        }
    const float face[4][3] = { { 546, 93, 6 }, { 568, 71, 7 }, { 524, 71, 8 }, { 546, 49, 9 } };
    for (const auto& button : face)
    {
        nvgBeginPath(vg);
        nvgCircle(vg, button[0], button[1], 10);
        part(lit & (1u << static_cast<int>(button[2])));
    }
    nvgRestore(vg);
}

void ControlsView::drawMenu(NVGcontext* vg)
{
    const int title = volantis::titleFont();
    const int body  = brls::Application::getDefaultFont();
    write(vg, title, 99.0f, CREAM, 62.0f, 110.0f, text("title"));
    float top = 142.0f;
    for (int i = 0; i < ENTRIES; ++i)
    {
        const bool chosen       = i == selected;
        const std::string label = text(MENU[i]);
        const float size        = chosen ? 58.0f : 40.0f;
        const float base        = top + (chosen ? 58.0f : 42.0f);
        write(vg, title, size, chosen ? CREAM : FAINT, 97.0f, base, label);
        if (i == mode())
            write(vg, body, 20.0f, EMBER, 97.0f + widthOf(vg, title, size, label) + 16.0f, base, text("in_use"));
        if (chosen)
        {
            write(vg, body, 24.0f, SAND, 97.0f, top + 92.0f, text(std::string(MENU[i]) + "_1"));
            write(vg, body, 24.0f, SAND, 97.0f, top + 122.0f, text(std::string(MENU[i]) + "_2"));
            nvgBeginPath(vg);
            nvgRect(vg, 66.0f, top + 10.0f, 4.0f, 122.0f);
            nvgFillColor(vg, EMBER);
            nvgFill(vg);
        }
        top += chosen ? 144.0f : 66.0f;
    }

    // What the highlighted mode does with the shoulders and the sticks
    const float cx = 590.0f, cy = 246.0f;
    drawConsole(vg, cx, cy, 0);
    if (selected < MODES)
    {
        const std::string l = selected == 1 ? nameOf(ANALOG | controller::ANALOG_LEFT_TRIGGER) : selected == 2 ? nameOf(settings.button_map[0]) : "L1";
        const std::string r = selected == 1 ? nameOf(ANALOG | controller::ANALOG_RIGHT_TRIGGER) : selected == 2 ? nameOf(settings.button_map[1]) : "R1";
        nvgBeginPath(vg);
        nvgMoveTo(vg, cx + 101, cy - 38);
        nvgLineTo(vg, cx + 101, cy);
        nvgMoveTo(vg, cx + 519, cy - 38);
        nvgLineTo(vg, cx + 519, cy);
        nvgMoveTo(vg, cx + 86, cy + 158);
        nvgLineTo(vg, cx + 86, cy + 238);
        nvgMoveTo(vg, cx + 534, cy + 158);
        nvgLineTo(vg, cx + 534, cy + 238);
        nvgStrokeColor(vg, EMBER);
        nvgStrokeWidth(vg, 2.0f);
        nvgStroke(vg);
        write(vg, body, 22.0f, CREAM, cx + 101, cy - 48, l, NVG_ALIGN_CENTER);
        write(vg, body, 22.0f, CREAM, cx + 519, cy - 48, r, NVG_ALIGN_CENTER);
        write(vg, body, 22.0f, CREAM, cx + 86, cy + 264, text("move"), NVG_ALIGN_CENTER);
        write(vg, body, 22.0f, CREAM, cx + 534, cy + 264, text("camera"), NVG_ALIGN_CENTER);
    }

    float x = 68.0f;
    hint(vg, x, 'X', text(selected < MODES ? "use" : "open"));
    hint(vg, x, 'S', text("customize"));
    hint(vg, x, 'O', text("back"));
}

void ControlsView::drawRows(NVGcontext* vg)
{
    const int title   = volantis::titleFont();
    const int body    = brls::Application::getDefaultFont();
    const bool custom = page == Page::Custom;
    write(vg, title, 80.0f, CREAM, 62.0f, 108.0f, text(custom ? "custom" : page == Page::Touch ? "touch" : "shortcuts"));

    for (int i = first; i < std::min(rows(), first + VISIBLE); ++i)
    {
        const bool chosen = i == selected;
        const float top   = ROW_TOP + (i - first) * ROW_H;
        nvgBeginPath(vg);
        nvgRect(vg, 66.0f, chosen ? top : top + ROW_H - 1.5f, 534.0f, chosen ? ROW_H : 1.5f);
        nvgFillColor(vg, chosen ? CREAM : nvgRGBA(0xf7, 0xe9, 0xd7, 45));
        nvgFill(vg);

        std::string label, value;
        if (custom)
        {
            label = text(std::string("control_") + CONTROL[i]);
            value = nameOf(settings.button_map[i]);
        }
        else if (page == Page::Shortcuts)
        {
            label = i == 0 ? text("sc_menu") : i == 1 ? text("sc_keyboard") : comboName(settings.combo_buttons[i - 2]);
            value = i < 2 ? comboName(appCombo(i)) : nameOf(settings.combo_actions[i - 2]);
        }
        else
        {
            static const char* const keys[] = { "gyro", "gyro_x", "gyro_y", "pointer", "natural", "rear", "sprint" };
            label        = text(keys[i]);
            auto onOff   = [](bool on)
            { return text(on ? "yes" : "no"); };
            auto decimal = [](float v)
            {
                char out[16];
                std::snprintf(out, sizeof(out), "%.1f", v);
                return std::string(out);
            };
            value = i == 0 ? onOff(settings.enable_motion_controls)
                : i == 1 ? decimal(settings.motion_controls_scalar_x)
                : i == 2 ? decimal(settings.motion_controls_scalar_y)
                : i == 3 ? std::to_string(settings.trackpad_pointer_speed) + " %"
                : i == 4 ? onOff(settings.trackpad_invert_scroll)
                : i == 5 ? onOff(settings.rear_touch.enabled)
                         : onOff(settings.sprint_double_tap);
        }
        const NVGcolor ink = chosen ? DARK : SAND;
        write(vg, body, 26.0f, ink, 80.0f, top + 36.0f, label);
        write(vg, body, 26.0f, ink, 586.0f, top + 36.0f, chosen && (page != Page::Shortcuts || i >= 2) ? "‹  " + value + "  ›" : value, NVG_ALIGN_RIGHT);
    }

    drawConsole(vg, 630.0f, 240.0f, custom ? 1u << selected : 0u);
    float x = 68.0f;
    if (capturing)
        write(vg, body, 26.0f, EMBER, x, 688.0f, text(page == Page::Shortcuts ? "press_two" : "press"));
    else if (page == Page::Shortcuts)
    {
        hint(vg, x, 'X', text("press_combo"));
        hint(vg, x, 'S', text("remove"));
        hint(vg, x, 'O', text("save_back"));
    }
    else if (custom)
    {
        hint(vg, x, 'X', text("change"));
        hint(vg, x, 'T', text("press_to_choose"));
        hint(vg, x, 'S', text("restore"));
        hint(vg, x, 'O', text("save_back"));
    }
    else
    {
        hint(vg, x, 'X', text("change"));
        hint(vg, x, 'O', text("save_back"));
    }
}

void ControlsView::drawTest(NVGcontext* vg)
{
    const int title = volantis::titleFont();
    const int body  = brls::Application::getDefaultFont();
    const unsigned bits = held();
    write(vg, title, 80.0f, CREAM, 62.0f, 108.0f, text("test"));
    drawConsole(vg, 330.0f, 220.0f, bits);

    float y = 500.0f;
    float x = 330.0f;
    int shown = 0;
    for (int i = 0; i < 10; ++i)
    {
        if (!(bits & (1u << i)))
            continue;
        std::uint32_t code;
        const bool rear = i >= 2 && i <= 5;
        if (settings.custom_buttons)
            code = settings.button_map[i];
        else if (rear)
        {
            const auto& panel = settings.rear_touch;
            const std::uint32_t action[] = { panel.actionNorthWest, panel.actionNorthEast, panel.actionSouthWest, panel.actionSouthEast };
            code = settings.swap_shoulder_buttons ? controller::DEFAULT_BUTTON_MAP[i] : action[i - 2];
        }
        else if (i < 2)
            code = settings.swap_shoulder_buttons ? controller::DEFAULT_BUTTON_MAP[i] : PAD | (i == 0 ? 0x0100u : 0x0200u);
        else
            code = controller::DEFAULT_BUTTON_MAP[i];
        const bool off = rear && !settings.rear_touch.enabled;
        write(vg, body, 26.0f, CREAM, x, y, text(std::string("control_") + CONTROL[i]) + ": " + (off ? text("send_nothing") : nameOf(code)));
        y += 38.0f;
        if (++shown == 3)
            break;
    }
    if (shown == 0)
        write(vg, body, 26.0f, SAND, 640.0f, 500.0f, text("test_hint"), NVG_ALIGN_CENTER);

    float hx = 68.0f;
    hint(vg, hx, 'O', text("hold_back"));
    holdCircle = (bits & (1u << 7)) ? holdCircle + 1 : 0;
}

void ControlsView::draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style, brls::FrameContext* ctx)
{
    if (capturing && page == Page::Shortcuts)
    {
        SceCtrlData pad {};
        sceCtrlPeekBufferPositive(0, &pad, 1);
        std::uint32_t buttons = pad.buttons;
        if (buttons & SCE_CTRL_LTRIGGER)
            buttons |= SCE_CTRL_L1;
        if (buttons & SCE_CTRL_RTRIGGER)
            buttons |= SCE_CTRL_R1;
        std::uint32_t known = 0;
        for (const auto& button : PHYSICAL)
            known |= button.mask;
        buttons &= known;
        if (!released)
            released = buttons == 0;
        else
            record(buttons);
        if (++waited > 360) // About six seconds with nothing: leave it as it was
            capturing = false;
    }
    else if (capturing)
    {
        const unsigned bits = held();
        if (!released)
            released = bits == 0;
        else if (bits)
        {
            for (int i = 0; i < 10; ++i)
            {
                if (bits & (1u << i))
                {
                    selected = i;
                    first    = std::max(selected - VISIBLE + 1, std::min(first, selected));
                    break;
                }
            }
            released  = false;
            capturing = false;
        }
    }

    nvgSave(vg);
    nvgTranslate(vg, x, y);
    nvgBeginPath(vg);
    nvgRect(vg, 0, 0, width, height);
    nvgFillColor(vg, volantis::NIGHT);
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgRect(vg, 0, 0, width, height);
    nvgFillPaint(vg, nvgImagePattern(vg, 0, 0, width, height, 0, volantis::picture(vg, "leon.jpg"), 0.45f));
    nvgFill(vg);
    if (page == Page::Menu)
        drawMenu(vg);
    else if (page == Page::Test)
        drawTest(vg);
    else
        drawRows(vg);
    nvgRestore(vg);

    // About one second with the button down leaves the test.
    if (page == Page::Test && holdCircle > 50)
    {
        holdCircle = 0;
        page       = Page::Menu;
        selected   = 5;
    }
}
