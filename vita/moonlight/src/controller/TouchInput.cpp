#include "controller/TouchInput.hpp"

#include <psp2/kernel/threadmgr.h>
#include <psp2/touch.h>

#include <cmath>
#include <cstring>

#include "ConfigManager.hpp"
#include "Limelight.h"
#include "controller/input_types.hpp"
#include "controller/shortcuts.hpp"
#include "debug.hpp"

TouchInputManager* g_touchInput = nullptr;

#define WIDTH 960
#define HEIGHT 544
#define SCROLL_THRESHOLD 12

TouchInputManager::TouchInputManager()
    : currentMode(TOUCHSCREEN_MODE_OFF)
{
    memset(&touchData, 0, sizeof(SceTouchData));
    memset(&lastTouchData, 0, sizeof(SceTouchData));
    memset(&ds4State, 0, sizeof(ds4State));
    memset(&absoluteState, 0, sizeof(absoluteState));
    memset(&tabletState, 0, sizeof(tabletState));

    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START);

    ConfigManager config;
    config.load();
    VideoSettings settings      = config.getVideoSettings();
    trackpadPointerSpeed        = settings.trackpad_pointer_speed;
    trackpadDeadZone            = settings.trackpad_dead_zone;
    trackpadTapToClick          = true;
    trackpadTwoFingerRightClick = settings.trackpad_two_finger_right_click;
    trackpadTwoFingerScroll     = settings.trackpad_two_finger_scroll;
    trackpadInvertScroll        = settings.trackpad_invert_scroll;
    trackpadMultiTouch          = settings.trackpad_multi_touch;
    trackpadEdgeZone            = settings.trackpad_edge_zone;

    vita_log::info("[TouchInput] Initialized with mode OFF");
}

TouchInputManager::~TouchInputManager()
{
}

bool TouchInputManager::isModeSupportedByGamepad(int touchscreenMode, int gamepadType)
{
    if (touchscreenMode == TOUCHSCREEN_MODE_DS4_TOUCHPAD)
    {
        return gamepadType == GAMEPAD_TYPE_PS4;
    }
    return true;
}

bool TouchInputManager::setTouchMode(int newMode, int gamepadType)
{
    if (!isModeSupportedByGamepad(newMode, gamepadType))
    {
        vita_log::warning("[TouchInput][WARN] Modo %d no soportado con gamepad tipo %d", newMode, gamepadType);
        if (newMode == TOUCHSCREEN_MODE_DS4_TOUCHPAD)
        {
            vita_log::info("[TouchInput] DS4 Touchpad solo compatible con PlayStation");
        }
        return false;
    }

    if (currentMode != newMode)
    {
        dropTouch(currentMode);
        currentMode = newMode;
        vita_log::info("[TouchInput] Modo cambiado a %d", newMode);
    }
    return true;
}

void TouchInputManager::handleTouch(int touchscreenMode, int activeHeight)
{
    if (touchscreenMode == TOUCHSCREEN_MODE_OFF)
    {
        return;
    }

    this->activeHeight = std::max(1, std::min(HEIGHT, activeHeight));
    sceTouchPeek(SCE_TOUCH_PORT_FRONT, &touchData, 1);

    const int maxTouchY = this->activeHeight * 2;
    int filteredCount   = 0;
    for (int i = 0; i < touchData.reportNum; ++i)
    {
        if (touchData.report[i].y < maxTouchY)
        {
            touchData.report[filteredCount++] = touchData.report[i];
        }
    }
    touchData.reportNum = filteredCount;

    switch (touchscreenMode)
    {
        case TOUCHSCREEN_MODE_TRACKPAD:
            handleTrackpad();
            break;
        case TOUCHSCREEN_MODE_DS4_TOUCHPAD:
            handleDS4Touch();
            break;
        case TOUCHSCREEN_MODE_MOUSE_ABSOLUTE:
            handleMouseAbsolute();
            break;
        case TOUCHSCREEN_MODE_TABLET:
            handleTabletTouch();
            break;
        default:
            break;
    }

    lastTouchData = touchData;
}

namespace
{

// Sends to the PC what the touchpad and the buttons decide.
class PcOutput final : public pc::Output
{
  public:
    void move(int dx, int dy) override { LiSendMouseMoveEvent(static_cast<short>(dx), static_cast<short>(dy)); }
    void button(int which, bool down) override
    {
        LiSendMouseButtonEvent(down ? BUTTON_ACTION_PRESS : BUTTON_ACTION_RELEASE, which);
    }
    void scroll(int up, int right) override
    {
        if (up)
            LiSendHighResScrollEvent(static_cast<short>(up));
        if (right)
            LiSendHighResHScrollEvent(static_cast<short>(right));
    }
    void key(int vk, bool down) override { LiSendKeyboardEvent(static_cast<short>(vk), down ? KEY_ACTION_DOWN : KEY_ACTION_UP, 0); }
    void openKeyboard() override { trigger_virtual_shortcut(controller::INPUT_SPECIAL_KEY_KEYBOARD); }
};

}

pc::Output& pcOutput()
{
    static PcOutput output;
    return output;
}

bool TouchInputManager::handleTrackpad()
{
    // Settings are cached by setTrackpadSettings() to avoid disk access per frame.
    pc::TouchpadSettings settings;
    settings.speed         = static_cast<float>(trackpadPointerSpeed) / 100.0f;
    settings.deadZone      = static_cast<float>(trackpadDeadZone);
    settings.rightClick    = trackpadTwoFingerRightClick;
    settings.scroll        = trackpadTwoFingerScroll;
    settings.naturalScroll = trackpadInvertScroll;
    // Showing the desktop or changing window would be a nasty surprise in the middle of a game.
    settings.gestures = trackpadMultiTouch && pcMode;

    pc::Finger fingers[SCE_TOUCH_MAX_REPORT];
    for (unsigned i = 0; i < touchData.reportNum; ++i)
    {
        const SceTouchReport& report = touchData.report[i];
        fingers[i]                   = { report.id, static_cast<float>(report.x), static_cast<float>(report.y) };
    }
    touchpad.update(fingers, static_cast<int>(touchData.reportNum), sceKernelGetSystemTimeWide() / 1000, settings, pcOutput());
    return touchData.reportNum > 0;
}

void TouchInputManager::resetTrackpadState()
{
    touchpad.reset(pcOutput());
}

void TouchInputManager::handleDS4Touch()
{
    for (int j = 0; j < lastTouchData.reportNum; j++)
    {
        SceTouchReport lastReport = lastTouchData.report[j];
        bool stillPressed         = false;
        for (int i = 0; i < touchData.reportNum; i++)
        {
            if (touchData.report[i].id == lastReport.id)
            {
                stillPressed = true;
                break;
            }
        }
        if (!stillPressed)
        {
            LiSendControllerTouchEvent(0, LI_TOUCH_EVENT_UP, lastReport.id, 0.0f, 0.0f, 0.0f);
            vita_log::info("[DS4_TOUCHPAD] UP finger=%d", lastReport.id);
        }
    }

    for (int i = 0; i < touchData.reportNum; i++)
    {
        SceTouchReport report = touchData.report[i];
        uint8_t eventType     = LI_TOUCH_EVENT_MOVE;

        bool wasPressed = false;
        for (int j = 0; j < lastTouchData.reportNum; j++)
        {
            if (lastTouchData.report[j].id == report.id)
            {
                wasPressed = true;
                break;
            }
        }
        if (!wasPressed)
        {
            eventType = LI_TOUCH_EVENT_DOWN;
            vita_log::info("[DS4_TOUCHPAD] DOWN finger=%d", report.id);
        }

        float x = (float)report.x / 1920.0f;
        float y = (float)report.y / (float)(this->activeHeight * 2);
        LiSendControllerTouchEvent(0, eventType, report.id, x, y, 1.0f);
    }
}

void TouchInputManager::resetDS4State()
{
    memset(&ds4State, 0, sizeof(ds4State));
    for (int i = 0; i < 10; i++)
    {
        LiSendControllerTouchEvent(0, LI_TOUCH_EVENT_UP, i, 0.0f, 0.0f, 0.0f);
    }
}

void TouchInputManager::handleMouseAbsolute()
{
    if (touchData.reportNum == 0)
    {
        if (absoluteState.fingerCount > 0)
        {
            LiSendMouseButtonEvent(BUTTON_ACTION_RELEASE, BUTTON_LEFT);
            LiSendMouseButtonEvent(BUTTON_ACTION_RELEASE, BUTTON_RIGHT);
            absoluteState.fingerCount     = 0;
            absoluteState.twoFingerScroll = false;
        }
        return;
    }

    if (touchData.reportNum == 1)
    {
        SceTouchReport report = touchData.report[0];

        int screenX = (report.x * WIDTH) / 1920;
        int screenY = (report.y * HEIGHT) / (this->activeHeight * 2);
        LiSendMousePositionEvent(screenX, screenY, WIDTH, HEIGHT);

        if (absoluteState.fingerCount != 1)
        {
            LiSendMouseButtonEvent(BUTTON_ACTION_PRESS, BUTTON_LEFT);
            absoluteState.fingerCount     = 1;
            absoluteState.twoFingerScroll = false;
            absoluteState.rightClickSent  = false;
        }
    }
    else if (touchData.reportNum == 2)
    {
        int avgY     = (touchData.report[0].y + touchData.report[1].y) / 2;
        int lastAvgY = (lastTouchData.reportNum >= 2) ? (lastTouchData.report[0].y + lastTouchData.report[1].y) / 2 : avgY;

        int deltaY = avgY - lastAvgY;

        if (absoluteState.fingerCount != 2)
        {
            absoluteState.fingerCount     = 2;
            absoluteState.twoFingerStartY = avgY;
            absoluteState.twoFingerLastY  = avgY;
            absoluteState.twoFingerScroll = false;
            absoluteState.rightClickSent  = false;
            LiSendMouseButtonEvent(BUTTON_ACTION_RELEASE, BUTTON_LEFT);
        }
        else
        {
            if (abs(avgY - absoluteState.twoFingerStartY) > SCROLL_THRESHOLD)
            {
                absoluteState.twoFingerScroll = true;
            }

            if (absoluteState.twoFingerScroll && deltaY != 0)
            {
                LiSendScrollEvent(-deltaY / 2);
                absoluteState.twoFingerLastY = avgY;
            }
        }
    }
    else if (touchData.reportNum >= 3)
    {
        if (absoluteState.fingerCount < 3)
        {
            LiSendMouseButtonEvent(BUTTON_ACTION_PRESS, BUTTON_MIDDLE);
            absoluteState.fingerCount = 3;
        }
    }
}

void TouchInputManager::resetAbsoluteState()
{
    memset(&absoluteState, 0, sizeof(absoluteState));
    LiSendMouseButtonEvent(BUTTON_ACTION_RELEASE, BUTTON_LEFT);
    LiSendMouseButtonEvent(BUTTON_ACTION_RELEASE, BUTTON_RIGHT);
    LiSendMouseButtonEvent(BUTTON_ACTION_RELEASE, BUTTON_MIDDLE);
}

void TouchInputManager::handleTabletTouch()
{
    for (int j = 0; j < lastTouchData.reportNum; j++)
    {
        SceTouchReport lastReport = lastTouchData.report[j];
        bool stillPressed         = false;
        for (int i = 0; i < touchData.reportNum; i++)
        {
            if (touchData.report[i].id == lastReport.id)
            {
                stillPressed = true;
                break;
            }
        }
        if (!stillPressed)
        {
            float x = ((float)lastReport.x * WIDTH) / 1920.0f / WIDTH; // = lastReport.x / 1920.0f
            float y = (float)lastReport.y / (float)(this->activeHeight * 2);

            LiSendTouchEvent(LI_TOUCH_EVENT_UP, lastReport.id, x, y, 0.0f, 0.0f, 0.0f, LI_ROT_UNKNOWN);
            vita_log::info("[TABLET] UP finger=%d x=%.3f y=%.3f", lastReport.id, x, y);
        }
    }

    for (int i = 0; i < touchData.reportNum; i++)
    {
        SceTouchReport report = touchData.report[i];
        uint8_t eventType     = LI_TOUCH_EVENT_MOVE;

        bool wasPressed = false;
        for (int j = 0; j < lastTouchData.reportNum; j++)
        {
            if (lastTouchData.report[j].id == report.id)
            {
                wasPressed = true;
                break;
            }
        }
        if (!wasPressed)
        {
            eventType = LI_TOUCH_EVENT_DOWN;
            vita_log::info("[TABLET] DOWN finger=%d", report.id);
        }

        float x = (float)report.x / 1920.0f;
        float y = (float)report.y / (float)(this->activeHeight * 2);
        LiSendTouchEvent(eventType, report.id, x, y, 1.0f, 0.0f, 0.0f, LI_ROT_UNKNOWN);

        if (eventType == LI_TOUCH_EVENT_DOWN)
        {
            vita_log::info("[TABLET] DOWN finger=%d x=%.3f y=%.3f", report.id, x, y);
        }
    }
}

void TouchInputManager::resetTabletState()
{
    memset(&tabletState, 0, sizeof(tabletState));
    for (int i = 0; i < 10; i++)
    {
        LiSendTouchEvent(LI_TOUCH_EVENT_CANCEL, i, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, LI_ROT_UNKNOWN);
    }
}

void TouchInputManager::dropTouch(int touchscreenMode)
{
    switch (touchscreenMode)
    {
        case TOUCHSCREEN_MODE_TRACKPAD:
            resetTrackpadState();
            break;
        case TOUCHSCREEN_MODE_DS4_TOUCHPAD:
            resetDS4State();
            break;
        case TOUCHSCREEN_MODE_MOUSE_ABSOLUTE:
            resetAbsoluteState();
            break;
        case TOUCHSCREEN_MODE_TABLET:
            resetTabletState();
            break;
        default:
            break;
    }
    memset(&touchData, 0, sizeof(touchData));
    memset(&lastTouchData, 0, sizeof(lastTouchData));
}

void TouchInputManager::setTrackpadSettings(int pointerSpeed, int deadZone, bool tapToClick,
    bool twoFingerRightClick, bool twoFingerScroll,
    bool invertScroll, bool multiTouch, int edgeZone)
{
    if (pointerSpeed < 0)
        pointerSpeed = 0;
    if (pointerSpeed > 200)
        pointerSpeed = 200;
    trackpadPointerSpeed        = pointerSpeed;
    trackpadDeadZone            = deadZone;
    trackpadTapToClick          = true;
    trackpadTwoFingerRightClick = twoFingerRightClick;
    trackpadTwoFingerScroll     = twoFingerScroll;
    trackpadInvertScroll        = invertScroll;
    trackpadMultiTouch          = multiTouch;
    trackpadEdgeZone            = edgeZone;

    vita_log::debug("[TRACKPAD] Settings updated: speed=%d, deadzone=%d, scroll=%d",
        pointerSpeed, deadZone, twoFingerScroll);
}

int TouchInputManager::getPointerSpeed() const
{
    return trackpadPointerSpeed;
}

int TouchInputManager::getDeadZone() const
{
    return trackpadDeadZone;
}

bool TouchInputManager::isTapToClickEnabled() const
{
    return true;
}

bool TouchInputManager::isTwoFingerRightClickEnabled() const
{
    return trackpadTwoFingerRightClick;
}

bool TouchInputManager::isTwoFingerScrollEnabled() const
{
    return trackpadTwoFingerScroll;
}

bool TouchInputManager::isInvertScrollEnabled() const
{
    return trackpadInvertScroll;
}

bool TouchInputManager::isMultiTouchEnabled() const
{
    return trackpadMultiTouch;
}

int TouchInputManager::getEdgeZone() const
{
    return trackpadEdgeZone;
}
