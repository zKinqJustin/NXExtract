/*
 * SettingsScreen.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "ui/screens/SettingsScreen.hpp"
#include "app/AppSettings.hpp"
#include "storage/PathUtils.hpp"
#include "storage/SdStorage.hpp"
#include "ui/theme/Theme.hpp"

#include <core/nxdt_utils.h>

#include <cstdio>

namespace nxextract::ui {

SettingsScreen::SettingsScreen(std::function<void()> onRefreshLibrary)
    : m_onRefreshLibrary(std::move(onRefreshLibrary)) {
    m_list = new brls::List();
    m_list->setParent(this);

    m_list->addView(new brls::Header("STANDARD-DUMP-OPTIONEN", false));

    auto* romfsToggle = new brls::ToggleListItem(
        "Standardmäßig RomFS aktivieren",
        app::AppSettings::defaultRomFs(),
        "Aktiviert RomFS automatisch beim Öffnen der Spiel-Details.",
        "Aktiv", "Aus");
    romfsToggle->getClickEvent()->subscribe([romfsToggle](brls::View*) {
        app::AppSettings::setDefaultRomFs(romfsToggle->getToggleState());
    });
    m_list->addView(romfsToggle);

    auto* exefsToggle = new brls::ToggleListItem(
        "Standardmäßig ExeFS aktivieren",
        app::AppSettings::defaultExeFs(),
        "Aktiviert ExeFS automatisch beim Öffnen der Spiel-Details.",
        "Aktiv", "Aus");
    exefsToggle->getClickEvent()->subscribe([exefsToggle](brls::View*) {
        app::AppSettings::setDefaultExeFs(exefsToggle->getToggleState());
    });
    m_list->addView(exefsToggle);

    m_list->addView(new brls::Header("OBERFLÄCHE & VERHALTEN", false));

    auto* confirmToggle = new brls::ToggleListItem(
        "Bestätigungsdialoge anzeigen",
        app::AppSettings::confirmDialogs(),
        "Fragt vor dem Überschreiben vorhandener Dumps und beim Abbrechen zusätzlich nach.",
        "Aktiv", "Aus");
    confirmToggle->getClickEvent()->subscribe([confirmToggle](brls::View*) {
        app::AppSettings::setConfirmDialogs(confirmToggle->getToggleState());
    });
    m_list->addView(confirmToggle);

    auto* animToggle = new brls::ToggleListItem(
        "UI-Animationen",
        app::AppSettings::uiAnimations(),
        "Sanfte Übergangsanimationen zwischen Ansichten aktivieren.",
        "Aktiv", "Aus");
    animToggle->getClickEvent()->subscribe([animToggle](brls::View*) {
        app::AppSettings::setUiAnimations(animToggle->getToggleState());
    });
    m_list->addView(animToggle);

    auto* ocToggle = new brls::ToggleListItem(
        "CPU/RAM-Boost beim Dumpen",
        app::AppSettings::overclock(),
        "Erhöht CPU- und Speichertakt während laufender Extraktionen für schnelleres Entschlüsseln.",
        "Aktiv", "Aus");
    ocToggle->getClickEvent()->subscribe([ocToggle](brls::View*) {
        app::AppSettings::setOverclock(ocToggle->getToggleState());
    });
    m_list->addView(ocToggle);

    auto* refreshItem = new brls::ListItem(
        "Spielebibliothek neu einlesen",
        "Scannt alle installierten User-Titel (eMMC, SD-Karte, Gamecard) erneut.");
    refreshItem->setValue("Jetzt scannen", false, false);
    refreshItem->getClickEvent()->subscribe([this](brls::View*) {
        auto cb = m_onRefreshLibrary;
        brls::Application::popView(brls::ViewAnimation::FADE, [cb]() {
            if (cb) cb();
        });
    });
    m_list->addView(refreshItem);

    // Environment & system info
    m_list->addView(new brls::Header("SYSTEM & UMGEBUNG", false));

    u32 hosVer = hosversionGet();
    u32 amsVer = utilsGetAtmosphereVersion();
    char hosBuf[64];
    char amsBuf[96];
    std::snprintf(hosBuf, sizeof(hosBuf), "%u.%u.%u",
                  HOSVER_MAJOR(hosVer), HOSVER_MINOR(hosVer), HOSVER_MICRO(hosVer));
    std::snprintf(amsBuf, sizeof(amsBuf), "%u.%u.%u (%s)",
                  HOSVER_MAJOR(amsVer), HOSVER_MINOR(amsVer), HOSVER_MICRO(amsVer),
                  utilsGetAtmosphereEmummcStatus() ? "emuMMC" : "sysMMC");

    auto* envItem = new brls::ListItem("Horizon OS / Atmosphère",
                                       std::string("Ausführungsmodus: ") +
                                           (utilsIsAppletMode() ? "Applet-Modus (Title Override empfohlen)" : "Title Override (Vollzugriff)"));
    envItem->setValue(std::string(hosBuf) + " · AMS " + amsBuf, false, false);
    m_list->addView(envItem);

    uint64_t totalSd = 0, freeSd = 0;
    std::string sdInfo = storage::SdStorage::getFreeSpace(&totalSd, &freeSd)
        ? (storage::formatByteSize(freeSd) + " frei von " + storage::formatByteSize(totalSd))
        : "Nicht ermittelbar";
    auto* dirItem = new brls::ListItem("Ausgabeverzeichnis (fest)", sdInfo);
    dirItem->setValue("/NXExtract/", false, false);
    m_list->addView(dirItem);

    // Version & License info (GPL-3.0 Appropriate Legal Notices)
    m_list->addView(new brls::Header("INFO & LIZENZ (GPL-3.0)", false));

    auto* aboutItem = new brls::ListItem(
        APP_TITLE " v" APP_VERSION " (" GIT_REV ")",
        "Lizenz: GNU GPL-3.0 (keine Gewährleistung). Basiert technisch auf nxdumptool (DarkMatterCore), "
        "Borealis und libnxtc. Kein offizielles nxdumptool-Projekt. Made by zKinqJustin.");
    aboutItem->setValue("GPL-3.0", false, false);
    m_list->addView(aboutItem);

    m_footer = new Footer();
    m_footer->setParent(this);
    m_footer->setHints({
        {"A", "Ändern / Ausführen"},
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

SettingsScreen::~SettingsScreen() {
    delete m_list;
    delete m_footer;
}

void SettingsScreen::layout(NVGcontext* vg, brls::Style* style, brls::FontStash* stash) {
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

brls::View* SettingsScreen::getDefaultFocus() {
    return m_list ? m_list->getDefaultFocus() : this;
}

void SettingsScreen::draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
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
    nvgText(vg, fx + 36.0f, midY, "Einstellungen", nullptr);

    m_footer->frame(ctx);
}

} // namespace nxextract::ui

