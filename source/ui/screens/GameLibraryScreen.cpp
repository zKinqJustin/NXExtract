/*
 * GameLibraryScreen.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "ui/screens/GameLibraryScreen.hpp"
#include "app/AppSettings.hpp"
#include "storage/PathUtils.hpp"
#include "storage/SdStorage.hpp"
#include "titles/TitleScanner.hpp"
#include "ui/screens/GameDetailsScreen.hpp"
#include "ui/screens/SettingsScreen.hpp"
#include "ui/theme/Theme.hpp"

#include <algorithm>
#include <cmath>

namespace nxextract::ui {

// -----------------------------------------------------------------------------
// GameGridView
// -----------------------------------------------------------------------------

GameGridView::~GameGridView() {
    clearCards();
}

void GameGridView::clearCards() {
    for (GameCard* card : m_cards) {
        delete card;
    }
    m_cards.clear();
}

void GameGridView::setCards(std::vector<GameCard*> cards) {
    clearCards();
    m_cards = std::move(cards);
    for (GameCard* card : m_cards) {
        card->setParent(this);
    }
    this->invalidate(true);
}

void GameGridView::layout(NVGcontext* vg, brls::Style* style, brls::FontStash* stash) {
    (void)vg;
    (void)style;
    (void)stash;

    const unsigned totalGridW = static_cast<unsigned>(kColumns) * GameCard::kCardWidth +
                                static_cast<unsigned>(kColumns - 1) * kGapX;
    const int startX = this->x + (this->width > totalGridW ? static_cast<int>((this->width - totalGridW) / 2) : 24);
    const int startY = this->y + static_cast<int>(kPadTop);

    size_t rows = (m_cards.size() + kColumns - 1) / kColumns;
    for (size_t i = 0; i < m_cards.size(); ++i) {
        int col = static_cast<int>(i % kColumns);
        int row = static_cast<int>(i / kColumns);
        int cx = startX + col * static_cast<int>(GameCard::kCardWidth + kGapX);
        int cy = startY + row * static_cast<int>(GameCard::kCardHeight + kGapY);
        m_cards[i]->setBoundaries(cx, cy, GameCard::kCardWidth, GameCard::kCardHeight);
    }

    unsigned contentH = kPadTop + kPadBottom;
    if (rows > 0) {
        contentH += static_cast<unsigned>(rows) * GameCard::kCardHeight +
                    static_cast<unsigned>(rows - 1) * kGapY;
    }
    this->height = std::max(contentH, 540U);
}

void GameGridView::draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
                        brls::Style* style, brls::FrameContext* ctx) {
    (void)vg;
    (void)x;
    (void)y;
    (void)width;
    (void)height;
    (void)style;

    // Viewport culling + throttled cover texture decoding (max 4 visible JPEGs/frame)
    // to prevent frame-1 stalls and VRAM spikes on large libraries or Applet Mode.
    int decodeBudget = 4;
    for (GameCard* card : m_cards) {
        int cy = card->getY();
        int ch = static_cast<int>(card->getHeight());
        if (cy + ch < -40 || cy > 760) {
            continue;
        }

        bool allowDecode = true;
        if (!card->isCoverAttempted()) {
            if (decodeBudget > 0) {
                --decodeBudget;
            } else {
                allowDecode = false;
            }
        }
        card->setAllowCoverDecode(allowDecode);
        card->frame(ctx);
    }
}

brls::View* GameGridView::getDefaultFocus() {
    return m_cards.empty() ? nullptr : m_cards[0];
}

brls::View* GameGridView::getNextFocus(brls::FocusDirection direction, brls::View* currentView) {
    size_t idx = m_cards.size();
    for (size_t i = 0; i < m_cards.size(); ++i) {
        if (m_cards[i] == currentView) {
            idx = i;
            break;
        }
    }
    if (idx >= m_cards.size()) return nullptr;

    size_t col = idx % kColumns;
    size_t row = idx / kColumns;
    size_t totalRows = (m_cards.size() + kColumns - 1) / kColumns;

    switch (direction) {
        case brls::FocusDirection::LEFT:
            if (col > 0) return m_cards[idx - 1];
            return nullptr;
        case brls::FocusDirection::RIGHT:
            if (col + 1 < static_cast<size_t>(kColumns) && idx + 1 < m_cards.size()) return m_cards[idx + 1];
            return nullptr;
        case brls::FocusDirection::UP:
            if (row > 0) return m_cards[idx - kColumns];
            return nullptr;
        case brls::FocusDirection::DOWN:
            if (row + 1 < totalRows) {
                size_t nextIdx = std::min(idx + kColumns, m_cards.size() - 1);
                return m_cards[nextIdx];
            }
            return nullptr;
    }
    return nullptr;
}

// -----------------------------------------------------------------------------
// GameLibraryScreen
// -----------------------------------------------------------------------------

GameLibraryScreen::GameLibraryScreen() {
    m_sortMode = app::AppSettings::sortMode();

    m_gridView = new GameGridView();
    m_scrollView = new brls::ScrollView(true);
    m_scrollView->setContentView(m_gridView);
    m_scrollView->setParent(this);

    m_footer = new Footer();
    m_footer->setParent(this);

    updateSdFreeSpaceLabel();
    updateFooterHints();

    // Controller actions available globally on the library screen
    this->registerAction("Suche", brls::Key::Y, [this]() {
        if (m_scanning.load()) return true;
        openSearchKeyboard();
        return true;
    });

    this->registerAction("Sortieren", brls::Key::X, [this]() {
        if (m_scanning.load()) return true;
        cycleSortMode();
        return true;
    });

    this->registerAction("Aktualisieren", brls::Key::L, [this]() {
        if (!m_scanning.load()) {
            startAsyncScan();
        }
        return true;
    });

    this->registerAction("Einstellungen", brls::Key::R, [this]() {
        if (!m_scanning.load()) openSettings();
        return true;
    });

    this->registerAction("Zurück", brls::Key::B, [this]() {
        if (!m_searchQuery.empty()) {
            m_searchQuery.clear();
            rebuildGrid();
            updateFooterHints();
            return true;
        }
        return false;
    }, true, true);

    // Immediately start scanning installed user titles upon app launch
    startAsyncScan();
}

GameLibraryScreen::~GameLibraryScreen() {
    if (m_scanThreadCreated) {
        utilsJoinThread(&m_scanThread);
        m_scanThreadCreated = false;
    }
    delete m_scrollView;
    delete m_footer;
}

void GameLibraryScreen::willAppear(bool resetState) {
    brls::View::willAppear(resetState);
    updateSdFreeSpaceLabel();
    if (!m_scanning.load() && utilsAreDumpSubsystemsInitialized() && titles::TitleScanner::isGameCardStateUpdated()) {
        startAsyncScan();
    }
}

void GameLibraryScreen::setScanStage(const std::string& stage) {
    mutexLock(&m_scanMutex);
    m_scanStageText = stage;
    mutexUnlock(&m_scanMutex);
}

void GameLibraryScreen::startAsyncScan() {
    if (m_scanning.load()) return;
    if (m_scanThreadCreated) {
        utilsJoinThread(&m_scanThread);
        m_scanThreadCreated = false;
    }

    m_scanning.store(true);
    m_scanCompletedPendingUi.store(false);
    mutexLock(&m_scanMutex);
    m_scanError.clear();
    m_scanStageText = utilsAreDumpSubsystemsInitialized()
        ? "Installierte Base Games, Updates und DLCs werden ermittelt..."
        : "Konsolen-Keys & Titel-Datenbank werden initialisiert...";
    mutexUnlock(&m_scanMutex);

    m_scanThreadCreated = utilsCreateThread(&m_scanThread, &GameLibraryScreen::scanThreadEntry, this, -2);
    if (!m_scanThreadCreated) {
        // Fallback synchronous scan if thread creation failed
        runScanThread();
    }
}

void GameLibraryScreen::scanThreadEntry(void* arg) {
    auto* self = static_cast<GameLibraryScreen*>(arg);
    if (self) self->runScanThread();
    threadExit();
}

void GameLibraryScreen::runScanThread() {
    std::vector<titles::GameEntry> scanned;
    std::string err;
    bool ok = true;

    if (!utilsAreDumpSubsystemsInitialized()) {
        setScanStage("Konsolen-Keys & Titel-Datenbank werden initialisiert...");
        char initErr[512] = {0};
        if (!utilsInitializeDumpSubsystems(initErr, sizeof(initErr))) {
            ok = false;
            err = (initErr[0] != '\0')
                ? std::string(initErr)
                : std::string("Konsolen-Keys oder Titel-Datenbank konnten nicht initialisiert werden.");
        }
    }

    if (ok) {
        setScanStage("Installierte Base Games, Updates und DLCs werden eingelesen...");
        ok = titles::TitleScanner::scanInstalledUserGames(scanned, &err);
    }

    mutexLock(&m_scanMutex);
    m_pendingGames = std::move(scanned);
    m_scanError = ok ? "" : (err.empty() ? "Spielebibliothek konnte nicht eingelesen werden." : err);
    mutexUnlock(&m_scanMutex);

    m_scanning.store(false);
    m_scanCompletedPendingUi.store(true);
}

void GameLibraryScreen::applyScanResultsIfReady() {
    if (!m_scanCompletedPendingUi.exchange(false)) return;

    if (m_scanThreadCreated) {
        utilsJoinThread(&m_scanThread);
        m_scanThreadCreated = false;
    }

    mutexLock(&m_scanMutex);
    m_allGames = std::move(m_pendingGames);
    mutexUnlock(&m_scanMutex);

    updateSdFreeSpaceLabel();
    rebuildGrid();
    updateFooterHints();
}

void GameLibraryScreen::rebuildGrid() {
    m_filteredIndices = titles::filterAndSortGames(m_allGames, m_searchQuery, m_sortMode);

    std::vector<GameCard*> cards;
    cards.reserve(m_filteredIndices.size());

    for (size_t idx : m_filteredIndices) {
        titles::GameEntry* gamePtr = &m_allGames[idx];
        uint64_t appId = gamePtr->appId;
        bool collides = titles::gameFolderNameCollides(m_allGames, appId);

        cards.push_back(new GameCard(gamePtr, [this, idx, collides]() {
            if (idx >= m_allGames.size()) return;
            brls::ViewAnimation anim = app::AppSettings::uiAnimations()
                ? brls::ViewAnimation::SLIDE_LEFT
                : brls::ViewAnimation::FADE;
            brls::Application::pushView(new GameDetailsScreen(&m_allGames[idx], collides), anim);
        }));
    }

    brls::Application::blockInputs();
    m_gridView->setCards(std::move(cards));
    m_scrollView->invalidate(true);

    // Only assign focus if this screen is currently the active topmost view on the stack
    const auto& viewStack = brls::Application::getViewStack();
    if (!viewStack.empty() && viewStack.back() == this) {
        if (brls::View* def = m_gridView->getDefaultFocus()) {
            brls::Application::giveFocus(def);
        } else {
            brls::Application::giveFocus(this);
        }
    }
    brls::Application::unblockInputs();
}

void GameLibraryScreen::openSearchKeyboard() {
    brls::Swkbd::openForText(
        [this](std::string text) {
            m_searchQuery = std::move(text);
            rebuildGrid();
            updateFooterHints();
        },
        "Spiel suchen",
        "Name, Publisher oder Titel-ID eingeben (leer zum Zurücksetzen)",
        48,
        m_searchQuery);
}

void GameLibraryScreen::cycleSortMode() {
    int next = (static_cast<int>(m_sortMode) + 1) % 4;
    m_sortMode = static_cast<titles::LibrarySortMode>(next);
    app::AppSettings::setSortMode(m_sortMode);
    rebuildGrid();
    brls::Application::notify(std::string("Sortierung: ") + titles::sortModeLabel(m_sortMode));
}

void GameLibraryScreen::openSettings() {
    brls::ViewAnimation anim = app::AppSettings::uiAnimations()
        ? brls::ViewAnimation::SLIDE_LEFT
        : brls::ViewAnimation::FADE;
    brls::Application::pushView(new SettingsScreen([this]() {
        startAsyncScan();
    }), anim);
}

void GameLibraryScreen::updateFooterHints() {
    std::vector<FooterHint> hints;
    hints.push_back({"A", "Öffnen"});
    hints.push_back({"Y", m_searchQuery.empty() ? "Suche" : "Suche ändern"});
    hints.push_back({"X", "Sortieren"});
    hints.push_back({"L", "Aktualisieren"});
    hints.push_back({"R", "Einstellungen"});
    if (!m_searchQuery.empty()) {
        hints.push_back({"B", "Filter löschen"});
    }
    m_footer->setHints(std::move(hints));
}

void GameLibraryScreen::updateSdFreeSpaceLabel() {
    uint64_t freeBytes = 0;
    if (storage::SdStorage::getFreeSpace(nullptr, &freeBytes)) {
        m_sdFreeSpaceText = "SD frei: " + storage::formatByteSize(freeBytes);
    } else {
        m_sdFreeSpaceText = "SD-Status unbekannt";
    }
}

void GameLibraryScreen::layout(NVGcontext* vg, brls::Style* style, brls::FontStash* stash) {
    (void)vg;
    (void)style;
    (void)stash;

    unsigned contentH = (this->height > kHeaderHeight + Footer::kHeight)
        ? (this->height - kHeaderHeight - Footer::kHeight)
        : 0;

    m_scrollView->setBoundaries(this->x, this->y + static_cast<int>(kHeaderHeight), this->width, contentH);
    m_footer->setBoundaries(this->x, this->y + static_cast<int>(this->height - Footer::kHeight),
                            this->width, Footer::kHeight);
}

brls::View* GameLibraryScreen::getDefaultFocus() {
    if (brls::View* f = m_gridView->getDefaultFocus()) return f;
    return this;
}

void GameLibraryScreen::draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
                             brls::Style* style, brls::FrameContext* ctx) {
    (void)style;

    // Poll async scan completion safely on the main UI thread
    applyScanResultsIfReady();

    if (!m_scanning.load() && utilsAreDumpSubsystemsInitialized() && titles::TitleScanner::isGameCardStateUpdated()) {
        startAsyncScan();
    }

    const float fx = static_cast<float>(x);
    const float fy = static_cast<float>(y);
    const float fw = static_cast<float>(width);
    const float fh = static_cast<float>(height);
    const int fontRegular = ctx->fontStash->regular;

    // Screen background
    nvgBeginPath(vg);
    nvgRect(vg, fx, fy, fw, fh);
    nvgFillColor(vg, a(Palette::background()));
    nvgFill(vg);

    // Content area: either game grid, loading state, error state, or empty library message
    if (m_scanning.load()) {
        std::string stageText;
        mutexLock(&m_scanMutex);
        stageText = m_scanStageText;
        mutexUnlock(&m_scanMutex);
        if (stageText.empty()) {
            stageText = "Installierte Base Games, Updates und DLCs werden ermittelt...";
        }

        m_spinnerAngle += 0.11f;
        float cx = fx + fw * 0.5f;
        float cy = fy + static_cast<float>(kHeaderHeight) + (fh - kHeaderHeight - Footer::kHeight) * 0.46f;

        // Animated ring spinner
        nvgBeginPath(vg);
        nvgCircle(vg, cx, cy, 28.0f);
        nvgStrokeColor(vg, a(Palette::border()));
        nvgStrokeWidth(vg, 4.0f);
        nvgStroke(vg);

        nvgBeginPath(vg);
        nvgArc(vg, cx, cy, 28.0f, m_spinnerAngle, m_spinnerAngle + 2.1f, NVG_CW);
        nvgStrokeColor(vg, a(Palette::accentGlow()));
        nvgStrokeWidth(vg, 4.0f);
        nvgLineCap(vg, NVG_ROUND);
        nvgStroke(vg);

        nvgFontFaceId(vg, fontRegular);
        nvgFontSize(vg, 20.0f);
        nvgFillColor(vg, a(Palette::textPrimary()));
        nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgText(vg, cx, cy + 58.0f, "Spielebibliothek wird geladen...", nullptr);

        nvgFontSize(vg, 14.5f);
        nvgFillColor(vg, a(Palette::textSecondary()));
        std::string stageEllip = ellipsizeText(vg, stageText, fw - 120.0f);
        nvgText(vg, cx, cy + 86.0f, stageEllip.c_str(), nullptr);
    } else if (!m_scanError.empty()) {
        float cx = fx + fw * 0.5f;
        float cy = fy + fh * 0.42f;
        nvgFontFaceId(vg, fontRegular);
        nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);

        // Split multi-line error into individual centered lines
        size_t pos = 0;
        int lineIdx = 0;
        while (pos <= m_scanError.size() && lineIdx < 6) {
            size_t nl = m_scanError.find('\n', pos);
            std::string line = (nl == std::string::npos)
                ? m_scanError.substr(pos)
                : m_scanError.substr(pos, nl - pos);

            if (lineIdx == 0) {
                nvgFontSize(vg, 20.0f);
                nvgFillColor(vg, a(Palette::error()));
            } else {
                nvgFontSize(vg, 15.0f);
                nvgFillColor(vg, a(Palette::textSecondary()));
            }
            std::string fitted = ellipsizeText(vg, line, fw - 120.0f);
            nvgText(vg, cx, cy + static_cast<float>(lineIdx) * 28.0f, fitted.c_str(), nullptr);
            ++lineIdx;

            if (nl == std::string::npos) break;
            pos = nl + 1;
        }

        nvgFontSize(vg, 16.0f);
        nvgFillColor(vg, a(Palette::accentGlow()));
        nvgText(vg, cx, cy + static_cast<float>(lineIdx) * 28.0f + 18.0f,
                "Drücke L zum erneuten Laden oder + zum Beenden.", nullptr);
    } else if (m_filteredIndices.empty()) {
        float cx = fx + fw * 0.5f;
        float cy = fy + fh * 0.48f;
        nvgFontFaceId(vg, fontRegular);
        nvgFontSize(vg, 22.0f);
        nvgFillColor(vg, a(Palette::textPrimary()));
        nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        if (!m_searchQuery.empty()) {
            std::string msg = "Keine Spiele für \"" + m_searchQuery + "\" gefunden";
            nvgText(vg, cx, cy - 12.0f, msg.c_str(), nullptr);
            nvgFontSize(vg, 15.5f);
            nvgFillColor(vg, a(Palette::textSecondary()));
            nvgText(vg, cx, cy + 22.0f, "Drücke B zum Zurücksetzen der Suche oder Y für eine neue Suche.", nullptr);
        } else {
            nvgText(vg, cx, cy - 12.0f, "Keine installierten Spiele gefunden", nullptr);
            nvgFontSize(vg, 15.5f);
            nvgFillColor(vg, a(Palette::textSecondary()));
            nvgText(vg, cx, cy + 22.0f, "Lege eine Gamecard ein oder drücke L zum Aktualisieren.", nullptr);
        }
    } else {
        m_scrollView->frame(ctx);
    }

    // Header bar (drawn on top of scrolling content)
    nvgBeginPath(vg);
    nvgRect(vg, fx, fy, fw, static_cast<float>(kHeaderHeight));
    nvgFillColor(vg, a(Palette::headerBg()));
    nvgFill(vg);

    nvgBeginPath(vg);
    nvgRect(vg, fx, fy + static_cast<float>(kHeaderHeight) - 1.0f, fw, 1.0f);
    nvgFillColor(vg, a(Palette::border()));
    nvgFill(vg);

    const float midY = fy + static_cast<float>(kHeaderHeight) * 0.5f;

    // Brand mark pill + title
    NVGpaint badgeGrad = nvgLinearGradient(vg, fx + 34.0f, midY - 17.0f, fx + 70.0f, midY + 17.0f,
                                           a(Palette::accentPrimary()), a(Palette::accentGlow()));
    nvgBeginPath(vg);
    nvgRoundedRect(vg, fx + 34.0f, midY - 17.0f, 36.0f, 34.0f, 9.0f);
    nvgFillPaint(vg, badgeGrad);
    nvgFill(vg);

    nvgFontFaceId(vg, fontRegular);
    nvgFontSize(vg, 15.5f);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgText(vg, fx + 52.0f, midY + 0.5f, "NX", nullptr);

    nvgFontSize(vg, 24.0f);
    nvgFillColor(vg, a(Palette::textPrimary()));
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgText(vg, fx + 82.0f, midY, APP_TITLE, nullptr);

    // Game count chip
    std::string countText = std::to_string(m_filteredIndices.size()) +
                            (m_filteredIndices.size() == 1 ? " Spiel" : " Spiele");
    float chipX = fx + 216.0f;
    chipX += drawPillBadge(vg, chipX, midY - 13.0f, 26.0f, countText,
                           a(Palette::cardElevated()), a(Palette::textSecondary()),
                           fontRegular, 13.5f, 11.0f) + 10.0f;

    if (!m_searchQuery.empty()) {
        std::string searchChip = "Suche: " + ellipsizeText(vg, m_searchQuery, 200.0f);
        chipX += drawPillBadge(vg, chipX, midY - 13.0f, 26.0f, searchChip,
                               a(Palette::accentSoftBg()), a(nvgRGB(199, 210, 254)),
                               fontRegular, 13.5f, 11.0f) + 10.0f;
    }

    // Right side status chips (SD free space, sort mode, optional Applet Mode warning)
    float rightX = fx + fw - 34.0f;

    auto drawRightChip = [&](const std::string& text, NVGcolor bg, NVGcolor fg) {
        nvgFontFaceId(vg, fontRegular);
        nvgFontSize(vg, 13.5f);
        float w = nvgTextBounds(vg, 0, 0, text.c_str(), nullptr, nullptr) + 22.0f;
        rightX -= w;
        drawPillBadge(vg, rightX, midY - 13.0f, 26.0f, text, a(bg), a(fg), fontRegular, 13.5f, 11.0f);
        rightX -= 10.0f;
    };

    drawRightChip(m_sdFreeSpaceText, Palette::cardElevated(), Palette::textSecondary());
    drawRightChip(std::string("Sort: ") + titles::sortModeLabel(m_sortMode), Palette::cardElevated(), Palette::textSecondary());

    if (utilsIsAppletMode()) {
        drawRightChip("Applet-Modus", Palette::warningSoftBg(), Palette::warning());
    }

    // Persistent bottom footer ("Made by zKinqJustin")
    m_footer->frame(ctx);
}

} // namespace nxextract::ui
