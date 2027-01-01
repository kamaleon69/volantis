/*
    Copyright 2025 AorsiniYT

    SPDX-License-Identifier: GPL-3.0-only
*/

#include "view/pccard.hpp"

#include <borealis/core/application.hpp>

// Helper function to measure text width
float measureTextWidth(int font, float fontSize, const std::string& text)
{
    NVGcontext* vg = brls::Application::getNVGContext();
    if (!vg)
    {
        // Safe Fallback: If no NVG context is available (can occur in stages
        // early initialization on Vita), we approximate the width with a simple rule.
        // This avoids crashes and returns a reasonable value for the truncation logic.
        float approxCharWidth = fontSize * 0.6f;
        return approxCharWidth * static_cast<float>(text.size());
    }
    nvgFontSize(vg, fontSize);
    nvgFontFaceId(vg, font);
    float bounds[4];
    nvgTextBounds(vg, 0, 0, text.c_str(), nullptr, bounds);
    return bounds[2] - bounds[0];
}

namespace
{

bool isCachedPicture(const std::string& path)
{
    return path.rfind("ux0:", 0) == 0 || path.rfind("/", 0) == 0 || path.rfind("cache/", 0) == 0;
}

}

PCCard::PCCard(const std::string& name, const std::string& imagePath, Shape shape)
    : brls::Button()
    , shape(shape)
{
    const bool poster = shape == Shape::Poster;
    const float width = poster ? 212.0f : 240.0f;
    this->setText("");
    this->setWidth(width);
    this->setHeight(poster ? 318.0f : 150.0f);
    this->setPadding(0);
    this->setCornerRadius(16);
    this->setBackgroundColor(nvgRGB(0x2a, 0x0e, 0x0e));
    this->setBorderColor(nvgRGBA(0xf7, 0xe9, 0xd7, 70));
    this->setBorderThickness(1.5f);

    box = new brls::Box(brls::Axis::COLUMN);
    box->setWidth(width);
    box->setJustifyContent(brls::JustifyContent::CENTER);
    box->setAlignItems(brls::AlignItems::CENTER);
    box->setFocusable(false);

    image = new brls::Image();
    image->setScalingType(brls::ImageScalingType::FIT);
    image->setCornerRadius(10);
    box->addView(image);

    label = new brls::Label();
    label->setFontSize(20);
    label->setWidth(width - 24.0f);
    label->setMarginTop(10);
    label->setSingleLine(true);
    label->setAutoAnimate(false);
    box->addView(label);

    this->setPCName(name);
    this->setPCImage(imagePath);

    this->clearViews();
    this->addView(box);
    this->setFocusable(true);
    this->registerClickAction([this](brls::View*)
        {
        if (clickCb) clickCb();
        return true; });
}

void PCCard::setPCName(const std::string& name)
{
    label->setText(name);
    const bool tooLong = measureTextWidth(label->getFont(), label->getFontSize(), name) > label->getWidth();
    label->setHorizontalAlign(tooLong ? brls::HorizontalAlign::LEFT : brls::HorizontalAlign::CENTER);
    label->setAnimated(tooLong);
}

void PCCard::setPCImage(const std::string& imagePath)
{
    const bool cached = isCachedPicture(imagePath);
    if (cached)
        image->setImageFromFile(imagePath);
    else
        image->setImageFromRes(imagePath);

    if (shape == Shape::Poster)
    {
        image->setWidth(188);
        image->setHeight(250);
    }
    else
    {
        image->setWidth(74);
        image->setHeight(74);
    }
}

void PCCard::setClickAction(std::function<void()> cb)
{
    clickCb = cb;
}
