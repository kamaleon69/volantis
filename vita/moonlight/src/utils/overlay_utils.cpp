#include "utils/overlay_utils.hpp"

#include "view/volantis_style.hpp"

#include <algorithm>
#include <borealis.hpp>

BaseOverlay::BaseOverlay()
{
    this->setFocusable(true);
    this->setHideHighlight(true);
    // Do not set background color to maintain transparency

    focusDummy = new FocusDummy();
    focusDummy->setFocusable(true);
    focusDummy->setWidth(1);
    focusDummy->setHeight(1);
    focusDummy->setHideHighlight(true);
    this->addView(focusDummy);

    if (focusDummy)
    {
        focusDummy->registerAction("", brls::BUTTON_NAV_UP, [this](brls::View*)
            {
            this->moveFocus(-1);
            return true; });
        focusDummy->registerAction("", brls::BUTTON_NAV_DOWN, [this](brls::View*)
            {
            this->moveFocus(1);
            return true; });
        focusDummy->registerAction("", brls::BUTTON_A, [this](brls::View*)
            {
            this->activateFocused();
            return true; });
        focusDummy->registerAction(brls::getStr("global/back"), brls::BUTTON_B, [this](brls::View*)
            {
            // By default, activate as if it were resume (index 0)
            if (activateCallback) activateCallback(0);
            return true; });
        focusDummy->registerAction("Cerrar", brls::BUTTON_START, [this](brls::View*)
            {
            // By default, activate as if it were resume
            if (activateCallback) activateCallback(0);
            return true; });
    }

    brls::TapGestureRecognizer* tapRecognizer = new brls::TapGestureRecognizer([this](brls::TapGestureStatus status, brls::Sound* sound)
        {
        if (status.state == brls::GestureState::END) {
            float tapX = status.position.x;
            float tapY = status.position.y;
            if (tapX >= this->panelX && tapX <= this->panelX + this->panelW &&
                tapY >= this->panelY && tapY <= this->panelY + this->panelH) {
                float btnStartY = this->panelY + this->btnYStart;
                for (size_t i = 0; i < this->buttonLabels.size(); ++i) {
                    float btnY = btnStartY + i * (this->btnH + this->btnMargin);
                    if (tapY >= btnY && tapY <= btnY + this->btnH) {
                        this->activateFocused(i);
                        break;
                    }
                }
            }
        } });
    this->addGestureRecognizer(tapRecognizer);

    // Don't use brls::sync here - focusDummy may not be valid later
    // Let willAppear() handle initial focus
}

BaseOverlay::~BaseOverlay()
{
    // focusDummy is automatically removed because it is a child
}

void BaseOverlay::setButtons(const std::vector<std::string>& labels)
{
    buttonLabels = labels;
    panelH       = std::max(panelH, btnYStart + labels.size() * (btnH + btnMargin) + 20.0f);
}

void BaseOverlay::moveFocus(int delta)
{
    int numButtons = buttonLabels.size();
    if (numButtons == 0)
        return;
    focusedIndex = (focusedIndex + delta + numButtons) % numButtons;
}

void BaseOverlay::activateFocused(int index)
{
    if (index == -1)
        index = focusedIndex;
    if (activateCallback && index >= 0 && index < (int)buttonLabels.size())
    {
        activateCallback(index);
    }
}

void BaseOverlay::setActivateCallback(std::function<void(int index)> callback)
{
    activateCallback = std::move(callback);
}

void BaseOverlay::setHeaderText(const std::string& text)
{
    headerText = text;
}

void BaseOverlay::setFooterText(const std::string& text)
{
    footerText = text;
}

void BaseOverlay::setPanelPosition(float x, float y)
{
    panelX = x;
    panelY = y;
}

void BaseOverlay::setPanelSize(float w, float h)
{
    panelW = w;
    panelH = h;
}

void BaseOverlay::setPanelAlpha(float alpha)
{
    panelAlpha = alpha;
}

void BaseOverlay::onLayout()
{
    // No children to layout, as we're using pure NVG drawing
}

void BaseOverlay::willAppear(bool resetState)
{
    Box::willAppear(resetState);
    focusedIndex = 0;

    if (focusDummy)
    {
        brls::Application::giveFocus(focusDummy);
    }
}

void BaseOverlay::draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style, brls::FrameContext* ctx)
{
    const NVGcolor gold  = nvgRGB(0xf0, 0x66, 0x2f);
    const NVGcolor cream = nvgRGB(0xf7, 0xe9, 0xd7);
    const int alpha      = static_cast<int>(panelAlpha * 255.0f);

    nvgBeginPath(vg);
    nvgRoundedRect(vg, panelX, panelY, panelW, panelH, 16.0f);
    nvgFillPaint(vg, nvgLinearGradient(vg, panelX, panelY, panelX, panelY + panelH, nvgRGBA(0x2a, 0x0e, 0x0e, alpha), nvgRGBA(0x0e, 0x04, 0x06, alpha)));
    nvgFill(vg);
    nvgStrokeColor(vg, nvgRGBA(0xf7, 0xe9, 0xd7, 70));
    nvgStrokeWidth(vg, 2.0f);
    nvgStroke(vg);

    if (!headerText.empty())
    {
        nvgFontSize(vg, 32.0f);
        nvgFontFaceId(vg, volantis::titleFont());
        nvgFillColor(vg, gold);
        nvgText(vg, panelX + btnXOffset, panelY + 50.0f, headerText.c_str(), nullptr);
    }

    float btnY = panelY + btnYStart;
    nvgFontSize(vg, 24.0f);
    nvgFontFaceId(vg, brls::Application::getDefaultFont());
    for (size_t i = 0; i < buttonLabels.size(); ++i)
    {
        const float btnX   = panelX + btnXOffset;
        const bool focused = i == (size_t)focusedIndex;

        nvgBeginPath(vg);
        nvgRoundedRect(vg, btnX, btnY, btnW, btnH, 12.0f);
        if (focused)
            nvgFillPaint(vg, nvgLinearGradient(vg, btnX, btnY, btnX, btnY + btnH, nvgRGB(0xf7, 0xe9, 0xd7), nvgRGB(0xec, 0xd5, 0xbf)));
        else
            nvgFillColor(vg, nvgRGBA(0x1a, 0x08, 0x09, 235));
        nvgFill(vg);
        nvgStrokeColor(vg, nvgRGBA(0xf0, 0x66, 0x2f, focused ? 255 : 80));
        nvgStrokeWidth(vg, 1.5f);
        nvgStroke(vg);

        nvgFillColor(vg, focused ? nvgRGB(0x2a, 0x0e, 0x0e) : cream);
        nvgText(vg, btnX + 18, btnY + btnH / 2 + 8, buttonLabels[i].c_str(), nullptr);

        btnY += btnH + btnMargin;
    }

    if (!footerText.empty())
    {
        nvgFontSize(vg, 18.0f);
        nvgFontFaceId(vg, brls::Application::getDefaultFont());
        nvgFillColor(vg, nvgRGB(0xec, 0xd5, 0xbf));
        nvgText(vg, panelX + btnXOffset, btnY + 20.0f, footerText.c_str(), nullptr);
    }

    Box::draw(vg, x, y, width, height, style, ctx);
}

void BaseOverlay::drawFocus(NVGcontext* vg, float x, float y, float width, float height, brls::Style style, brls::FrameContext* ctx)
{
    // Do not draw the default focus of Borealis
}

void FocusDummy::draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style, brls::FrameContext* ctx)
{
    // Don't draw anything
}

void FocusDummy::drawFocus(NVGcontext* vg, float x, float y, float width, float height, brls::Style style, brls::FrameContext* ctx)
{
    // Don't draw focus
}
