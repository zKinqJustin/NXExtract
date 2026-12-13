/*
 * AppSettings.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "app/AppSettings.hpp"

#include <core/nxdt_utils.h>
#include <core/config.h>

namespace nxextract::app {

bool AppSettings::defaultRomFs() {
    return configGetBoolean("default_romfs");
}

void AppSettings::setDefaultRomFs(bool enabled) {
    configSetBoolean("default_romfs", enabled);
}

bool AppSettings::defaultExeFs() {
    return configGetBoolean("default_exefs");
}

void AppSettings::setDefaultExeFs(bool enabled) {
    configSetBoolean("default_exefs", enabled);
}

bool AppSettings::confirmDialogs() {
    return configGetBoolean("confirm_dialogs");
}

void AppSettings::setConfirmDialogs(bool enabled) {
    configSetBoolean("confirm_dialogs", enabled);
}

bool AppSettings::uiAnimations() {
    return configGetBoolean("ui_animations");
}

void AppSettings::setUiAnimations(bool enabled) {
    configSetBoolean("ui_animations", enabled);
}

bool AppSettings::overclock() {
    return configGetBoolean("overclock");
}

void AppSettings::setOverclock(bool enabled) {
    configSetBoolean("overclock", enabled);
}

titles::LibrarySortMode AppSettings::sortMode() {
    int raw = configGetInteger("sort_mode");
    if (raw < 0 || raw > 3) return titles::LibrarySortMode::NameAsc;
    return static_cast<titles::LibrarySortMode>(raw);
}

void AppSettings::setSortMode(titles::LibrarySortMode mode) {
    configSetInteger("sort_mode", static_cast<int>(mode));
}

void AppSettings::resetDefaults() {
    configResetSettings();
}

} // namespace nxextract::app

