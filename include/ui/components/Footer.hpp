/*
 * Footer.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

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

/// Persistent bottom bar rendered across every screen of NXExtract.
/// Always displays "Made by zKinqJustin" in the bottom-left corner (immutable branding)
/// and clean controller action hints on the right.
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

} // namespace nxextract::ui
