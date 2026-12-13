#pragma once

#include "ui/components/Footer.hpp"

#include <borealis.hpp>

#include <functional>

namespace nxextract::ui {

class SettingsScreen : public brls::View {
  public:
    static constexpr unsigned kHeaderHeight = 76;

    explicit SettingsScreen(std::function<void()> onRefreshLibrary);
    ~SettingsScreen() override;

    void layout(NVGcontext* vg, brls::Style* style, brls::FontStash* stash) override;
    void draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
              brls::Style* style, brls::FrameContext* ctx) override;

    brls::View* getDefaultFocus() override;

  private:
    std::function<void()> m_onRefreshLibrary;
    brls::List* m_list = nullptr;
    Footer* m_footer = nullptr;
};

}
