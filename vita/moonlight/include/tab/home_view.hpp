/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#pragma once

#include <atomic>
#include <borealis.hpp>
#include <chrono>
#include <memory>
#include <vector>

#include "model/HostStorage.hpp"
#include "network/HostResolver.hpp"
#include "update/Updater.hpp"
#include "view/volantis_style.hpp"

// First screen: the PC, where it is right now and a big button to play.
class HomeView : public brls::Box
{
  public:
    HomeView();
    ~HomeView() override;

    static brls::View* create();
    static void openSettings();
    static void openAddHost();
    static void openAbout();

    void draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style, brls::FrameContext* ctx) override;
    void willAppear(bool resetState) override;

  private:
    void buildHostCard(brls::Box* card);
    void buildWelcomeCard(brls::Box* card);
    void selectHost(int step);
    void showHost();
    void showStatus(const network::HostStatus& status);
    void requestStatus();
    void play();
    void wake();
    void toggleControls();
    void checkForUpdate();
    void offerUpdate();
    void installUpdate();

    struct WorkerState
    {
        std::atomic<bool> alive { true };
        std::atomic<bool> busy { false };
        std::atomic<bool> checkingUpdate { false };
    };

    std::vector<HostInfo> hosts;
    std::size_t current = 0;
    bool statusKnown    = false;
    bool waking         = false;
    std::chrono::steady_clock::time_point nextCheck {};
    std::chrono::steady_clock::time_point wakeDeadline {};
    std::shared_ptr<WorkerState> worker = std::make_shared<WorkerState>();

    volantis::TitleLabel* hostName    = nullptr;
    brls::Label* statusLabel         = nullptr;
    brls::Label* hintLabel           = nullptr;
    brls::Label* counter             = nullptr;
    brls::Rectangle* statusDot       = nullptr;
    volantis::ActionButton* wakeButton = nullptr;
    volantis::TileButton* controls    = nullptr;
    volantis::TileButton* about       = nullptr;
    volantis::ActionButton* updateButton = nullptr;
    std::chrono::steady_clock::time_point nextUpdateCheck {};
};
