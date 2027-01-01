#include "session/overlay/vita_stream_overlay_view.hpp"

#include <algorithm>
#include <borealis.hpp>
#include <cstdio>

#include "session/connection_telemetry.hpp"
#include "session/delay_estimate.hpp"
#include "utils/vita_platform.hpp"
#include "video/legacy/modules/vita_globals.hpp"
#include "video/runtime_settings.hpp"

VitaStreamOverlayView::VitaStreamOverlayView()
    : BaseOverlay()
{
    vitavideo_get_stats(&cached);
}

void VitaStreamOverlayView::onLayout()
{
}

void VitaStreamOverlayView::refresh()
{
    const uint32_t lastDecoded = cached.frames_decoded;
    const uint32_t lastDecode  = cached.decode_time_ms;
    const uint32_t lastLost    = cached.frames_dropped_network;
    vitavideo_get_stats(&cached);

    const uint32_t frames = cached.frames_decoded - lastDecoded;
    const uint32_t decode = frames > 0 ? (cached.decode_time_ms - lastDecode) / frames : 0;
    const uint32_t lost   = cached.frames_dropped_network - lastLost;

    const uint64_t now     = vita::monotonicMilliseconds();
    const uint64_t elapsed = now - lastFetchMs;

    if (frames == 0 && lastDecoded > 0)
    {
        level = 2; // The picture has stopped: keep the last numbers, in red
        return;
    }

    uint32_t roundTrip = 0;
    uint32_t variance  = 0;
    char buffer[96];
    if (!connection::getEstimatedRtt(roundTrip, variance) || frames == 0)
    {
        text  = brls::getStr("volantis/delay/waiting");
        level = 0;
        return;
    }

    const uint32_t delay = session_delay::estimateMs(roundTrip, decode);
    snprintf(buffer, sizeof(buffer), " ~%u ms  ·  %u FPS", (unsigned)delay, (unsigned)((frames * 1000ull + elapsed / 2) / std::max<uint64_t>(elapsed, 1)));
    text  = brls::getStr("volantis/delay/label") + buffer;
    level = lost > 2 || delay > 90 ? 2 : delay > 55 ? 1 : 0;
}

void VitaStreamOverlayView::draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style, brls::FrameContext* ctx)
{
    if (!video_runtime::showFps())
        return;

    const uint64_t now = vita::monotonicMilliseconds();
    if (now - lastFetchMs > 1000)
    {
        refresh();
        lastFetchMs = now;
    }

    static const NVGcolor levels[] = { nvgRGB(0x7f, 0xe0, 0x8f), nvgRGB(0xf1, 0xb0, 0x4c), nvgRGB(0xef, 0x6a, 0x5f) };
    nvgFontSize(vg, 20.0f);
    nvgFontFaceId(vg, brls::Application::getDefaultFont());
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    float bounds[4];
    nvgTextBounds(vg, 0, 0, text.c_str(), nullptr, bounds);

    const float pillX = 14.0f, pillY = 12.0f, pillHeight = 36.0f;
    const float pillWidth = bounds[2] - bounds[0] + 54.0f;
    nvgBeginPath(vg);
    nvgRoundedRect(vg, pillX, pillY, pillWidth, pillHeight, pillHeight / 2);
    nvgFillColor(vg, nvgRGBA(0x04, 0x1a, 0x12, 190));
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgCircle(vg, pillX + 20.0f, pillY + pillHeight / 2, 6.0f);
    nvgFillColor(vg, levels[level]);
    nvgFill(vg);
    nvgFillColor(vg, nvgRGB(0xf7, 0xe9, 0xd7));
    nvgText(vg, pillX + 36.0f, pillY + pillHeight / 2, text.c_str(), nullptr);
}
