/*
 * GameDetailsScreen.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "ui/screens/GameDetailsScreen.hpp"
#include "app/AppSettings.hpp"
#include "dump/DumpJob.hpp"
#include "dump/DumpManager.hpp"
#include "storage/PathUtils.hpp"
#include "titles/TitleScanner.hpp"
#include "ui/screens/DlcSelectionScreen.hpp"
#include "ui/screens/DumpProgressScreen.hpp"
#include "ui/theme/Theme.hpp"

namespace nxextract::ui {

GameDetailsScreen::GameDetailsScreen(titles::GameEntry* game, bool disambiguateFolder)
    : m_game(game), m_disambiguateFolder(disambiguateFolder) {
    m_areas.romFs = app::AppSettings::defaultRomFs();
    m_areas.exeFs = app::AppSettings::defaultExeFs();

    if (m_game) {
        // Probe exact NCA sections (RomFS / ExeFS / Sparse) and NACP display version on open
        titles::TitleScanner::probeGameContentSections(*m_game);
        for (const auto& dlc : m_game->dlcs) {
            m_selectedDlcIds.push_back(dlc.titleId);
        }
    }

    m_list = new brls::List();
    m_list->setParent(this);
    buildOptionsList();

    m_footer = new Footer();
    m_footer->setParent(this);
    m_footer->setHints({
        {"A", "Auswählen"},
        {"B", "Zurück"}
    });

    this->registerAction("Zurück", brls::Key::B, []() {
        brls::ViewAnimation anim = app::AppSettings::uiAnimations()
            ? brls::ViewAnimation::SLIDE_RIGHT
            : brls::ViewAnimation::FADE;
        brls::Application::popView(anim);
        return true;
    });
}

GameDetailsScreen::~GameDetailsScreen() {
    if (m_coverImage >= 0 && m_vgOwner) {
        nvgDeleteImage(m_vgOwner, m_coverImage);
        m_coverImage = -1;
    }
    delete m_list;
    delete m_footer;
}

void GameDetailsScreen::buildOptionsList() {
    if (!m_game) return;

    // Section 1: Filesystem areas (RomFS / ExeFS)
    m_list->addView(new brls::Header("DATEISYSTEMBEREICHE", false));

    m_romFsToggle = new brls::ToggleListItem(
        "RomFS extrahieren",
        m_areas.romFs,
        "Spieldaten, Assets, Modelle, Audio und Texte (sofern im Inhalt vorhanden).",
        "Aktiv",
        "Aus");
    m_romFsToggle->getClickEvent()->subscribe([this](brls::View*) {
        m_areas.romFs = m_romFsToggle->getToggleState();
    });
    m_list->addView(m_romFsToggle);

    m_exeFsToggle = new brls::ToggleListItem(
        "ExeFS extrahieren",
        m_areas.exeFs,
        "Ausführbare Programmdateien (main, rtld, sdk, main.npdm – sofern vorhanden).",
        "Aktiv",
        "Aus");
    m_exeFsToggle->getClickEvent()->subscribe([this](brls::View*) {
        m_areas.exeFs = m_exeFsToggle->getToggleState();
    });
    m_list->addView(m_exeFsToggle);

    // Section 2: Dump Modes (only actually installed & available contents are selectable)
    m_list->addView(new brls::Header("INHALTE EXTRAHIEREN", false));

    // A. Base Game
    if (m_game->base.available) {
        std::string desc = "Speicherort: " + std::string(titles::storageOriginLabel(m_game->base.storage)) +
                           "  ·  Größe: " + storage::formatByteSize(m_game->base.totalSize);
        if (m_game->base.hasSparseBase) {
            desc += "  ·  Hinweis: Sparse-NCA erkannt (für vollständiges RomFS bitte Update dumpen)";
        }
        auto* baseItem = new brls::ListItem("Nur Base Game dumpen", desc, "Ziel: /NXExtract/.../Base/");
        baseItem->setValue(m_game->base.displayVersion.empty()
                               ? ("v" + std::to_string(m_game->base.versionValue))
                               : ("v" + m_game->base.displayVersion),
                           false, false);
        baseItem->getClickEvent()->subscribe([this](brls::View*) {
            handleStartDump(dump::DumpMode::BaseOnly, {});
        });
        m_list->addView(baseItem);
    }

    // B. Update
    if (m_game->update.available) {
        std::string desc = "Speicherort: " + std::string(titles::storageOriginLabel(m_game->update.storage)) +
                           "  ·  Größe: " + storage::formatByteSize(m_game->update.totalSize);
        auto* updItem = new brls::ListItem("Nur Update dumpen", desc, "Ziel: /NXExtract/.../Update/");
        updItem->setValue(m_game->update.displayVersion.empty()
                              ? ("v" + std::to_string(m_game->update.versionValue))
                              : ("v" + m_game->update.displayVersion),
                          false, false);
        updItem->getClickEvent()->subscribe([this](brls::View*) {
            handleStartDump(dump::DumpMode::UpdateOnly, {});
        });
        m_list->addView(updItem);
    }

    // C. DLC Selection
    if (!m_game->dlcs.empty()) {
        std::string sub = std::to_string(m_game->dlcs.size()) +
                          (m_game->dlcs.size() == 1 ? " DLC erkannt" : " DLCs erkannt") +
                          "  ·  Einzel- oder Mehrfachauswahl";
        auto* dlcItem = new brls::ListItem(
            "Nur DLCs auswählen & dumpen",
            "Jeder ausgewählte DLC wird sauber in einem eigenen Ordner unter /DLC/ abgelegt.",
            sub);
        dlcItem->setValue(std::to_string(m_game->dlcs.size()) + " verfügbar", false, false);
        dlcItem->getClickEvent()->subscribe([this](brls::View*) {
            if (!m_areas.any()) {
                brls::Application::notify("Bitte mindestens RomFS oder ExeFS aktivieren.");
                return;
            }
            brls::ViewAnimation anim = app::AppSettings::uiAnimations()
                ? brls::ViewAnimation::SLIDE_LEFT
                : brls::ViewAnimation::FADE;
            brls::Application::pushView(
                new DlcSelectionScreen(m_game, m_selectedDlcIds,
                                       [this](std::vector<uint64_t> chosenIds) {
                                           m_selectedDlcIds = std::move(chosenIds);
                                           handleStartDump(dump::DumpMode::DlcSelection, m_selectedDlcIds);
                                       }),
                anim);
        });
        m_list->addView(dlcItem);
    }

    // D. Complete Dump (Base + Update + all DLCs sequentially)
    {
        std::string parts;
        if (m_game->base.available) parts += "Base Game";
        if (m_game->update.available) {
            if (!parts.empty()) parts += " + ";
            parts += "Update";
        }
        if (!m_game->dlcs.empty()) {
            if (!parts.empty()) parts += " + ";
            parts += std::to_string(m_game->dlcs.size()) + " DLC" + (m_game->dlcs.size() == 1 ? "" : "s");
        }
        std::string desc = "Extrahiert automatisch alle installierten Inhalte nacheinander. "
                           "Nicht installierte Bestandteile werden transparent übersprungen.";
        auto* fullItem = new brls::ListItem("Komplett-Dump starten", desc, parts);
        fullItem->setValue("Alle Inhalte", false, false);
        fullItem->getClickEvent()->subscribe([this](brls::View*) {
            handleStartDump(dump::DumpMode::CompleteDump, {});
        });
        m_list->addView(fullItem);
    }
}

void GameDetailsScreen::handleStartDump(dump::DumpMode mode, const std::vector<uint64_t>& selectedDlcs) {
    if (!m_game) return;
    if (!m_areas.any()) {
        brls::Application::notify("Bitte mindestens RomFS oder ExeFS auswählen.");
        return;
    }

    dump::DumpPlan plan = dump::buildDumpPlan(
        *m_game, mode, m_areas, selectedDlcs, NXEXTRACT_DUMP_ROOT, m_disambiguateFolder);

    if (!plan.valid) {
        auto* errDlg = new brls::Dialog(plan.validationError);
        errDlg->addButton("OK", [errDlg](brls::View*) { errDlg->close(); });
        errDlg->open();
        return;
    }

    launchWithConflictCheck(std::move(plan));
}

void GameDetailsScreen::launchWithConflictCheck(dump::DumpPlan plan) {
    std::string conflictPath;
    if (dump::DumpManager::hasExistingTargetConflict(plan, &conflictPath)) {
        std::string msg = "Ein Zielordner existiert bereits auf der SD-Karte:\n" + conflictPath +
                          "\n\nWie soll NXExtract fortfahren?";
        auto* dlg = new brls::Dialog(msg);
        dlg->addButton("Neuen Ordner", [this, plan, dlg](brls::View*) mutable {
            dlg->close([this, plan = std::move(plan)]() mutable {
                pushProgressScreen(std::move(plan), dump::ConflictPolicy::CreateUnique);
            });
        });
        dlg->addButton("Überschreiben", [this, plan, dlg](brls::View*) mutable {
            dlg->close([this, plan = std::move(plan)]() mutable {
                if (app::AppSettings::confirmDialogs()) {
                    auto* confirm = new brls::Dialog(
                        "Vorhandenen Dump wirklich überschreiben?\n"
                        "Die neuen Dateien werden erst nach vollständiger Prüfung ersetzt.");
                    confirm->addButton("Abbrechen", [confirm](brls::View*) { confirm->close(); });
                    confirm->addButton("Ja, überschreiben", [this, plan = std::move(plan), confirm](brls::View*) mutable {
                        confirm->close([this, plan = std::move(plan)]() mutable {
                            pushProgressScreen(std::move(plan), dump::ConflictPolicy::Overwrite);
                        });
                    });
                    confirm->open();
                } else {
                    pushProgressScreen(std::move(plan), dump::ConflictPolicy::Overwrite);
                }
            });
        });
        dlg->addButton("Abbrechen", [dlg](brls::View*) { dlg->close(); });
        dlg->open();
        return;
    }

    pushProgressScreen(std::move(plan), dump::ConflictPolicy::CreateUnique);
}

void GameDetailsScreen::pushProgressScreen(dump::DumpPlan plan, dump::ConflictPolicy policy) {
    brls::ViewAnimation anim = app::AppSettings::uiAnimations()
        ? brls::ViewAnimation::SLIDE_LEFT
        : brls::ViewAnimation::FADE;
    brls::Application::pushView(new DumpProgressScreen(std::move(plan), policy), anim);
}

void GameDetailsScreen::layout(NVGcontext* vg, brls::Style* style, brls::FontStash* stash) {
    (void)vg;
    (void)style;
    (void)stash;

    unsigned listTop = kHeaderHeight + kHeroHeight;
    unsigned listH = (this->height > listTop + Footer::kHeight)
        ? (this->height - listTop - Footer::kHeight)
        : 0;

    m_list->setBoundaries(this->x + 34, this->y + static_cast<int>(listTop), this->width - 68, listH);
    m_footer->setBoundaries(this->x, this->y + static_cast<int>(this->height - Footer::kHeight),
                            this->width, Footer::kHeight);
}

brls::View* GameDetailsScreen::getDefaultFocus() {
    return m_list ? m_list->getDefaultFocus() : this;
}

void GameDetailsScreen::draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
                             brls::Style* style, brls::FrameContext* ctx) {
    (void)style;
    const float fx = static_cast<float>(x);
    const float fy = static_cast<float>(y);
    const float fw = static_cast<float>(width);
    const float fh = static_cast<float>(height);
    const int fontRegular = ctx->fontStash->regular;

    if (!m_coverAttempted && m_game) {
        m_coverAttempted = true;
        m_vgOwner = vg;
        if (!m_game->iconJpeg.empty()) {
            m_coverImage = nvgCreateImageMem(
                vg, 0,
                const_cast<unsigned char*>(m_game->iconJpeg.data()),
                static_cast<int>(m_game->iconJpeg.size()));
        }
    }

    // Background
    nvgBeginPath(vg);
    nvgRect(vg, fx, fy, fw, fh);
    nvgFillColor(vg, a(Palette::background()));
    nvgFill(vg);

    // Interactive options list (rendered first so header/hero cleanly frame it)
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

    const float headerMidY = fy + static_cast<float>(kHeaderHeight) * 0.5f;
    nvgFontFaceId(vg, fontRegular);
    nvgFontSize(vg, 22.0f);
    nvgFillColor(vg, a(Palette::textPrimary()));
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgText(vg, fx + 36.0f, headerMidY, "Spiel-Details", nullptr);

    if (m_game) {
        std::string tidLabel = "Titel-ID: " + storage::formatTitleId(m_game->appId);
        nvgFontSize(vg, 14.0f);
        float w = nvgTextBounds(vg, 0, 0, tidLabel.c_str(), nullptr, nullptr) + 24.0f;
        drawPillBadge(vg, fx + fw - 36.0f - w, headerMidY - 13.0f, 26.0f, tidLabel,
                      a(Palette::cardElevated()), a(Palette::textSecondary()), fontRegular, 13.5f, 12.0f);
    }

    // Hero banner panel
    const float heroY = fy + static_cast<float>(kHeaderHeight);
    nvgBeginPath(vg);
    nvgRect(vg, fx, heroY, fw, static_cast<float>(kHeroHeight));
    nvgFillColor(vg, a(Palette::background()));
    nvgFill(vg);

    const float cardX = fx + 34.0f;
    const float cardY = heroY + 14.0f;
    const float cardW = fw - 68.0f;
    const float cardH = static_cast<float>(kHeroHeight) - 24.0f;

    nvgBeginPath(vg);
    nvgRoundedRect(vg, cardX, cardY, cardW, cardH, 14.0f);
    nvgFillColor(vg, a(Palette::cardBg()));
    nvgFill(vg);
    nvgStrokeColor(vg, a(Palette::border()));
    nvgStrokeWidth(vg, 1.0f);
    nvgStroke(vg);

    if (m_game) {
        const float coverSize = 128.0f;
        const float coverX = cardX + 18.0f;
        const float coverY = cardY + (cardH - coverSize) * 0.5f;

        if (m_coverImage >= 0) {
            NVGpaint imgPaint = nvgImagePattern(vg, coverX, coverY, coverSize, coverSize, 0.0f, m_coverImage, this->alpha);
            nvgBeginPath(vg);
            nvgRoundedRect(vg, coverX, coverY, coverSize, coverSize, 10.0f);
            nvgFillPaint(vg, imgPaint);
            nvgFill(vg);
        } else {
            NVGpaint grad = nvgLinearGradient(vg, coverX, coverY, coverX + coverSize, coverY + coverSize,
                                              nvgRGB(36, 42, 66), nvgRGB(67, 56, 130));
            nvgBeginPath(vg);
            nvgRoundedRect(vg, coverX, coverY, coverSize, coverSize, 10.0f);
            nvgFillPaint(vg, grad);
            nvgFill(vg);
            nvgFontFaceId(vg, fontRegular);
            nvgFontSize(vg, 34.0f);
            nvgFillColor(vg, nvgRGB(255, 255, 255));
            nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            nvgText(vg, coverX + coverSize * 0.5f, coverY + coverSize * 0.5f, "NX", nullptr);
        }

        const float infoX = coverX + coverSize + 24.0f;
        const float infoMaxW = cardW - (infoX - cardX) - 20.0f;

        nvgFontFaceId(vg, fontRegular);
        nvgFontSize(vg, 24.0f);
        nvgFillColor(vg, a(Palette::textPrimary()));
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgText(vg, infoX, cardY + 34.0f, ellipsizeText(vg, m_game->name, infoMaxW).c_str(), nullptr);

        std::string metaLine = m_game->publisher;
        if (!metaLine.empty()) metaLine += "  ·  ";
        metaLine += "Installierte Version: " + m_game->displayVersion;
        nvgFontSize(vg, 15.0f);
        nvgFillColor(vg, a(Palette::textSecondary()));
        nvgText(vg, infoX, cardY + 64.0f, ellipsizeText(vg, metaLine, infoMaxW).c_str(), nullptr);

        // 3 compact content status cards (Base / Update / DLC)
        const float pillY = cardY + 92.0f;
        const float pillH = 50.0f;
        const float pillGap = 14.0f;
        const float pillW = (infoMaxW - pillGap * 2.0f) / 3.0f;

        auto drawContentPill = [&](int idx, const char* title, const std::string& detail,
                                   bool available, NVGcolor accent) {
            float px = infoX + static_cast<float>(idx) * (pillW + pillGap);
            nvgBeginPath(vg);
            nvgRoundedRect(vg, px, pillY, pillW, pillH, 10.0f);
            nvgFillColor(vg, a(available ? Palette::cardElevated() : nvgRGB(21, 24, 33)));
            nvgFill(vg);
            nvgStrokeColor(vg, a(available ? accent : Palette::borderSubtle()));
            nvgStrokeWidth(vg, available ? 1.2f : 1.0f);
            nvgStroke(vg);

            nvgBeginPath(vg);
            nvgCircle(vg, px + 16.0f, pillY + 17.0f, 4.5f);
            nvgFillColor(vg, a(available ? accent : Palette::textMuted()));
            nvgFill(vg);

            nvgFontFaceId(vg, fontRegular);
            nvgFontSize(vg, 14.5f);
            nvgFillColor(vg, a(available ? Palette::textPrimary() : Palette::textMuted()));
            nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
            nvgText(vg, px + 28.0f, pillY + 17.0f, title, nullptr);

            nvgFontSize(vg, 12.5f);
            nvgFillColor(vg, a(available ? Palette::textSecondary() : Palette::textMuted()));
            nvgText(vg, px + 14.0f, pillY + 37.0f, ellipsizeText(vg, detail, pillW - 24.0f).c_str(), nullptr);
        };

        std::string baseDetail = m_game->base.available
            ? (storage::formatByteSize(m_game->base.totalSize) +
               (m_game->base.hasRomFs && m_game->base.hasExeFs ? " · RomFS+ExeFS" :
                m_game->base.hasRomFs ? " · RomFS" : " · ExeFS"))
            : "Nicht installiert";
        drawContentPill(0, "Base Game", baseDetail, m_game->base.available, Palette::accentPrimary());

        std::string updDetail = m_game->update.available
            ? ("v" + (m_game->update.displayVersion.empty() ? std::to_string(m_game->update.versionValue) : m_game->update.displayVersion) +
               " · " + storage::formatByteSize(m_game->update.totalSize))
            : "Nicht installiert";
        drawContentPill(1, "Update", updDetail, m_game->update.available, Palette::success());

        std::string dlcDetail = !m_game->dlcs.empty()
            ? (std::to_string(m_game->dlcs.size()) + (m_game->dlcs.size() == 1 ? " DLC installiert" : " DLCs installiert"))
            : "Keine DLCs";
        drawContentPill(2, "DLCs", dlcDetail, !m_game->dlcs.empty(), Palette::dlcViolet());
    }

    // Persistent Footer
    m_footer->frame(ctx);
}

} // namespace nxextract::ui
