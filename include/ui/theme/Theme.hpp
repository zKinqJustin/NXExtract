/*
 * Theme.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#pragma once

#include <borealis.hpp>

#include <string>

namespace nxextract::ui {

struct Palette {
    static NVGcolor background();
    static NVGcolor headerBg();
    static NVGcolor footerBg();
    static NVGcolor cardBg();
    static NVGcolor cardElevated();
    static NVGcolor border();
    static NVGcolor borderSubtle();

    static NVGcolor accentPrimary();
    static NVGcolor accentGlow();
    static NVGcolor accentSoftBg();

    static NVGcolor success();
    static NVGcolor successSoftBg();
    static NVGcolor warning();
    static NVGcolor warningSoftBg();
    static NVGcolor error();
    static NVGcolor errorSoftBg();
    static NVGcolor dlcViolet();
    static NVGcolor dlcVioletSoftBg();

    static NVGcolor textPrimary();
    static NVGcolor textSecondary();
    static NVGcolor textMuted();
};

/// Creates the custom dark anthracite NXExtract Borealis theme (applied to both system variants).
brls::LibraryViewsThemeVariantsWrapper* createNXExtractTheme();

/// Creates a refined Borealis style tuned for modern Switch dashboard layout.
brls::Style* createNXExtractStyle();

/// NanoVG helper: draws a pill-shaped badge with text and returns its total rendered width.
float drawPillBadge(NVGcontext* vg,
                    float x,
                    float y,
                    float height,
                    const std::string& text,
                    NVGcolor bgColor,
                    NVGcolor textColor,
                    int fontId,
                    float fontSize = 13.0f,
                    float padX = 10.0f);

/// NanoVG helper: truncates UTF-8 text cleanly with "..." so it never overflows maxWidth.
std::string ellipsizeText(NVGcontext* vg, const std::string& text, float maxWidth);

} // namespace nxextract::ui
