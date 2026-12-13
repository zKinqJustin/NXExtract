/*
 * DlcSelectionScreen.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#pragma once

#include "titles/TitleInfo.hpp"
#include "ui/components/Footer.hpp"

#include <borealis.hpp>

#include <cstdint>
#include <functional>
#include <unordered_set>
#include <vector>

namespace nxextract::ui {

/// Dedicated DLC selection screen supporting single/multi-select, select all/none,
/// and per-DLC metadata (Title ID, version, size, RomFS/ExeFS availability).
class DlcSelectionScreen : public brls::View {
  public:
    static constexpr unsigned kHeaderHeight = 76;

    DlcSelectionScreen(const titles::GameEntry* game,
                       const std::vector<uint64_t>& initialSelection,
                       std::function<void(std::vector<uint64_t>)> onConfirm);
    ~DlcSelectionScreen() override;

    void layout(NVGcontext* vg, brls::Style* style, brls::FontStash* stash) override;
    void draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
              brls::Style* style, brls::FrameContext* ctx) override;

    brls::View* getDefaultFocus() override;

  private:
    void toggleAll();
    void confirmSelection();
    void updateStartButtonLabel();

    const titles::GameEntry* m_game = nullptr;
    std::function<void(std::vector<uint64_t>)> m_onConfirm;
    std::unordered_set<uint64_t> m_selectedIds;

    brls::List* m_list = nullptr;
    brls::ListItem* m_startItem = nullptr;
    std::vector<std::pair<uint64_t, brls::ToggleListItem*>> m_dlcItems;
    Footer* m_footer = nullptr;
};

} // namespace nxextract::ui
