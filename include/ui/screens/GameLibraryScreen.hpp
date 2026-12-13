/*
 * GameLibraryScreen.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#pragma once

#include "titles/TitleInfo.hpp"
#include "ui/components/Footer.hpp"
#include "ui/components/GameCard.hpp"

#include <borealis.hpp>
#include <core/nxdt_utils.h>

#include <atomic>
#include <string>
#include <vector>

namespace nxextract::ui {

/// 4-column responsive game card grid with full 2D D-Pad/Stick focus navigation.
class GameGridView : public brls::View {
  public:
    static constexpr int kColumns = 4;
    static constexpr unsigned kGapX = 20;
    static constexpr unsigned kGapY = 22;
    static constexpr unsigned kPadTop = 24;
    static constexpr unsigned kPadBottom = 32;

    GameGridView() = default;
    ~GameGridView() override;

    void setCards(std::vector<GameCard*> cards);
    void clearCards();
    size_t cardCount() const { return m_cards.size(); }

    void layout(NVGcontext* vg, brls::Style* style, brls::FontStash* stash) override;
    void draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
              brls::Style* style, brls::FrameContext* ctx) override;

    brls::View* getDefaultFocus() override;
    brls::View* getNextFocus(brls::FocusDirection direction, brls::View* currentView) override;

  private:
    std::vector<GameCard*> m_cards;
};

/// Direct startup screen displaying all installed Nintendo Switch user titles
/// as modern interactive game cards with search, sort, refresh, and settings access.
class GameLibraryScreen : public brls::View {
  public:
    static constexpr unsigned kHeaderHeight = 76;

    GameLibraryScreen();
    ~GameLibraryScreen() override;

    void startAsyncScan();

    void layout(NVGcontext* vg, brls::Style* style, brls::FontStash* stash) override;
    void draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
              brls::Style* style, brls::FrameContext* ctx) override;

    brls::View* getDefaultFocus() override;
    void willAppear(bool resetState = false) override;

  private:
    static void scanThreadEntry(void* arg);
    void runScanThread();
    void applyScanResultsIfReady();
    void rebuildGrid();
    void openSearchKeyboard();
    void cycleSortMode();
    void openSettings();
    void updateFooterHints();
    void updateSdFreeSpaceLabel();

    void setScanStage(const std::string& stage);

    brls::ScrollView* m_scrollView = nullptr;
    GameGridView* m_gridView = nullptr;
    Footer* m_footer = nullptr;

    std::vector<titles::GameEntry> m_allGames;
    std::vector<size_t> m_filteredIndices;
    std::string m_searchQuery;
    titles::LibrarySortMode m_sortMode = titles::LibrarySortMode::NameAsc;

    // Async scan state
    Thread m_scanThread{};
    bool m_scanThreadCreated = false;
    std::atomic<bool> m_scanning{false};
    std::atomic<bool> m_scanCompletedPendingUi{false};
    Mutex m_scanMutex = 0;
    std::vector<titles::GameEntry> m_pendingGames;
    std::string m_scanStageText;
    std::string m_scanError;

    std::string m_sdFreeSpaceText;
    float m_spinnerAngle = 0.0f;
};

} // namespace nxextract::ui
