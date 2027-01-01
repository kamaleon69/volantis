#pragma once

#include <psp2/touch.h>
#include <stdint.h>

#include "controller/PcControls.hpp"
#include "controller/touchscreen_modes.hpp"

class TouchInputManager
{
  public:
    TouchInputManager();
    ~TouchInputManager();

    void handleTouch(int touchscreenMode, int activeHeight = 544);
    void dropTouch(int touchscreenMode);
    // While driving Windows, the gestures with three and four fingers and the zoom also work.
    void setPcMode(bool enabled) { pcMode = enabled; }
    bool isTouched() const { return touchData.reportNum > 0; }
    bool isModeSupportedByGamepad(int touchscreenMode, int gamepadType);
    bool setTouchMode(int newMode, int gamepadType);

    void setTrackpadSettings(int pointerSpeed, int deadZone, bool tapToClick,
        bool twoFingerRightClick, bool twoFingerScroll,
        bool invertScroll, bool multiTouch, int edgeZone);

    int getPointerSpeed() const;
    int getDeadZone() const;
    bool isTapToClickEnabled() const;
    bool isTwoFingerRightClickEnabled() const;
    bool isTwoFingerScrollEnabled() const;
    bool isInvertScrollEnabled() const;
    bool isMultiTouchEnabled() const;
    int getEdgeZone() const;

  private:
    SceTouchData touchData;
    SceTouchData lastTouchData;
    int currentMode;
    int activeHeight = 544;

    int trackpadPointerSpeed         = 100; // 0-200
    int trackpadDeadZone             = 50; // 0-200px
    bool trackpadTapToClick          = true;
    bool trackpadTwoFingerRightClick = true;
    bool trackpadTwoFingerScroll     = true;
    bool trackpadInvertScroll        = true ;
    bool trackpadMultiTouch          = true;
    int trackpadEdgeZone             = 15; // 0-50%

    pc::Touchpad touchpad;
    bool pcMode = false;

    struct
    {
        uint8_t prevFingerActive[10];
        int prevX[10], prevY[10];
    } ds4State;

    struct
    {
        int frontState;
        short fingerCount;
        uint32_t twoFingerStartTime;
        int twoFingerStartY;
        int twoFingerLastY;
        bool twoFingerScroll;
        bool rightClickSent;
    } absoluteState;

    struct
    {
        uint8_t prevFingerActive[10];
    } tabletState;

    bool handleTrackpad();
    void handleDS4Touch();
    void handleMouseAbsolute(); // Mode 3: Absolute mouse
    void handleTabletTouch();

    void resetTrackpadState();
    void resetDS4State();
    void resetAbsoluteState();
    void resetTabletState();
};

// Where the touchpad and the buttons send what they do on the PC.
pc::Output& pcOutput();

extern TouchInputManager* g_touchInput;
