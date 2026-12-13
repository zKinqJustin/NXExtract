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

    LOG_MSG_INFO("Loading Borealis translations and initializing UI...");
    brls::i18n::loadTranslations();
    brls::Application::setCommonFooter(ui::Footer::kBrandingText);

    if (!brls::Application::init(APP_TITLE, ui::createNXExtractStyle(), ui::createNXExtractTheme())) {
        LOG_MSG_ERROR("brls::Application::init failed!");
        return EXIT_FAILURE;
    }
    g_borealisInitialized = true;
    LOG_MSG_INFO("Borealis UI initialized; pushing GameLibraryScreen.");

    try {
        // Start directly in the Game Library (no intermediate main menu).
        // Heavy key/title subsystem initialization runs asynchronously on the library scan thread
        // so the UI renders immediately at 60 FPS without any startup freeze.
        brls::Application::pushView(new ui::GameLibraryScreen(), brls::ViewAnimation::FADE, true, false);

        // Non-blocking Applet-Mode notice (avoids modal Dialog focus lock before mainLoop)
        if (utilsIsAppletMode()) {
            brls::Application::notify("Applet-Modus aktiv (begrenzter RAM) – Title Override empfohlen");
        }

        LOG_MSG_INFO("Entering Borealis mainLoop.");
        while (brls::Application::mainLoop()) {}
        LOG_MSG_INFO("Exited Borealis mainLoop cleanly.");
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
