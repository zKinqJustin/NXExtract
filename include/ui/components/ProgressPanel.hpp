/*
 * ProgressPanel.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#pragma once

#include "dump/DumpTypes.hpp"

#include <borealis.hpp>

namespace nxextract::ui {

/// Modern NanoVG progress visualization panel showing real-time extraction status,
/// progress bar, bytes written / total, throughput, elapsed time, ETA, and current file.
class ProgressPanel : public brls::View {
  public:
    ProgressPanel();

    void updateSnapshot(const dump::DumpProgressSnapshot& snapshot);

    void draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
              brls::Style* style, brls::FrameContext* ctx) override;

  private:
    dump::DumpProgressSnapshot m_snapshot;
    float m_shimmerPhase = 0.0f;
};

} // namespace nxextract::ui
