#pragma once

#include <psp2/ctrl.h>
#include <stdbool.h>
#include <stdint.h>

#include <functional>

#include "ConfigManager.hpp"
#include "controller/FrontTouchInput.hpp"
#include "controller/GamepadState.hpp"
#include "controller/PadExtras.hpp"
#include "controller/RearTouchInput.hpp"
#include "controller/SteamMenu.hpp"
#include "controller/TouchInput.hpp"
#include "controller/keyboard/IKeyboard.hpp"
#include "debug.hpp"

class GyroManager;

struct VitaMouseState
{
    uint16_t buttonFlags;
    unsigned char leftTrigger;
    unsigned char rightTrigger;
    short leftStickX;
    short leftStickY;
    short rightStickX;
    short rightStickY;
};

class ControllerInputManager
{
  public:
    ControllerInputManager();
    ~ControllerInputManager();

    void handleInput();
    void dropInput();
    // Presses, on the next polls, the gamepad buttons that open a Steam menu.
    void openSteamMenu(SteamMenu menu);
    void setInputEnabled(bool enabled);
    // The console as mouse and keyboard of the PC, instead of as a gamepad.
    void setPcMode(bool enabled);
    bool isPcMode() const { return pcMode; }
    void setTouchscreenMode(int mode);
    bool setTouchscreenModeWithValidation(int newMode);
    bool setTouchscreenModeRuntime(int newMode);
    void sendGamepadState(const GamepadState& state);
    void setPauseCallback(const std::function<void()>& cb);
    void setKeyboardShortcutCallback(const std::function<void()>& cb);
    void setFrontTouchShortcutCallback(const std::function<void()>& cb);

    void applyRearTouchSettings(const RearTouchSettings& settings);
    void setRearTouchEnabled(bool enabled);

    void applyFrontTouchSettings(const VideoSettings& settings);
    void setFrontTouchEnabled(bool enabled);
    bool toggleFrontTouchEnabled();

    void setSwapShoulderButtons(bool enabled);
    bool getSwapShoulderButtons() const { return swapShoulderButtons; }

    void setGamepadType(GamepadType type);
    // Mode of the buttons (classic, action or made to measure) as saved in the settings.
    void applyButtonSettings(const VideoSettings& settings);

    void setActiveKeyboard(IKeyboard* kb);
    IKeyboard* getActiveKeyboard() const { return activeKeyboard; }

    GyroManager* getGyroManager() const { return gyroManager; }

    void lockPSButton();
    void unlockPSButton();
    void setStreamingActive(bool active);
    void setPSButtonCapture(bool enabled);

  private:
    bool inputEnabled;
    bool captureHeldButtons   = false;
    uint32_t heldFromMenu     = 0;
    SteamMenu steamMenu       = SteamMenu::None;
    uint64_t steamMenuStartUs = 0;
    bool streamingActive = false;
    bool pcMode          = false;
    bool menuWithStart   = true; // The menu opens with SELECT + START
    pc::Pad pcPad;
    pc::MenuCombo menuCombo;

    void readMenuCombo();
    int touchModeInUse() const;
    bool inputDropped;
    bool touchSuppressed          = false;
    uint64_t touchSuppressUntilUs = 0;
    bool lastKeyboardOpen         = false;
    bool lastKeyboardStreamTouch  = false;

    GamepadState lastGamepadState;
    VitaMouseState lastMouseState;
    SceCtrlData lastCtrlData;

    int touchscreenMode;

    TouchInputManager* touchManager;
    RearTouchInputManager* rearTouchManager;
    FrontTouchInputManager* frontTouchManager;

    std::function<void()> pauseCallback;

    IKeyboard* activeKeyboard   = nullptr;
    bool activeKeyboardSeenOpen = false;

    GamepadType currentGamepadType = GAMEPAD_TYPE_XBOX;

    bool swapShoulderButtons = false;
    bool customButtons       = false;
    std::array<std::uint32_t, 10> buttonMap {};
    bool sprintDoubleTap = true;
    pad::Sprint sprint;
    pad::Combos combos;
    std::array<std::uint32_t, 4> comboActions {};

    struct ButtonMapping
    {
        uint32_t btnDpadUp;
        uint32_t btnDpadDown;
        uint32_t btnDpadLeft;
        uint32_t btnDpadRight;
        uint32_t btnSouth;
        uint32_t btnEast;
        uint32_t btnNorth;
        uint32_t btnWest;
        uint32_t btnSelect;
        uint32_t btnStart;
        uint32_t btnL1;
        uint32_t btnR1;
        uint32_t btnL2;
        uint32_t btnR2;
        uint32_t btnL3;
        uint32_t btnR3;
        uint32_t absLX;
        uint32_t absLY;
        uint32_t absRX;
        uint32_t absRY;
    };

    ButtonMapping mapping;
    bool isPstvModel;
    GyroManager* gyroManager = nullptr;

    bool psButtonLocked            = false;
    uint64_t psButtonPressedTimeUs = 0;
    bool psButtonSpecialActive     = false;
    bool capturePSButton           = true;

    void initMapping();
    GamepadState buildGamepadState(const SceCtrlData& ctrlData) const;
    bool isPressed(uint32_t binding, const SceCtrlData& pad) const;
    unsigned char readTrigger(uint32_t binding, const SceCtrlData& pad) const;
    short readAxis(uint32_t binding, const SceCtrlData& pad) const;
    short applyDeadzone(short value) const;
};

extern ControllerInputManager* g_controllerInput;
