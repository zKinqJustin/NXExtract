/*
 * DumpResultScreen.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "ui/screens/DumpResultScreen.hpp"
#include "storage/PathUtils.hpp"
#include "ui/theme/Theme.hpp"

#include <cstddef>

namespace nxextract::ui {

DumpResultScreen::DumpResultScreen(dump::DumpSummary summary) : m_summary(std::move(summary)) {
    m_list = new brls::List();
    m_list->setParent(this);

    auto* backBtn = new brls::ListItem("Zurück zur Spielebibliothek",
                                       "Speicherort: " + m_summary.rootOutputDir);
    backBtn->setValue("Fertig", false, false);
    backBtn->getClickEvent()->subscribe([this](brls::View*) {
        returnToLibrary();
    });
    m_list->addView(backBtn);

    m_list->addView(new brls::Header("EINZELERGEBNISSE", false));

    for (const auto& res : m_summary.results) {
        std::string details;
        if (res.item.wantRomFs) {
            details += "RomFS: " + std::string(dump::dumpStageStatusLabel(res.romFsStatus));
            if (!res.romFsNote.empty()) details += " (" + res.romFsNote + ")";
        }
        if (res.item.wantExeFs) {
            if (!details.empty()) details += "  ·  ";
            details += "ExeFS: " + std::string(dump::dumpStageStatusLabel(res.exeFsStatus));
            if (!res.exeFsNote.empty()) details += " (" + res.exeFsNote + ")";
        }
        if (res.filesWritten > 0) {
            details += "  ·  " + std::to_string(res.filesWritten) + " Dateien (" +
                       storage::formatByteSize(res.bytesWritten) + ")";
        }

        auto* row = new brls::ListItem(res.item.displayName, details, res.outputDir);
        bool faint = (res.overallStatus == dump::DumpStageStatus::Skipped);
        row->setValue(dump::dumpStageStatusLabel(res.overallStatus), faint, false);
        m_list->addView(row);
    }

    for (const auto& ps : m_summary.preSkipped) {
        auto* row = new brls::ListItem(ps.displayName, ps.reason);
        row->setValue("Übersprungen", true, false);
        m_list->addView(row);
    }

    m_footer = new Footer();
    m_footer->setParent(this);
    m_footer->setHints({
        {"A", "Spielebibliothek"},
        {"B", "Zurück"}
    });

    this->registerAction("Zurück", brls::Key::B, [this]() {
        returnToLibrary();
        return true;
    });
}

DumpResultScreen::~DumpResultScreen() {
    delete m_list;
    delete m_footer;
}

void DumpResultScreen::returnToLibrary() {
    if (m_returning) return;
    m_returning = true;

    // Remove any hidden intermediate screens (GameDetailsScreen, DlcSelectionScreen, DumpProgressScreen)
    // directly beneath us so a single balanced popView() fades smoothly back to GameLibraryScreen.
    auto& viewStack = brls::Application::getViewStack();
    auto& focusStack = brls::Application::getFocusStack();

    while (viewStack.size() > 2 && viewStack.back() == this) {
        size_t idx = viewStack.size() - 2;
        brls::View* hiddenView = viewStack[idx];
        viewStack.erase(viewStack.begin() + static_cast<std::ptrdiff_t>(idx));
        if (hiddenView) {
            hiddenView->willDisappear(true);
            delete hiddenView;
        }
    }

    while (focusStack.size() > 1) {
        focusStack.pop_back();
    }

    if (viewStack.size() > 1) {
        brls::Application::popView(brls::ViewAnimation::FADE);
    }
}

void DumpResultScreen::layout(NVGcontext* vg, brls::Style* style, brls::FontStash* stash) {
    (void)vg;
    (void)style;
    (void)stash;

    unsigned listTop = kHeaderHeight + kSummaryHeight;
    unsigned listH = (this->height > listTop + Footer::kHeight)
        ? (this->height - listTop - Footer::kHeight)
        : 0;

    m_list->setBoundaries(this->x + 34, this->y + static_cast<int>(listTop), this->width - 68, listH);
    m_footer->setBoundaries(this->x, this->y + static_cast<int>(this->height - Footer::kHeight),
                            this->width, Footer::kHeight);
}

brls::View* DumpResultScreen::getDefaultFocus() {
    return m_list ? m_list->getDefaultFocus() : this;
}

void DumpResultScreen::draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
                            brls::Style* style, brls::FrameContext* ctx) {
    (void)style;
    const float fx = static_cast<float>(x);
    const float fy = static_cast<float>(y);
    const float fw = static_cast<float>(width);
    const float fh = static_cast<float>(height);
    const int fontRegular = ctx->fontStash->regular;

    nvgBeginPath(vg);
    nvgRect(vg, fx, fy, fw, fh);
    nvgFillColor(vg, a(Palette::background()));
    nvgFill(vg);

    m_list->frame(ctx);

    // Header
    nvgBeginPath(vg);
    nvgRect(vg, fx, fy, fw, static_cast<float>(kHeaderHeight));
    nvgFillColor(vg, a(Palette::headerBg()));
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgRect(vg, fx, fy + static_cast<float>(kHeaderHeight) - 1.0f, fw, 1.0f);
    nvgFillColor(vg, a(Palette::border()));
    nvgFill(vg);

    const float midY = fy + static_cast<float>(kHeaderHeight) * 0.5f;
    nvgFontFaceId(vg, fontRegular);
    nvgFontSize(vg, 22.0f);
    nvgFillColor(vg, a(Palette::textPrimary()));
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgText(vg, fx + 36.0f, midY, "Dump-Ergebnis", nullptr);

    // Summary banner area
    const float bannerAreaY = fy + static_cast<float>(kHeaderHeight);
    nvgBeginPath(vg);
    nvgRect(vg, fx, bannerAreaY, fw, static_cast<float>(kSummaryHeight));
    nvgFillColor(vg, a(Palette::background()));
    nvgFill(vg);

    const float cardX = fx + 34.0f;
    const float cardY = bannerAreaY + 14.0f;
    const float cardW = fw - 68.0f;
    const float cardH = static_cast<float>(kSummaryHeight) - 24.0f;

    NVGcolor accentColor = Palette::success();
    std::string headline = "Dump erfolgreich abgeschlossen";
    if (m_summary.wasCancelled) {
        accentColor = Palette::warning();
        headline = "Dump abgebrochen";
    } else if (m_summary.failedCount > 0 && m_summary.succeededCount == 0) {
        accentColor = Palette::error();
        headline = "Dump fehlgeschlagen";
    } else if (m_summary.failedCount > 0) {
        accentColor = Palette::warning();
        headline = "Dump teilweise abgeschlossen";
    }

    nvgBeginPath(vg);
    nvgRoundedRect(vg, cardX, cardY, cardW, cardH, 14.0f);
    nvgFillColor(vg, a(Palette::cardBg()));
    nvgFill(vg);
    nvgStrokeColor(vg, a(accentColor));
    nvgStrokeWidth(vg, 1.5f);
    nvgStroke(vg);

    // Left accent bar
    nvgBeginPath(vg);
    nvgRoundedRect(vg, cardX + 2.0f, cardY + 14.0f, 5.0f, cardH - 28.0f, 3.0f);
    nvgFillColor(vg, a(accentColor));
    nvgFill(vg);

    const float tx = cardX + 26.0f;
    nvgFontFaceId(vg, fontRegular);
    nvgFontSize(vg, 22.0f);
    nvgFillColor(vg, a(Palette::textPrimary()));
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgText(vg, tx, cardY + 30.0f, (headline + "  ·  " + ellipsizeText(vg, m_summary.gameName, cardW - 420.0f)).c_str(), nullptr);

    std::string pathLine = "Ziel: " + m_summary.rootOutputDir +
                           "   ·   " + std::to_string(m_summary.totalFilesWritten) + " Dateien (" +
                           storage::formatByteSize(m_summary.totalBytesWritten) + ")   ·   Dauer: " +
                           storage::formatDuration(m_summary.elapsedSeconds);
    nvgFontSize(vg, 14.5f);
    nvgFillColor(vg, a(Palette::textSecondary()));
    nvgText(vg, tx, cardY + 62.0f, ellipsizeText(vg, pathLine, cardW - 48.0f).c_str(), nullptr);

    // Compact summary pills: Base / Update / DLCs / Overall counts
    float px = tx;
    const float py = cardY + 92.0f;
    px += drawPillBadge(vg, px, py, 26.0f,
                        "Erfolgreich: " + std::to_string(m_summary.succeededCount),
                        a(Palette::successSoftBg()), a(Palette::success()), fontRegular, 13.0f, 11.0f) + 10.0f;
    px += drawPillBadge(vg, px, py, 26.0f,
                        "Übersprungen: " + std::to_string(m_summary.skippedCount),
                        a(Palette::cardElevated()), a(Palette::textSecondary()), fontRegular, 13.0f, 11.0f) + 10.0f;
    if (m_summary.failedCount > 0) {
        px += drawPillBadge(vg, px, py, 26.0f,
                            "Fehler: " + std::to_string(m_summary.failedCount),
                            a(Palette::errorSoftBg()), a(Palette::error()), fontRegular, 13.0f, 11.0f) + 10.0f;
    }
    if (m_summary.cancelledCount > 0) {
        px += drawPillBadge(vg, px, py, 26.0f,
                            "Abgebrochen: " + std::to_string(m_summary.cancelledCount),
                            a(Palette::warningSoftBg()), a(Palette::warning()), fontRegular, 13.0f, 11.0f) + 10.0f;
    }

    if (m_summary.mode == dump::DumpMode::CompleteDump) {
        std::string breakdown = "Base: " + m_summary.baseSummaryNote +
                                "  |  Update: " + m_summary.updateSummaryNote +
                                "  |  DLCs: " + std::to_string(m_summary.dlcSucceeded) + " OK";
        if (m_summary.dlcFailed > 0) breakdown += ", " + std::to_string(m_summary.dlcFailed) + " Fehler";
        drawPillBadge(vg, px, py, 26.0f, breakdown,
                      a(Palette::accentSoftBg()), a(nvgRGB(199, 210, 254)), fontRegular, 12.5f, 11.0f);
    }

    m_footer->frame(ctx);
}

} // namespace nxextract::ui
