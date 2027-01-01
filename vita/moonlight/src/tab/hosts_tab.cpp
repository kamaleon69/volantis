/*
    Copyright 2025 AorsiniYT

    SPDX-License-Identifier: GPL-3.0-only
*/

#include "tab/hosts_tab.hpp"

#include <borealis/core/application.hpp>
#include <borealis/core/thread.hpp>
#include <borealis/views/applet_frame.hpp>
#include <borealis/views/label.hpp>

#include "activity/main_activity.hpp"
#include "debug.hpp"
#include "model/HostStorage.hpp"
#include "tab/host_menu_tab.hpp"
#include "view/pccard.hpp"

#ifdef __PSV__
#include <psp2/kernel/clib.h>
#define VITALOG sceClibPrintf
#else
#define VITALOG(...) ((void)0)
#endif

void HostsTab::requestGlobalRefresh(int retries)
{
    brls::delay(50, [retries]()
        {
        // Closing everything while a dialog is still fading out loses its unlock and the buttons die.
        if (brls::Application::isInputBlocks())
        {
            if (retries > 0)
            {
                requestGlobalRefresh(retries - 1);
                return;
            }
            while (brls::Application::isInputBlocks())
                brls::Application::unblockInputs();
        }
        auto stack = brls::Application::getActivitiesStack();
        size_t initialCount = stack.size();
        for (size_t i = 0; i < initialCount; ++i) {
            brls::Application::popActivity(brls::TransitionAnimation::NONE);
        }
        brls::Application::pushActivity(new MainActivity(), brls::TransitionAnimation::NONE);
        auto activities = brls::Application::getActivitiesStack();
        if (!activities.empty()) {
            brls::Application::giveFocus(nullptr);
            brls::Application::giveFocus(activities.back()->getContentView());
        } });
}
