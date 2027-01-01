/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#include "view/volantis_style.hpp"

namespace volantis
{

namespace
{
    constexpr const char* TITLE_FONT = "volantis-titulos";

    const NVGcolor GOLD       = nvgRGB(0xf1, 0xcd, 0x7a);
    const NVGcolor GOLD_DARK  = nvgRGB(0xb8, 0x90, 0x3f);
    const NVGcolor CREAM      = nvgRGB(0xf7, 0xef, 0xdc);
    const NVGcolor MUTED      = nvgRGB(0xa9, 0xc8, 0xb7);
    const NVGcolor INK        = nvgRGB(0x2a, 0x1d, 0x04);
    const NVGcolor TABLE      = nvgRGB(0x08, 0x2c, 0x1f);
    const NVGcolor TABLE_DEEP = nvgRGB(0x04, 0x1a, 0x12);

    brls::Label* makeLabel(const std::string& text, float size, NVGcolor color)
    {
        auto* label = new brls::Label();
        label->setText(text);
        label->setFontSize(size);
        label->setTextColor(color);
        label->setSingleLine(true);
        return label;
    }

    void makeFocusable(brls::Box* box, std::function<void()> action)
    {
        box->setFocusable(true);
        box->setHideHighlightBackground(true);
        box->registerClickAction([action](brls::View*)
            {
            action();
            return true; });
        box->addGestureRecognizer(new brls::TapGestureRecognizer(box));
    }
}

void applyTheme()
{
    brls::Theme theme = brls::Theme::getDarkTheme();
    auto set          = [&theme](const char* name, NVGcolor color)
    { theme.addColor(name, color); };

    set("brls/clear", TABLE_DEEP);
    set("brls/background", TABLE);
    set("brls/text", CREAM);
    set("brls/text_disabled", nvgRGB(0x6f, 0x8f, 0x80));
    set("brls/backdrop", nvgRGBA(0x02, 0x0e, 0x0a, 200));
    set("brls/click_pulse", nvgRGBA(0xf1, 0xcd, 0x7a, 46));
    set("brls/accent", GOLD);
    set("brls/highlight/background", nvgRGB(0x0f, 0x45, 0x30));
    set("brls/highlight/color1", GOLD_DARK);
    set("brls/highlight/color2", nvgRGB(0xff, 0xf0, 0xc2));
    set("brls/applet_frame/separator", nvgRGBA(0xf1, 0xcd, 0x7a, 110));
    set("brls/sidebar/background", nvgRGB(0x06, 0x24, 0x1a));
    set("brls/sidebar/active_item", GOLD);
    set("brls/sidebar/separator", nvgRGBA(0xf1, 0xcd, 0x7a, 60));
    set("brls/header/border", nvgRGBA(0xf1, 0xcd, 0x7a, 70));
    set("brls/header/rectangle", GOLD);
    set("brls/header/subtitle", MUTED);
    set("brls/button/primary_enabled_background", nvgRGB(0xee, 0xc6, 0x66));
    set("brls/button/primary_disabled_background", nvgRGB(0x4f, 0x5b, 0x45));
    set("brls/button/primary_enabled_text", INK);
    set("brls/button/primary_disabled_text", nvgRGB(0x98, 0xa3, 0x8c));
    set("brls/button/default_enabled_background", nvgRGB(0x12, 0x4d, 0x36));
    set("brls/button/default_disabled_background", nvgRGB(0x0d, 0x35, 0x26));
    set("brls/button/default_enabled_text", CREAM);
    set("brls/button/default_disabled_text", nvgRGB(0x6f, 0x8f, 0x80));
    set("brls/button/highlight_enabled_text", GOLD);
    set("brls/button/highlight_disabled_text", GOLD_DARK);
    set("brls/button/enabled_border_color", GOLD_DARK);
    set("brls/button/disabled_border_color", nvgRGB(0x4f, 0x5b, 0x45));
    set("brls/list/listItem_value_color", GOLD);
    set("brls/slider/pointer_color", GOLD);
    set("brls/slider/pointer_border_color", nvgRGB(0xff, 0xf0, 0xc2));
    set("brls/slider/line_filled", GOLD);
    set("brls/slider/line_empty", nvgRGB(0x2c, 0x5a, 0x46));
    set("brls/spinner/bar_color", nvgRGBA(0xf1, 0xcd, 0x7a, 90));

    if (!brls::Application::loadFontFromFile(TITLE_FONT, BRLS_ASSET("font/volantis-titulos.ttf")))
        brls::Logger::warning("Title font could not be loaded; using the default one");
}

int titleFont()
{
    const int font = brls::Application::getFont(TITLE_FONT);
    return font == brls::FONT_INVALID ? brls::Application::getDefaultFont() : font;
}

void paintTable(NVGcontext* vg, float x, float y, float width, float height)
{
    nvgBeginPath(vg);
    nvgRect(vg, x, y, width, height);
    nvgFillColor(vg, TABLE_DEEP);
    nvgFill(vg);

    const NVGpaint light = nvgRadialGradient(vg, x + width * 0.5f, y + height * 0.28f, 40.0f, width * 0.62f,
        nvgRGB(0x17, 0x5e, 0x41), TABLE_DEEP);
    nvgBeginPath(vg);
    nvgRect(vg, x, y, width, height);
    nvgFillPaint(vg, light);
    nvgFill(vg);
}

void paintPanel(NVGcontext* vg, float x, float y, float width, float height, float radius)
{
    const NVGpaint fill = nvgLinearGradient(vg, x, y, x, y + height,
        nvgRGBA(0x0c, 0x40, 0x2c, 235), nvgRGBA(0x05, 0x20, 0x16, 245));
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, width, height, radius);
    nvgFillPaint(vg, fill);
    nvgFill(vg);

    nvgBeginPath(vg);
    nvgRoundedRect(vg, x + 1.0f, y + 1.0f, width - 2.0f, height - 2.0f, radius - 1.0f);
    nvgStrokeWidth(vg, 2.0f);
    nvgStrokeColor(vg, nvgRGBA(0xf1, 0xcd, 0x7a, 120));
    nvgStroke(vg);

    nvgBeginPath(vg);
    nvgRoundedRect(vg, x + 8.0f, y + 8.0f, width - 16.0f, height - 16.0f, radius - 6.0f);
    nvgStrokeWidth(vg, 1.0f);
    nvgStrokeColor(vg, nvgRGBA(0xf1, 0xcd, 0x7a, 46));
    nvgStroke(vg);
}

TitleLabel::TitleLabel(const std::string& text, float size)
{
    this->font = titleFont();
    this->setFontSize(size);
    this->setSingleLine(true);
    this->setText(text);
}

ActionButton::ActionButton(const std::string& icon, const std::string& text, ButtonLook look, std::function<void()> action)
    : brls::Box(brls::Axis::ROW)
    , look(look)
{
    const bool gold      = look == ButtonLook::Gold;
    const NVGcolor color = gold ? INK : CREAM;
    this->setHeight(72);
    this->setPadding(0, gold ? 34 : 24, 0, gold ? 28 : 20);
    this->setCornerRadius(18);
    this->setAlignItems(brls::AlignItems::CENTER);
    this->setJustifyContent(brls::JustifyContent::CENTER);

    auto* iconLabel = makeLabel(icon, gold ? 38 : 28, gold ? INK : GOLD);
    iconLabel->setMarginRight(gold ? 10 : 8);
    iconLabel->setMarginTop(gold ? 10 : 6); // The icon font sits higher than the text
    this->addView(iconLabel);
    label = makeLabel(text, gold ? 32 : 24, color);
    this->addView(label);
    makeFocusable(this, std::move(action));
}

void ActionButton::setText(const std::string& text)
{
    label->setText(text);
}

void ActionButton::draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style, brls::FrameContext* ctx)
{
    const bool gold      = look == ButtonLook::Gold;
    const NVGpaint paint = gold
        ? nvgLinearGradient(vg, x, y, x, y + height, a(nvgRGB(0xff, 0xe7, 0xa8)), a(nvgRGB(0xcf, 0xa0, 0x40)))
        : nvgLinearGradient(vg, x, y, x, y + height, a(nvgRGB(0x17, 0x5a, 0x40)), a(nvgRGB(0x0b, 0x3a, 0x29)));
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, width, height, 18.0f);
    nvgFillPaint(vg, paint);
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x + 0.75f, y + 0.75f, width - 1.5f, height - 1.5f, 17.5f);
    nvgStrokeWidth(vg, 1.5f);
    nvgStrokeColor(vg, a(gold ? nvgRGBA(0xff, 0xf6, 0xda, 220) : nvgRGBA(0xf1, 0xcd, 0x7a, 90)));
    nvgStroke(vg);
    brls::Box::draw(vg, x, y, width, height, style, ctx);
}

TileButton::TileButton(const std::string& icon, const std::string& title, const std::string& captionText, std::function<void()> action)
    : brls::Box(brls::Axis::ROW)
{
    this->setHeight(96);
    this->setWidth(1.0f); // Same starting size, so every tile grows to the same width
    this->setGrow(1.0f);
    this->setPadding(0, 16, 0, 20);
    this->setCornerRadius(18);
    this->setAlignItems(brls::AlignItems::CENTER);

    auto* iconLabel = makeLabel(icon, 36, GOLD);
    iconLabel->setMarginRight(14);
    this->addView(iconLabel);

    auto* texts = new brls::Box(brls::Axis::COLUMN);
    texts->setGrow(1.0f);
    texts->setShrink(1.0f);
    texts->addView(makeLabel(title, 24, CREAM));
    caption = makeLabel(captionText, 19, MUTED);
    caption->setMarginTop(4);
    texts->addView(caption);
    this->addView(texts);
    makeFocusable(this, std::move(action));
}

void TileButton::setCaption(const std::string& text)
{
    caption->setText(text);
}

void TileButton::draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style, brls::FrameContext* ctx)
{
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, width, height, 18.0f);
    nvgFillColor(vg, a(nvgRGBA(0x06, 0x24, 0x1a, 220)));
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x + 0.75f, y + 0.75f, width - 1.5f, height - 1.5f, 17.5f);
    nvgStrokeWidth(vg, 1.5f);
    nvgStrokeColor(vg, a(nvgRGBA(0xf1, 0xcd, 0x7a, 70)));
    nvgStroke(vg);
    brls::Box::draw(vg, x, y, width, height, style, ctx);
}

}
