/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#pragma once

#include <borealis.hpp>
#include <functional>
#include <string>

// Look of the app: card table green, old gold and cream.
namespace volantis
{

void applyTheme();
int titleFont();
void paintTable(NVGcontext* vg, float x, float y, float width, float height);
void paintPanel(NVGcontext* vg, float x, float y, float width, float height, float radius);

// Label set in the title typeface.
class TitleLabel : public brls::Label
{
  public:
    TitleLabel(const std::string& text, float size);
};

enum class ButtonLook
{
    Gold,
    Quiet,
};

class ActionButton : public brls::Box
{
  public:
    ActionButton(const std::string& icon, const std::string& text, ButtonLook look, std::function<void()> action);
    void setText(const std::string& text);
    void draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style, brls::FrameContext* ctx) override;

  private:
    brls::Label* label;
    ButtonLook look;
};

// Wide button with a caption below the title, used at the bottom of the home screen.
class TileButton : public brls::Box
{
  public:
    TileButton(const std::string& icon, const std::string& title, const std::string& caption, std::function<void()> action);
    void setCaption(const std::string& caption);
    void draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style, brls::FrameContext* ctx) override;

  private:
    brls::Label* caption;
};

}
