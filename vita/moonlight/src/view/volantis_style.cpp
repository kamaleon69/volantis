/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#include "view/volantis_style.hpp"

#include <map>

namespace volantis
{

namespace
{
    constexpr const char* TITLE_FONT = "volantis-titulos";
}

void applyTheme()
{
    brls::Theme theme = brls::Theme::getDarkTheme();
    auto set          = [&theme](const char* name, NVGcolor color)
    { theme.addColor(name, color); };

    const NVGcolor muted  = nvgRGB(0xb5, 0x97, 0x86);
    const NVGcolor faint  = nvgRGB(0x7a, 0x63, 0x5a);
    const NVGcolor panel  = nvgRGB(0x2a, 0x0e, 0x0e);
    const NVGcolor blood  = nvgRGB(0x7e, 0x1f, 0x18);

    set("brls/clear", NIGHT);
    set("brls/background", nvgRGB(0x17, 0x08, 0x09));
    set("brls/text", CREAM);
    set("brls/text_disabled", faint);
    set("brls/backdrop", nvgRGBA(0x08, 0x02, 0x03, 210));
    set("brls/click_pulse", nvgRGBA(0xf0, 0x66, 0x2f, 46));
    set("brls/accent", EMBER);
    set("brls/highlight/background", panel);
    set("brls/highlight/color1", EMBER);
    set("brls/highlight/color2", nvgRGB(0xff, 0xc4, 0x93));
    set("brls/applet_frame/separator", nvgRGBA(0xf7, 0xe9, 0xd7, 70));
    set("brls/sidebar/background", nvgRGB(0x11, 0x05, 0x06));
    set("brls/sidebar/active_item", EMBER);
    set("brls/sidebar/separator", nvgRGBA(0xf7, 0xe9, 0xd7, 44));
    set("brls/header/border", nvgRGBA(0xf7, 0xe9, 0xd7, 50));
    set("brls/header/rectangle", EMBER);
    set("brls/header/subtitle", muted);
    set("brls/button/primary_enabled_background", blood);
    set("brls/button/primary_disabled_background", nvgRGB(0x3a, 0x22, 0x20));
    set("brls/button/primary_enabled_text", CREAM);
    set("brls/button/primary_disabled_text", faint);
    set("brls/button/default_enabled_background", panel);
    set("brls/button/default_disabled_background", nvgRGB(0x1e, 0x0c, 0x0c));
    set("brls/button/default_enabled_text", CREAM);
    set("brls/button/default_disabled_text", faint);
    set("brls/button/highlight_enabled_text", nvgRGB(0xff, 0x93, 0x5c));
    set("brls/button/highlight_disabled_text", faint);
    set("brls/button/enabled_border_color", nvgRGB(0x9c, 0x45, 0x30));
    set("brls/button/disabled_border_color", nvgRGB(0x3a, 0x22, 0x20));
    set("brls/list/listItem_value_color", nvgRGB(0xff, 0x93, 0x5c));
    set("brls/slider/pointer_color", CREAM);
    set("brls/slider/pointer_border_color", EMBER);
    set("brls/slider/line_filled", EMBER);
    set("brls/slider/line_empty", nvgRGB(0x4a, 0x24, 0x20));
    set("brls/spinner/bar_color", nvgRGBA(0xf0, 0x66, 0x2f, 90));

    if (!brls::Application::loadFontFromFile(TITLE_FONT, BRLS_ASSET("font/volantis-titulos.ttf")))
        brls::Logger::warning("Title font could not be loaded; using the default one");

    // The text typeface takes the place of the system one, which stays behind it for the other signs.
    const int system = brls::Application::getFont(brls::FONT_REGULAR);
    if (brls::Application::loadFontFromFile(brls::FONT_REGULAR, BRLS_ASSET("font/volantis-texto.ttf")))
    {
        NVGcontext* vg = brls::Application::getNVGContext();
        const int text = brls::Application::getFont(brls::FONT_REGULAR);
        for (int fallback : { system, brls::Application::getFont(brls::FONT_SWITCH_ICONS),
                 brls::Application::getFont(brls::FONT_MATERIAL_ICONS), brls::Application::getFont(brls::FONT_EMOJI) })
        {
            if (fallback != brls::FONT_INVALID)
                nvgAddFallbackFontId(vg, text, fallback);
        }
        if (system != brls::FONT_INVALID)
            nvgAddFallbackFontId(vg, brls::Application::getFont(TITLE_FONT), system);
    }
}

int titleFont()
{
    const int font = brls::Application::getFont(TITLE_FONT);
    return font == brls::FONT_INVALID ? brls::Application::getDefaultFont() : font;
}

int picture(NVGcontext* vg, const std::string& name)
{
    static std::map<std::string, int> loaded;
    auto found = loaded.find(name);
    if (found != loaded.end())
        return found->second;
    const std::string path = std::string(BRLS_ASSET("img/volantis/")) + name;
    return loaded[name] = nvgCreateImage(vg, path.c_str(), 0);
}

TitleLabel::TitleLabel(const std::string& text, float size)
{
    this->font = titleFont();
    this->setFontSize(size);
    this->setSingleLine(true);
    this->setText(text);
}

}
