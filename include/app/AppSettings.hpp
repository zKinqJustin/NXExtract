/*
 * AppSettings.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#pragma once

#include "titles/TitleInfo.hpp"

namespace nxextract::app {

class AppSettings {
  public:
    static bool defaultRomFs();
    static void setDefaultRomFs(bool enabled);

    static bool defaultExeFs();
    static void setDefaultExeFs(bool enabled);

    static bool confirmDialogs();
    static void setConfirmDialogs(bool enabled);

    static bool uiAnimations();
    static void setUiAnimations(bool enabled);

    static bool overclock();
    static void setOverclock(bool enabled);

    static titles::LibrarySortMode sortMode();
    static void setSortMode(titles::LibrarySortMode mode);

    static void resetDefaults();
};

} // namespace nxextract::app
