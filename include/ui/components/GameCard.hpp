#pragma once

#include "titles/TitleInfo.hpp"

#include <borealis.hpp>

#include <functional>
#include <string>

namespace nxextract::ui {

class GameCard : public brls::View {
  public:
    static constexpr unsigned kCardWidth  = 278;
    static constexpr unsigned kCardHeight = 294;

    GameCard(const titles::GameEntry* game, std::function<void()> onSelect);
    ~GameCard() override;

    void draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
              brls::Style* style, brls::FrameContext* ctx) override;

    brls::View* getDefaultFocus() override { return this; }
    void onFocusGained() override;
    void onFocusLost() override;

    static void flushDeferredTextures(NVGcontext* vg);

    void getHighlightMetrics(brls::Style* style, float* cornerRadius) override {
        (void)style;
        *cornerRadius = 14.0f;
    }

    bool isHighlightBackgroundEnabled() override { return false; }

    uint64_t appId() const { return m_game ? m_game->appId : 0; }
    bool isCoverAttempted() const { return m_coverAttempted; }
    void setAllowCoverDecode(bool allow) { m_allowCoverDecode = allow; }

  private:
    void ensureCoverTexture(NVGcontext* vg);
    void drawDefaultCover(NVGcontext* vg, float x, float y, float size, int fontId);

    const titles::GameEntry* m_game = nullptr;
    std::function<void()> m_onSelect;

    int m_coverImage = -1;
    bool m_coverAttempted = false;
    bool m_allowCoverDecode = true;
};

}
