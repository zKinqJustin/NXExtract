/*
 * ProgressPanel.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "ui/components/ProgressPanel.hpp"
#include "storage/PathUtils.hpp"
#include "ui/theme/Theme.hpp"

#include <algorithm>
#include <cstdio>

namespace nxextract::ui {

ProgressPanel::ProgressPanel() {
    this->setHeight(270);
}

void ProgressPanel::updateSnapshot(const dump::DumpProgressSnapshot& snapshot) {
    m_snapshot = snapshot;
}

void ProgressPanel::draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
                         brls::Style* style, brls::FrameContext* ctx) {
    (void)style;
    const float fx = static_cast<float>(x);
    const float fy = static_cast<float>(y);
    const float fw = static_cast<float>(width);
    const float fh = static_cast<float>(height);
    const int fontRegular = ctx->fontStash->regular;

    m_shimmerPhase += 0.02f;
    if (m_shimmerPhase > 1.0f) m_shimmerPhase -= 1.0f;

    // Panel card
    nvgBeginPath(vg);
    nvgRoundedRect(vg, fx, fy, fw, fh, 14.0f);
    nvgFillColor(vg, a(Palette::cardBg()));
    nvgFill(vg);
    nvgStrokeColor(vg, a(Palette::border()));
    nvgStrokeWidth(vg, 1.0f);
    nvgStroke(vg);

    const float pad = 26.0f;
    const float innerW = fw - pad * 2.0f;

    // Status pill color
    NVGcolor statusBg = Palette::accentSoftBg();
    NVGcolor statusFg = nvgRGB(165, 180, 252);
    if (m_snapshot.phase == dump::DumpPhase::Completed) {
        statusBg = Palette::successSoftBg();
        statusFg = Palette::success();
    } else if (m_snapshot.phase == dump::DumpPhase::Cancelled) {
        statusBg = Palette::warningSoftBg();
        statusFg = Palette::warning();
    } else if (m_snapshot.phase == dump::DumpPhase::Error) {
        statusBg = Palette::errorSoftBg();
        statusFg = Palette::error();
    }

    // Top row: Game name + content/area on left, status badge on right
    nvgFontFaceId(vg, fontRegular);
    nvgFontSize(vg, 22.0f);
    nvgFillColor(vg, a(Palette::textPrimary()));
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    std::string titleText = ellipsizeText(vg, m_snapshot.gameName, innerW - 280.0f);
    nvgText(vg, fx + pad, fy + pad + 12.0f, titleText.c_str(), nullptr);

    // Status badge aligned right
    std::string statusLabel = !m_snapshot.statusText.empty()
        ? m_snapshot.statusText
        : std::string(dump::dumpPhaseLabel(m_snapshot.phase));
    nvgFontSize(vg, 14.0f);
    float statusTextW = nvgTextBounds(vg, 0, 0, statusLabel.c_str(), nullptr, nullptr);
    float statusPillW = statusTextW + 24.0f;
    drawPillBadge(vg, fx + fw - pad - statusPillW, fy + pad, 28.0f,
                  statusLabel, a(statusBg), a(statusFg), fontRegular, 14.0f, 12.0f);

    // Subtitle: Content type + Area (RomFS / ExeFS) + item counter
    std::string subLine = m_snapshot.currentContentLabel;
    if (!m_snapshot.currentAreaLabel.empty()) {
        if (!subLine.empty()) subLine += "  ·  ";
        subLine += m_snapshot.currentAreaLabel;
    }
    if (m_snapshot.totalItems > 1) {
        subLine += "  (" + std::to_string(std::min(m_snapshot.currentItemIndex + 1, m_snapshot.totalItems)) +
                   "/" + std::to_string(m_snapshot.totalItems) + ")";
    }
    nvgFontSize(vg, 16.0f);
    nvgFillColor(vg, a(Palette::textSecondary()));
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgText(vg, fx + pad, fy + pad + 44.0f, ellipsizeText(vg, subLine, innerW).c_str(), nullptr);

    // Progress bar
    const float barY = fy + pad + 78.0f;
    const float barH = 18.0f;
    nvgBeginPath(vg);
    nvgRoundedRect(vg, fx + pad, barY, innerW, barH, barH * 0.5f);
    nvgFillColor(vg, a(nvgRGB(30, 35, 48)));
    nvgFill(vg);

    double fraction = 0.0;
    bool indeterminate = !m_snapshot.hasKnownTotalSize &&
                         (m_snapshot.phase == dump::DumpPhase::Initializing ||
                          m_snapshot.phase == dump::DumpPhase::Analyzing);

    if (m_snapshot.hasKnownTotalSize && m_snapshot.totalBytesExpected > 0) {
        fraction = std::clamp(
            static_cast<double>(m_snapshot.totalBytesWritten) / static_cast<double>(m_snapshot.totalBytesExpected),
            0.0, 1.0);
    } else if (m_snapshot.phase == dump::DumpPhase::Completed) {
        fraction = 1.0;
    }

    if (indeterminate) {
        float segW = innerW * 0.28f;
        float segX = fx + pad + (innerW - segW) * m_shimmerPhase;
        NVGpaint barGrad = nvgLinearGradient(vg, segX, barY, segX + segW, barY,
                                             a(Palette::accentPrimary()), a(Palette::accentGlow()));
        nvgBeginPath(vg);
        nvgRoundedRect(vg, segX, barY, segW, barH, barH * 0.5f);
        nvgFillPaint(vg, barGrad);
        nvgFill(vg);
    } else if (fraction > 0.0) {
        float fillW = std::max(barH, static_cast<float>(innerW * fraction));
        NVGpaint barGrad = nvgLinearGradient(vg, fx + pad, barY, fx + pad + fillW, barY,
                                             a(Palette::accentPrimary()), a(Palette::accentGlow()));
        nvgBeginPath(vg);
        nvgRoundedRect(vg, fx + pad, barY, fillW, barH, barH * 0.5f);
        nvgFillPaint(vg, barGrad);
        nvgFill(vg);
    }

    // Metrics row (4 columns)
    const float statsY = barY + 46.0f;
    const float colW = innerW / 4.0f;

    char pctBuf[24];
    if (m_snapshot.hasKnownTotalSize) {
        std::snprintf(pctBuf, sizeof(pctBuf), "%.1f %%", fraction * 100.0);
    } else {
        std::snprintf(pctBuf, sizeof(pctBuf), "--");
    }

    std::string writtenStr = storage::formatByteSize(m_snapshot.totalBytesWritten);
    if (m_snapshot.hasKnownTotalSize) {
        writtenStr += " / " + storage::formatByteSize(m_snapshot.totalBytesExpected);
    }

    char speedBuf[32];
    if (m_snapshot.bytesPerSecond >= 1024.0 * 1024.0) {
        std::snprintf(speedBuf, sizeof(speedBuf), "%.1f MiB/s", m_snapshot.bytesPerSecond / (1024.0 * 1024.0));
    } else if (m_snapshot.bytesPerSecond >= 1024.0) {
        std::snprintf(speedBuf, sizeof(speedBuf), "%.0f KiB/s", m_snapshot.bytesPerSecond / 1024.0);
    } else {
        std::snprintf(speedBuf, sizeof(speedBuf), "--");
    }

    std::string timeStr = storage::formatDuration(m_snapshot.elapsedSeconds);
    if (m_snapshot.hasEta) {
        timeStr += "  (Rest ~" + storage::formatDuration(m_snapshot.estimatedRemainingSeconds) + ")";
    }

    auto drawStat = [&](int col, const char* label, const std::string& val) {
        float sx = fx + pad + colW * static_cast<float>(col);
        nvgFontFaceId(vg, fontRegular);
        nvgFontSize(vg, 13.0f);
        nvgFillColor(vg, a(Palette::textMuted()));
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgText(vg, sx, statsY, label, nullptr);

        nvgFontSize(vg, 16.5f);
        nvgFillColor(vg, a(Palette::textPrimary()));
        nvgText(vg, sx, statsY + 24.0f, ellipsizeText(vg, val, colW - 14.0f).c_str(), nullptr);
    };

    drawStat(0, "FORTSCHRITT", pctBuf);
    drawStat(1, "DATENMENGE", writtenStr);
    drawStat(2, "GESCHWINDIGKEIT", speedBuf);
    drawStat(3, "ZEIT", timeStr);

    // Current file path footer inside panel
    const float fileY = fy + fh - 30.0f;
    nvgBeginPath(vg);
    nvgRect(vg, fx + pad, fileY - 22.0f, innerW, 1.0f);
    nvgFillColor(vg, a(Palette::borderSubtle()));
    nvgFill(vg);

    nvgFontFaceId(vg, fontRegular);
    nvgFontSize(vg, 13.5f);
    nvgFillColor(vg, a(Palette::textSecondary()));
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    std::string fileLabel = m_snapshot.currentFile.empty()
        ? "Bereit"
        : ("Aktuelle Datei: " + m_snapshot.currentFile);
    nvgText(vg, fx + pad, fileY, ellipsizeText(vg, fileLabel, innerW).c_str(), nullptr);
}

} // namespace nxextract::ui
