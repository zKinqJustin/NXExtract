/*
 * DlcSelectionScreen.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "ui/screens/DlcSelectionScreen.hpp"
#include "app/AppSettings.hpp"
#include "storage/PathUtils.hpp"
#include "ui/theme/Theme.hpp"

namespace nxextract::ui {

DlcSelectionScreen::DlcSelectionScreen(const titles::GameEntry* game,
                                       const std::vector<uint64_t>& initialSelection,
                                       std::function<void(std::vector<uint64_t>)> onConfirm)
    : m_game(game),
      m_onConfirm(std::move(onConfirm)),
      m_selectedIds(initialSelection.begin(), initialSelection.end()) {
    m_list = new brls::List();
    m_list->setParent(this);

    m_startItem = new brls::ListItem("Ausgewählte DLCs jetzt dumpen",
                                     "Jeder DLC wird in einem eigenen Ordner unter /NXExtract/<Spiel>/DLC/ gespeichert.");
    m_startItem->getClickEvent()->subscribe([this](brls::View*) {
        confirmSelection();
    });
    m_list->addView(m_startItem);

    m_list->addView(new brls::Header("ERKANNTE DLCS", false));

    if (m_game) {
        for (const auto& dlc : m_game->dlcs) {
            bool isSelected = m_selectedIds.count(dlc.titleId) > 0;

            std::string desc = "Titel-ID: " + storage::formatTitleId(dlc.titleId) +
                               "  ·  v" + std::to_string(dlc.versionValue);
            if (dlc.hasDataPatch) {
                desc += " (+ Patch v" + std::to_string(dlc.patchVersionValue) + ")";
            }
            desc += "  ·  " + storage::formatByteSize(dlc.totalSize);
            desc += "  ·  " + std::string(titles::storageOriginLabel(dlc.storage));

            std::string fsInfo;
            if (dlc.hasRomFs && dlc.hasExeFs) fsInfo = "RomFS + ExeFS";
            else if (dlc.hasRomFs) fsInfo = "RomFS";
            else if (dlc.hasExeFs) fsInfo = "ExeFS";
            else fsInfo = "Keine unterstützten FS-Sektionen";
            desc += "  ·  " + fsInfo;

            auto* toggle = new brls::ToggleListItem(dlc.displayName, isSelected, desc, "Ausgewählt", "Überspringen");
            uint64_t tid = dlc.titleId;
            toggle->getClickEvent()->subscribe([this, tid, toggle](brls::View*) {
                if (toggle->getToggleState()) {
                    m_selectedIds.insert(tid);
                } else {
                    m_selectedIds.erase(tid);
                }
                updateStartButtonLabel();
            });
            m_dlcItems.push_back({tid, toggle});
            m_list->addView(toggle);
        }
    }

    updateStartButtonLabel();

    m_footer = new Footer();
    m_footer->setParent(this);
    m_footer->setHints({
        {"A", "Umschalten"},
        {"X", "Alle umschalten"},
        {"Y", "Dump starten"},
        {"B", "Zurück"}
    });

    this->registerAction("Alle umschalten", brls::Key::X, [this]() {
        toggleAll();
        return true;
    });

    this->registerAction("Dump starten", brls::Key::Y, [this]() {
        confirmSelection();
        return true;
    });

    this->registerAction("Zurück", brls::Key::B, []() {
        brls::ViewAnimation anim = app::AppSettings::uiAnimations()
            ? brls::ViewAnimation::SLIDE_RIGHT
            : brls::ViewAnimation::FADE;
        brls::Application::popView(anim);
        return true;
    });
}

DlcSelectionScreen::~DlcSelectionScreen() {
    delete m_list;
    delete m_footer;
}

void DlcSelectionScreen::toggleAll() {
    bool selectAll = (m_selectedIds.size() < m_dlcItems.size());
    m_selectedIds.clear();
    for (auto& [tid, item] : m_dlcItems) {
        item->setToggleState(selectAll);
        if (selectAll) m_selectedIds.insert(tid);
    }
    updateStartButtonLabel();
}

void DlcSelectionScreen::updateStartButtonLabel() {
    if (!m_startItem) return;
    size_t n = m_selectedIds.size();
    m_startItem->setValue(std::to_string(n) + " / " + std::to_string(m_dlcItems.size()) + " gewählt", n == 0, false);
}

void DlcSelectionScreen::confirmSelection() {
    if (m_selectedIds.empty()) {
        brls::Application::notify("Bitte mindestens einen DLC auswählen.");
        return;
    }

    std::vector<uint64_t> ordered;
    ordered.reserve(m_selectedIds.size());
    for (const auto& [tid, item] : m_dlcItems) {
        (void)item;
        if (m_selectedIds.count(tid) > 0) ordered.push_back(tid);
    }

    auto cb = m_onConfirm;
    brls::Application::popView(brls::ViewAnimation::FADE, [cb = std::move(cb), ordered = std::move(ordered)]() mutable {
        if (cb) cb(std::move(ordered));
    });
}

void DlcSelectionScreen::layout(NVGcontext* vg, brls::Style* style, brls::FontStash* stash) {
    (void)vg;
    (void)style;
    (void)stash;

    unsigned listH = (this->height > kHeaderHeight + Footer::kHeight + 16)
        ? (this->height - kHeaderHeight - Footer::kHeight - 16)
        : 0;
    m_list->setBoundaries(this->x + 34, this->y + static_cast<int>(kHeaderHeight + 8), this->width - 68, listH);
    m_footer->setBoundaries(this->x, this->y + static_cast<int>(this->height - Footer::kHeight),
                            this->width, Footer::kHeight);
}

brls::View* DlcSelectionScreen::getDefaultFocus() {
    return m_list ? m_list->getDefaultFocus() : this;
}

void DlcSelectionScreen::draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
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

    // Header bar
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
    std::string hdr = "DLC-Auswahl" + (m_game ? (" · " + m_game->name) : "");
    nvgText(vg, fx + 36.0f, midY, ellipsizeText(vg, hdr, fw - 260.0f).c_str(), nullptr);

    std::string selPill = std::to_string(m_selectedIds.size()) + " / " + std::to_string(m_dlcItems.size()) + " gewählt";
    nvgFontSize(vg, 13.5f);
    float w = nvgTextBounds(vg, 0, 0, selPill.c_str(), nullptr, nullptr) + 24.0f;
    drawPillBadge(vg, fx + fw - 36.0f - w, midY - 13.0f, 26.0f, selPill,
                  a(Palette::dlcVioletSoftBg()), a(Palette::dlcViolet()), fontRegular, 13.5f, 12.0f);

    m_footer->frame(ctx);
}

} // namespace nxextract::ui
