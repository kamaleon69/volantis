/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#pragma once

#include <borealis.hpp>
#include <string>

#include "ConfigManager.hpp"

// «Mandos»: the modes of the buttons, what each control sends, touch and gyroscope, and a button test.
class ControlsView : public brls::Box
{
  public:
    ControlsView();

    static void open();

    void draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style, brls::FrameContext* ctx) override;

  private:
    enum class Page
    {
        Menu,
        Custom,
        Touch,
        Shortcuts,
        Test,
    };

    void move(int step);
    void change(int step);
    void accept();
    void back();
    void square();
    void capture();
    void record(unsigned buttons);
    void tapped(float x, float y);
    void save();
    int rows() const;
    int mode() const;

    void drawMenu(NVGcontext* vg);
    void drawRows(NVGcontext* vg);
    void drawTest(NVGcontext* vg);
    // The outline of the console; `lit` marks controls, in the order of the table of `button_map`.
    void drawConsole(NVGcontext* vg, float x, float y, unsigned lit);

    VideoSettings settings;
    Page page    = Page::Menu;
    int selected = 0; // Row of the current page
    int first    = 0; // First row on screen
    // Waiting for a physical button, to jump to its row: first for all of them to be let go.
    bool capturing = false;
    bool released  = false;
    int holdCircle = 0;
    int waited     = 0; // Frames waiting for a shortcut to be pressed
};
