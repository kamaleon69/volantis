/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#pragma once

#include <borealis.hpp>
#include <string>

// Look of the app, «Noche roja»: old engravings, night red when the PC is awake and ice when it sleeps.
namespace volantis
{

inline const NVGcolor CREAM = nvgRGB(0xf7, 0xe9, 0xd7);
inline const NVGcolor SAND  = nvgRGB(0xec, 0xd5, 0xbf);
inline const NVGcolor EMBER = nvgRGB(0xf0, 0x66, 0x2f);
inline const NVGcolor ICE   = nvgRGB(0xa8, 0xd4, 0xe6);
inline const NVGcolor NIGHT = nvgRGB(0x0e, 0x04, 0x06);

void applyTheme();
int titleFont();
// Picture from the resources, loaded once and kept.
int picture(NVGcontext* vg, const std::string& name);

// Label set in the title typeface.
class TitleLabel : public brls::Label
{
  public:
    TitleLabel(const std::string& text, float size);
};

}
