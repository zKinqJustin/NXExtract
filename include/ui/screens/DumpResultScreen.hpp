#pragma once

#include "dump/DumpTypes.hpp"
#include "ui/components/Footer.hpp"

#include <borealis.hpp>

namespace nxextract::ui {

class DumpResultScreen : public brls::View {
  public:
    static constexpr unsigned kHeaderHeight  = 76;
    static constexpr unsigned kSummaryHeight = 166;

    explicit DumpResultScreen(dump::DumpSummary summary);
    ~DumpResultScreen() override;

    void layout(NVGcontext* vg, brls::Style* style, brls::FontStash* stash) override;
    void draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
              brls::Style* style, brls::FrameContext* ctx) override;

    brls::View* getDefaultFocus() override;

  private:
    void returnToLibrary();

    dump::DumpSummary m_summary;
    brls::List* m_list = nullptr;
    Footer* m_footer = nullptr;
    bool m_returning = false;
};

}
