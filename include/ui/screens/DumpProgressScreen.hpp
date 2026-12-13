/*
 * DumpProgressScreen.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#pragma once

#include "dump/DumpManager.hpp"
#include "dump/DumpTypes.hpp"
#include "ui/components/Footer.hpp"
#include "ui/components/ProgressPanel.hpp"

#include <borealis.hpp>

#include <memory>

namespace nxextract::ui {

/// Live extraction progress screen with real-time progress bar, per-content checklist
/// (for Complete Dump / multi-DLC), and controlled cancellation with confirmation dialog.
class DumpProgressScreen : public brls::View {
  public:
    static constexpr unsigned kHeaderHeight = 76;

    DumpProgressScreen(dump::DumpPlan plan, dump::ConflictPolicy policy);
    ~DumpProgressScreen() override;

    void layout(NVGcontext* vg, brls::Style* style, brls::FontStash* stash) override;
    void draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
              brls::Style* style, brls::FrameContext* ctx) override;

    brls::View* getDefaultFocus() override { return this; }

  private:
    void promptCancel();
    void transitionToResults();

    dump::DumpPlan m_plan;
    std::unique_ptr<dump::DumpManager> m_manager;
    ProgressPanel* m_progressPanel = nullptr;
    Footer* m_footer = nullptr;

    bool m_transitioned = false;
    bool m_cancelDialogOpen = false;
};

} // namespace nxextract::ui
