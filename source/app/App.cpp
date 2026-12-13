/*
 * App.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "app/App.hpp"
#include "ui/components/Footer.hpp"
#include "ui/screens/GameLibraryScreen.hpp"
#include "ui/theme/Theme.hpp"

#include <borealis.hpp>
#include <core/nxdt_utils.h>
#include <utils/scope_guard.hpp>

#include <cstdlib>
#include <exception>

bool g_borealisInitialized = false;

namespace nxextract::app {

int App::run(int argc, char* argv[]) {
    NX_IGNORE_ARG(argc);
    NX_IGNORE_ARG(argv);

    // Ensure all Switch services, handles, and resources are released in exact reverse order at exit.
    ON_SCOPE_EXIT { utilsCloseResources(); };

    if (!utilsInitializeResources()) {
        return EXIT_FAILURE;
    }

    brls::i18n::loadTranslations();
    brls::Application::setCommonFooter(ui::Footer::kBrandingText);

    if (!brls::Application::init(APP_TITLE, ui::createNXExtractStyle(), ui::createNXExtractTheme())) {
        return EXIT_FAILURE;
    }
    g_borealisInitialized = true;

    try {
        // Start directly in the Game Library (no intermediate main menu)
        brls::Application::pushView(new ui::GameLibraryScreen(), brls::ViewAnimation::FADE, true, false);

        // Warn gently if launched in Applet Mode (limited RAM), offering exit or continue
        if (utilsIsAppletMode()) {
            auto* warn = new brls::Dialog(
                "NXExtract wurde im Applet-Modus gestartet (begrenzter Arbeitsspeicher).\n\n"
                "Für stabile RomFS-/ExeFS-Dumps größerer Spiele wird der Title-Override-Modus "
                "empfohlen (R-Taste gedrückt halten, während ein Spiel gestartet wird).");
            warn->addButton("Trotzdem fortfahren", [warn](brls::View*) {
                warn->close();
            });
            warn->addButton("Beenden (Empfohlen)", [warn](brls::View*) {
                warn->close([]() { brls::Application::quit(); });
            });
            warn->open();
        }

        while (brls::Application::mainLoop()) {}
    } catch (...) {
        std::exception_ptr p = std::current_exception();
        const char* typeName = p ? p.__cxa_exception_type()->name() : "unbekannt";
        LOG_MSG_ERROR("Unhandled C++ exception in NXExtract: %s", typeName);
        brls::Application::crash(std::string("Unerwarteter Ausnahmefehler aufgetreten: ") + typeName);
        while (brls::Application::mainLoop()) {}
    }

    return EXIT_SUCCESS;
}

} // namespace nxextract::app
