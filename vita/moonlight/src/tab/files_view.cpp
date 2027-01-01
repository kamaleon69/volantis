/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#include "tab/files_view.hpp"

#include <psp2/kernel/processmgr.h>

#include <algorithm>
#include <cstdio>
#include <thread>

#include "GameStreamClient.hpp"
#include "view/volantis_style.hpp"

namespace
{

using volantis::CREAM;
using volantis::EMBER;
using volantis::SAND;

constexpr const char* FOLDER = "ux0:download/Volantis";
constexpr int VISIBLE        = 6;
constexpr float ROW_H        = 62.0f;
constexpr float ROW_TOP      = 178.0f;
const NVGcolor FAINT         = nvgRGB(0xc9, 0xa8, 0x93);
const NVGcolor DARK          = nvgRGB(0x2a, 0x0e, 0x0e);

std::string text(const std::string& key)
{
    return brls::getStr("volantis/files/" + key);
}

void write(NVGcontext* vg, int font, float size, NVGcolor color, float x, float y, const std::string& value, int align = NVG_ALIGN_LEFT)
{
    nvgFontFaceId(vg, font);
    nvgFontSize(vg, size);
    nvgFillColor(vg, color);
    nvgTextAlign(vg, align | NVG_ALIGN_BASELINE);
    nvgText(vg, x, y, value.c_str(), nullptr);
}

std::string weight(std::uint64_t bytes)
{
    char out[32];
    if (bytes >= 1048576)
        std::snprintf(out, sizeof(out), "%.1f MB", static_cast<double>(bytes) / 1048576.0);
    else
        std::snprintf(out, sizeof(out), "%u KB", static_cast<unsigned>(std::max<std::uint64_t>(1, bytes / 1024)));
    return out;
}

std::string remaining(std::uint32_t seconds)
{
    return seconds > 3600 ? std::to_string((seconds + 3599) / 3600) + " h" : std::to_string(seconds / 60 + 1) + " min";
}

}

FilesView::FilesView(const HostInfo& host)
    : host(host)
{
    this->setGrow(1.0f);
    this->setFocusable(true);
    this->setHideHighlight(true);
    this->setHideHighlightBackground(true);
    this->setHideHighlightBorder(true);
    this->setHideClickAnimation(true);
    this->registerClickAction([this](brls::View*)
        { this->download(); return true; });
    this->registerAction("", brls::BUTTON_NAV_UP, [this](brls::View*)
        { this->move(-1); return true; }, true, true);
    this->registerAction("", brls::BUTTON_NAV_DOWN, [this](brls::View*)
        { this->move(1); return true; }, true, true);
    this->registerAction("", brls::BUTTON_B, [](brls::View*)
        { brls::Application::popActivity(); return true; }, true);
    this->registerAction("", brls::BUTTON_X, [this](brls::View*)
        { this->refresh(); return true; }, true);
    this->addGestureRecognizer(new brls::TapGestureRecognizer([this](brls::TapGestureStatus status, brls::Sound*)
        {
        if (status.state != brls::GestureState::END)
            return;
        const float y = status.position.y - this->getY() - ROW_TOP;
        const int row = first + static_cast<int>(y / ROW_H);
        if (y < 0 || y >= VISIBLE * ROW_H || row >= static_cast<int>(shared->entries.size()))
            return;
        if (row == selected)
            this->download();
        else
            selected = row; }));
    refresh();
}

FilesView::~FilesView()
{
    shared->alive = false;
}

void FilesView::open(const HostInfo& host)
{
    brls::Application::pushActivity(new brls::Activity(new FilesView(host)));
}

void FilesView::refresh()
{
    if (shared->busy)
        return;
    shared->busy  = true;
    shared->state = State::Loading;
    shared->message.clear();
    std::thread([state = shared, host = this->host]()
        {
        std::vector<files::Entry> entries;
        files::Result result = files::Result::Unreachable;
        // The key folder of a PC is known once it has been spoken to.
        GameStreamClient::instance().verifyPairing(host);
        const std::string keyDir = GameStreamClient::instance().getKeyDirFor(host.ip);
        if (!keyDir.empty())
            result = files::list(host.ip, keyDir, entries);
        brls::sync([state, result, entries, keyDir]()
            {
            state->busy    = false;
            state->keyDir  = keyDir;
            state->entries = entries;
            state->state   = result == files::Result::Ok ? State::Ready
                : result == files::Result::Pending       ? State::Pending
                : result == files::Result::Unreachable   ? State::Unreachable
                                                         : State::Failed; }); })
        .detach();
}

void FilesView::download()
{
    if (shared->busy)
        return;
    if (shared->state != State::Ready || shared->entries.empty())
    {
        refresh();
        return;
    }
    const files::Entry entry = shared->entries[static_cast<std::size_t>(selected)];
    shared->busy    = true;
    shared->percent = 0;
    shared->message.clear();
    std::thread([state = shared, entry, address = host.ip, keyDir = shared->keyDir]()
        {
        std::string saved;
        const files::Result result = files::download(address, keyDir, entry, FOLDER, [state](int percent)
            { brls::sync([state, percent]() { state->percent = percent; }); }, saved);
        brls::sync([state, result, saved, id = entry.id]()
            {
            state->busy    = false;
            state->percent = -1;
            if (result == files::Result::Ok)
            {
                state->done.push_back(id);
                state->message = text("saved") + " " + saved;
            }
            else
                state->message = text("failed");
            if (!state->alive)
                brls::Application::notify(state->message); }); })
        .detach();
}

void FilesView::move(int step)
{
    const int count = static_cast<int>(shared->entries.size());
    const int next  = selected + step;
    if (shared->percent >= 0 || next < 0 || next >= count)
        return;
    selected = next;
    brls::Application::getAudioPlayer()->play(brls::SOUND_FOCUS_CHANGE);
}

void FilesView::draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style, brls::FrameContext* ctx)
{
    const int title = volantis::titleFont();
    const int body  = brls::Application::getDefaultFont();
    if (shared->percent >= 0)
        sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT); // Not to sleep halfway through

    nvgSave(vg);
    nvgTranslate(vg, x, y);
    nvgBeginPath(vg);
    nvgRect(vg, 0, 0, width, height);
    nvgFillColor(vg, volantis::NIGHT);
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgRect(vg, 0, 0, width, height);
    nvgFillPaint(vg, nvgImagePattern(vg, 0, 0, width, height, 0, volantis::picture(vg, "leon.jpg"), 0.45f));
    nvgFill(vg);

    write(vg, title, 66.0f, CREAM, 68.0f, 96.0f, text("title"));
    write(vg, body, 26.0f, FAINT, 68.0f, 140.0f, text("subtitle"));

    const int count = static_cast<int>(shared->entries.size());
    selected        = std::max(0, std::min(selected, count - 1));
    first           = std::max(selected - VISIBLE + 1, std::min(first, selected));
    if (shared->state != State::Ready || count == 0)
    {
        const char* key = shared->state == State::Loading ? "loading"
            : shared->state == State::Pending             ? "pending"
            : shared->state == State::Unreachable         ? "unreachable"
            : shared->state == State::Failed              ? "failed"
                                                          : "empty";
        const std::string first_line = text(key);
        write(vg, body, 30.0f, CREAM, 68.0f, 300.0f, first_line);
        if (shared->state != State::Loading)
            write(vg, body, 26.0f, SAND, 68.0f, 344.0f, text(std::string(key) + "_hint"));
    }
    else
    {
        for (int row = 0; row < VISIBLE && first + row < count; ++row)
        {
            const files::Entry& entry = shared->entries[static_cast<std::size_t>(first + row)];
            const float top           = ROW_TOP + row * ROW_H;
            const bool chosen         = first + row == selected;
            nvgBeginPath(vg);
            nvgRect(vg, 68.0f, top, width - 136.0f, ROW_H - 6.0f);
            nvgFillColor(vg, chosen ? CREAM : nvgRGBA(0xf7, 0xe9, 0xd7, 14));
            nvgFill(vg);
            const NVGcolor ink = chosen ? DARK : SAND;
            const bool saved   = std::find(shared->done.begin(), shared->done.end(), entry.id) != shared->done.end();
            nvgSave(vg);
            nvgScissor(vg, 80.0f, top, width - 480.0f, ROW_H);
            write(vg, body, 28.0f, ink, 84.0f, top + 38.0f, entry.name);
            nvgRestore(vg);
            const std::string detail = chosen && shared->percent >= 0 ? std::to_string(shared->percent) + " %"
                : weight(entry.size) + "  ·  " + (saved ? text("done") : text("left") + " " + remaining(entry.left));
            write(vg, body, 24.0f, ink, width - 84.0f, top + 37.0f, detail, NVG_ALIGN_RIGHT);
            if (chosen && shared->percent >= 0)
            {
                nvgBeginPath(vg);
                nvgRect(vg, 68.0f, top + ROW_H - 12.0f, (width - 136.0f) * shared->percent / 100.0f, 6.0f);
                nvgFillColor(vg, EMBER);
                nvgFill(vg);
            }
        }
    }
    if (!shared->message.empty())
        write(vg, body, 26.0f, EMBER, 68.0f, 620.0f, shared->message);
    write(vg, body, 24.0f, FAINT, 68.0f, 690.0f, text(shared->state == State::Ready && count ? "keys" : "keys_empty"));
    nvgRestore(vg);
}
