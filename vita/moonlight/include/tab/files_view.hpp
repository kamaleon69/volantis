/*
    Volantis

    SPDX-License-Identifier: GPL-3.0-only
*/
#pragma once

#include <borealis.hpp>
#include <memory>
#include <string>
#include <vector>

#include "files/FileShare.hpp"
#include "model/HostStorage.hpp"

// «Archivos»: what is hung on the PC for 48 hours, ready to be saved on the memory card.
class FilesView : public brls::Box
{
  public:
    explicit FilesView(const HostInfo& host);
    ~FilesView() override;

    static void open(const HostInfo& host);

    void draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style, brls::FrameContext* ctx) override;

  private:
    enum class State
    {
        Loading,
        Ready,
        Pending,
        Unreachable,
        Failed,
    };
    // Outlives the screen: the work on the other thread finishes on its own.
    struct Shared
    {
        bool alive = true;
        bool busy  = false;
        int percent = -1; // Of the file being downloaded
        State state = State::Loading;
        std::vector<files::Entry> entries;
        std::vector<std::string> done; // Ids already saved
        std::string message;
        std::string keyDir;
    };

    void refresh();
    void download();
    void move(int step);

    HostInfo host;
    std::shared_ptr<Shared> shared = std::make_shared<Shared>();
    int selected = 0;
    int first    = 0;
};
