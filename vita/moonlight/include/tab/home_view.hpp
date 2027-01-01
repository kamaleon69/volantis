/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#pragma once

#include <atomic>
#include <borealis.hpp>
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "model/HostStorage.hpp"
#include "network/HostResolver.hpp"
#include "update/Updater.hpp"
#include "view/volantis_style.hpp"

// First screen: one engraved arch for each thing to do, in ice while the PC sleeps and in fire when it answers.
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
    enum class Tile
    {
        Continue,
        Games,
        Steam,
        Desktop,
        Controls,
        Files,
        Wake,
        Power,
        Add,
        Host,
        Settings,
        About,
        Update,
    };

    struct Item
    {
        Tile kind;
        std::string title;
        std::string subtitle;
        std::string picture;
    };

    void buildItems();
    void move(int step);
    void activate();
    void tapped(float x, float y);
    void selectHost(int step);
    void showHost();
    void showStatus(const network::HostStatus& status);
    void requestStatus();
    void play(const std::string& app);
    void wake();
    void powerOn();
    void learnPlug(const HostInfo& host);
    std::string plugFile() const;
    std::chrono::steady_clock::time_point plugAsked {};
    void openHost();
    void checkForUpdate();
    void installUpdate();

    float tileLeft(std::size_t tile) const;
    void drawTile(NVGcontext* vg, std::size_t tile);
    void drawParticles(NVGcontext* vg, bool embers, float amount);
    void drawHints(NVGcontext* vg);

    struct WorkerState
    {
        std::atomic<bool> alive { true };
        std::atomic<bool> busy { false };
        std::atomic<bool> checkingUpdate { false };
    };

    enum class State
    {
        Searching,
        Asleep,
        Awake,
    };

    std::vector<HostInfo> hosts;
    std::size_t current = 0;
    State state         = State::Searching;
    std::string where;   // "Mi PC, en casa"
    std::string warning; // Line under the subtitle
    bool waking = false;
    std::chrono::steady_clock::time_point nextCheck {};
    std::chrono::steady_clock::time_point wakeDeadline {};
    std::chrono::steady_clock::time_point nextUpdateCheck {};
    std::chrono::steady_clock::time_point lastFrame {};
    std::shared_ptr<WorkerState> worker = std::make_shared<WorkerState>();

    std::vector<Item> items;
    std::size_t selected = 0;
    float shown          = 0.0f; // The selection as drawn, on its way to `selected`
    float fire           = 0.0f; // 0 is ice, 1 is fire
    float seconds        = 0.0f;
};
