#pragma once

#include <borealis.hpp>

#include <string>
#include <utility>
#include <vector>

namespace nxextract::ui {

struct FooterHint {
    std::string key;
    std::string label;
};

class Footer : public brls::View {
  public:
    static constexpr unsigned kHeight = 56;
    static constexpr const char* kBrandingText = "Made by zKinqJustin";

    Footer();

    void setHints(std::vector<FooterHint> hints);

    void draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
              brls::Style* style, brls::FrameContext* ctx) override;

  private:
    std::vector<FooterHint> m_hints;
};

}
