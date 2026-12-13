#pragma once

#include "dump/DumpTypes.hpp"

#include <borealis.hpp>

namespace nxextract::ui {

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

}
