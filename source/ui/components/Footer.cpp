/*
 * Footer.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "ui/components/Footer.hpp"
#include "ui/theme/Theme.hpp"

namespace nxextract::ui {

Footer::Footer() {
    this->setHeight(kHeight);
}

void Footer::setHints(std::vector<FooterHint> hints) {
    m_hints = std::move(hints);
}

void Footer::draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
                  brls::Style* style, brls::FrameContext* ctx) {
    (void)style;
    const int fontRegular = ctx->fontStash->regular;

    // Background bar
    nvgBeginPath(vg);
    nvgRect(vg, static_cast<float>(x), static_cast<float>(y),
            static_cast<float>(width), static_cast<float>(height));
    nvgFillColor(vg, a(Palette::footerBg()));
    nvgFill(vg);

    // Top 1px subtle separator
    nvgBeginPath(vg);
    nvgRect(vg, static_cast<float>(x), static_cast<float>(y), static_cast<float>(width), 1.0f);
    nvgFillColor(vg, a(Palette::border()));
    nvgFill(vg);

    const float centerY = static_cast<float>(y) + static_cast<float>(height) * 0.5f;

    // Bottom-left permanent branding: "Made by zKinqJustin"
    const float brandX = static_cast<float>(x) + 34.0f;
    nvgBeginPath(vg);
    nvgCircle(vg, brandX, centerY, 4.0f);
    nvgFillColor(vg, a(Palette::accentGlow()));
    nvgFill(vg);

    nvgFontFaceId(vg, fontRegular);
    nvgFontSize(vg, 16.5f);
    nvgFillColor(vg, a(Palette::textSecondary()));
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgText(vg, brandX + 13.0f, centerY + 0.5f, kBrandingText, nullptr);

    // Bottom-right controller button hints (laid out right-to-left)
    float cursorX = static_cast<float>(x + static_cast<int>(width)) - 32.0f;
    for (auto it = m_hints.rbegin(); it != m_hints.rend(); ++it) {
        nvgFontFaceId(vg, fontRegular);
        nvgFontSize(vg, 15.5f);
        float labelW = nvgTextBounds(vg, 0, 0, it->label.c_str(), nullptr, nullptr);

        nvgFontSize(vg, 13.5f);
        float keyW = nvgTextBounds(vg, 0, 0, it->key.c_str(), nullptr, nullptr);
        float keyBoxW = std::max(26.0f, keyW + 14.0f);
        float keyBoxH = 24.0f;

        float labelX = cursorX - labelW;
        float keyX = labelX - 8.0f - keyBoxW;

        // Avoid colliding with branding on narrow layouts
        if (keyX < brandX + 220.0f) break;

        // Label text
        nvgFontFaceId(vg, fontRegular);
        nvgFontSize(vg, 15.5f);
        nvgFillColor(vg, a(Palette::textPrimary()));
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgText(vg, labelX, centerY + 0.5f, it->label.c_str(), nullptr);

        // Keycap pill
        nvgBeginPath(vg);
        nvgRoundedRect(vg, keyX, centerY - keyBoxH * 0.5f, keyBoxW, keyBoxH, 6.0f);
        nvgFillColor(vg, a(Palette::cardElevated()));
        nvgFill(vg);
        nvgStrokeColor(vg, a(Palette::border()));
        nvgStrokeWidth(vg, 1.0f);
        nvgStroke(vg);

        nvgFontSize(vg, 13.0f);
        nvgFillColor(vg, a(Palette::textPrimary()));
        nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgText(vg, keyX + keyBoxW * 0.5f, centerY + 0.5f, it->key.c_str(), nullptr);

        cursorX = keyX - 22.0f;
    }
}

} // namespace nxextract::ui
