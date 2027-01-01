/*
    Copyright 2025 AorsiniYT

    SPDX-License-Identifier: GPL-3.0-only
*/
#pragma once

// Rebuilds the home screen after the saved PCs change.
class HostsTab
{
  public:
    static void requestGlobalRefresh(int retries = 40);
};
