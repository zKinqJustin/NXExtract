/*
 * GameDetailsScreen.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#pragma once

#include "dump/DumpTypes.hpp"
#include "titles/TitleInfo.hpp"
#include "ui/components/Footer.hpp"

#include <borealis.hpp>

#include <string>
#include <vector>

namespace nxextract::ui {

/// Game detail and dump configuration screen.
/// Shows available Base Game / Update / DLC contents, lets the user pick dump mode
/// and RomFS/ExeFS areas, resolves folder conflicts via dialog, and starts extraction.
class GameDetailsScreen : public brls::View {
  public:
    static constexpr unsigned kHeaderHeight = 76;
    static constexpr unsigned kHeroHeight   = 186;

    GameDetailsScreen(titles::GameEntry* game, bool disambiguateFolder);
    ~GameDetailsScreen() override;

    void layout(NVGcontext* vg, brls::Style* style, brls::FontStash* stash) override;
    void draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
              brls::Style* style, brls::FrameContext* ctx) override;

    brls::View* getDefaultFocus() override;

  private:
    void buildOptionsList();
    void updateModeSummary();
    void handleStartDump(dump::DumpMode mode, const std::vector<uint64_t>& selectedDlcs);
    void launchWithConflictCheck(dump::DumpPlan plan);
    void pushProgressScreen(dump::DumpPlan plan, dump::ConflictPolicy policy);

    titles::GameEntry* m_game = nullptr;
    bool m_disambiguateFolder = false;

    dump::FsAreaSelection m_areas;
    std::vector<uint64_t> m_selectedDlcIds;

    brls::List* m_list = nullptr;
    brls::ToggleListItem* m_romFsToggle = nullptr;
    brls::ToggleListItem* m_exeFsToggle = nullptr;
    Footer* m_footer = nullptr;

    int m_coverImage = -1;
    bool m_coverAttempted = false;
    NVGcontext* m_vgOwner = nullptr;
};

} // namespace nxextract::ui
