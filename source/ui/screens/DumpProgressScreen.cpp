/*
 * DumpProgressScreen.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "ui/screens/DumpProgressScreen.hpp"
#include "app/AppSettings.hpp"
#include "ui/screens/DumpResultScreen.hpp"
#include "ui/theme/Theme.hpp"

#include <algorithm>

namespace nxextract::ui {

DumpProgressScreen::DumpProgressScreen(dump::DumpPlan plan, dump::ConflictPolicy policy)
    : m_plan(std::move(plan)), m_manager(std::make_unique<dump::DumpManager>()) {
    m_progressPanel = new ProgressPanel();
    m_progressPanel->setParent(this);

    m_footer = new Footer();
    m_footer->setParent(this);
    m_footer->setHints({
        {"B", "Abbrechen"}
    });

    this->registerAction("Abbrechen", brls::Key::B, [this]() {
        if (!m_transitioned && !m_cancelDialogOpen && m_manager && m_manager->isRunning()) {
            promptCancel();
        }
        return true;
    });

    // Start real dump worker thread
    m_manager->start(m_plan, policy);
}

DumpProgressScreen::~DumpProgressScreen() {
    if (m_manager) {
        m_manager->requestCancel();
        m_manager->join();
    }
    delete m_progressPanel;
    delete m_footer;
}

void DumpProgressScreen::promptCancel() {
    if (!app::AppSettings::confirmDialogs()) {
        if (m_manager) m_manager->requestCancel();
        brls::Application::notify("Abbruch angefordert...");
        return;
    }

    m_cancelDialogOpen = true;
    auto* dlg = new brls::Dialog(
        "Laufenden Dump wirklich abbrechen?\n\n"
        "Temporäre Dateien dieses Vorgangs werden bereinigt.\n"
        "Bereits abgeschlossene Dumps bleiben unverändert erhalten.");
    dlg->addButton("Weiterlaufen lassen", [this, dlg](brls::View*) {
        dlg->close([this]() {
            m_cancelDialogOpen = false;
        });
    });
    dlg->addButton("Ja, abbrechen", [this, dlg](brls::View*) {
        if (m_manager) m_manager->requestCancel();
        brls::Application::notify("Dump wird kontrolliert abgebrochen...");
        dlg->close([this]() {
            m_cancelDialogOpen = false;
        });
    });
    dlg->registerAction("Zurück", brls::Key::B, [this, dlg]() {
        dlg->close([this]() {
            m_cancelDialogOpen = false;
        });
        return true;
    });
    dlg->open();
}

void DumpProgressScreen::transitionToResults() {
    if (m_transitioned || !m_manager) return;
    m_transitioned = true;
    m_manager->join();
    dump::DumpSummary summary = m_manager->getSummary();
    // Push DumpResultScreen cleanly instead of swapView() to preserve Borealis
    // focusStack and blockInputsTokens balance; DumpResultScreen::returnToLibrary()
    // cleans up intermediate hidden screens in one smooth fade back to GameLibraryScreen.
    brls::Application::pushView(new DumpResultScreen(std::move(summary)), brls::ViewAnimation::FADE);
}

void DumpProgressScreen::layout(NVGcontext* vg, brls::Style* style, brls::FontStash* stash) {
    (void)vg;
    (void)style;
    (void)stash;

    m_progressPanel->setBoundaries(this->x + 36, this->y + static_cast<int>(kHeaderHeight + 22),
                                   this->width - 72, 270);
    m_footer->setBoundaries(this->x, this->y + static_cast<int>(this->height - Footer::kHeight),
                            this->width, Footer::kHeight);
}

void DumpProgressScreen::draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
                              brls::Style* style, brls::FrameContext* ctx) {
    (void)style;

    dump::DumpProgressSnapshot snap = m_manager ? m_manager->getProgressSnapshot() : dump::DumpProgressSnapshot{};
    m_progressPanel->updateSnapshot(snap);

    const float fx = static_cast<float>(x);
    const float fy = static_cast<float>(y);
    const float fw = static_cast<float>(width);
    const float fh = static_cast<float>(height);
    const int fontRegular = ctx->fontStash->regular;

    // Background
    nvgBeginPath(vg);
    nvgRect(vg, fx, fy, fw, fh);
    nvgFillColor(vg, a(Palette::background()));
    nvgFill(vg);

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
    std::string headerTitle = std::string("Dump läuft · ") + dump::dumpModeLabel(m_plan.mode);
    nvgText(vg, fx + 36.0f, midY, headerTitle.c_str(), nullptr);

    // Progress panel
    m_progressPanel->frame(ctx);

    // Per-item checklist card below progress panel
    const float listX = fx + 36.0f;
    const float listY = fy + static_cast<float>(kHeaderHeight) + 310.0f;
    const float listW = fw - 72.0f;
    const float listH = fh - static_cast<float>(kHeaderHeight) - 310.0f - static_cast<float>(Footer::kHeight) - 18.0f;

    if (listH > 80.0f) {
        nvgBeginPath(vg);
        nvgRoundedRect(vg, listX, listY, listW, listH, 14.0f);
        nvgFillColor(vg, a(Palette::cardBg()));
        nvgFill(vg);
        nvgStrokeColor(vg, a(Palette::border()));
        nvgStrokeWidth(vg, 1.0f);
        nvgStroke(vg);

        nvgFontFaceId(vg, fontRegular);
        nvgFontSize(vg, 13.5f);
        nvgFillColor(vg, a(Palette::textMuted()));
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgText(vg, listX + 22.0f, listY + 24.0f, "VERARBEITUNGSÜBERSICHT", nullptr);

        // Display visible rows centered around current item
        const float rowH = 34.0f;
        size_t maxVisible = static_cast<size_t>(std::max(1.0f, (listH - 46.0f) / rowH));
        size_t totalRows = m_plan.items.size() + m_plan.preSkipped.size();
        size_t startIdx = 0;
        if (snap.currentItemIndex + 2 > maxVisible && m_plan.items.size() > maxVisible) {
            startIdx = std::min(snap.currentItemIndex + 2 - maxVisible, m_plan.items.size() - maxVisible);
        }

        float ry = listY + 52.0f;
        size_t drawn = 0;
        for (size_t i = startIdx; i < m_plan.items.size() && drawn < maxVisible; ++i, ++drawn) {
            dump::DumpStageStatus st = (i < snap.itemStatuses.size())
                ? snap.itemStatuses[i]
                : dump::DumpStageStatus::Pending;

            NVGcolor dotColor = Palette::textMuted();
            if (st == dump::DumpStageStatus::Running) dotColor = Palette::accentGlow();
            else if (st == dump::DumpStageStatus::Succeeded) dotColor = Palette::success();
            else if (st == dump::DumpStageStatus::Skipped || st == dump::DumpStageStatus::Cancelled) dotColor = Palette::warning();
            else if (st == dump::DumpStageStatus::Failed) dotColor = Palette::error();

            nvgBeginPath(vg);
            nvgCircle(vg, listX + 28.0f, ry, 5.0f);
            nvgFillColor(vg, a(dotColor));
            nvgFill(vg);

            nvgFontFaceId(vg, fontRegular);
            nvgFontSize(vg, 15.5f);
            nvgFillColor(vg, a(st == dump::DumpStageStatus::Running ? Palette::textPrimary() : Palette::textSecondary()));
            nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
            nvgText(vg, listX + 44.0f, ry, ellipsizeText(vg, m_plan.items[i].displayName, listW - 260.0f).c_str(), nullptr);

            nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
            nvgFillColor(vg, a(dotColor));
            nvgText(vg, listX + listW - 22.0f, ry, dump::dumpStageStatusLabel(st), nullptr);

            ry += rowH;
        }

        // Also show pre-skipped missing contents transparently (e.g., Update not installed)
        for (size_t i = 0; i < m_plan.preSkipped.size() && drawn < maxVisible; ++i, ++drawn) {
            nvgBeginPath(vg);
            nvgCircle(vg, listX + 28.0f, ry, 4.5f);
            nvgFillColor(vg, a(Palette::textMuted()));
            nvgFill(vg);

            nvgFontFaceId(vg, fontRegular);
            nvgFontSize(vg, 15.0f);
            nvgFillColor(vg, a(Palette::textMuted()));
            nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
            nvgText(vg, listX + 44.0f, ry, m_plan.preSkipped[i].displayName.c_str(), nullptr);

            nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
            nvgText(vg, listX + listW - 22.0f, ry, m_plan.preSkipped[i].reason.c_str(), nullptr);

            ry += rowH;
        }

        (void)totalRows;
    }

    // Persistent Footer
    m_footer->frame(ctx);

    // Transition to result screen only once the worker finished AND this screen
    // is the topmost view on the stack (never while a modal Dialog is still closing!)
    const auto& viewStack = brls::Application::getViewStack();
    bool isTopView = (!viewStack.empty() && viewStack.back() == this);
    if (!m_transitioned && !m_cancelDialogOpen && isTopView && m_manager && m_manager->isFinished()) {
        transitionToResults();
    }
}

} // namespace nxextract::ui
