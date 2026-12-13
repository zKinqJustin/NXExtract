#include "ui/theme/Theme.hpp"

namespace nxextract::ui {

NVGcolor Palette::background()      { return nvgRGB(17, 19, 26); }
NVGcolor Palette::headerBg()        { return nvgRGB(20, 23, 32); }
NVGcolor Palette::footerBg()        { return nvgRGB(13, 15, 21); }
NVGcolor Palette::cardBg()          { return nvgRGB(26, 30, 41); }
NVGcolor Palette::cardElevated()    { return nvgRGB(35, 41, 58); }
NVGcolor Palette::border()          { return nvgRGB(48, 56, 76); }
NVGcolor Palette::borderSubtle()    { return nvgRGBA(255, 255, 255, 18); }

NVGcolor Palette::accentPrimary()   { return nvgRGB(99, 102, 241); }
NVGcolor Palette::accentGlow()      { return nvgRGB(139, 92, 246); }
NVGcolor Palette::accentSoftBg()    { return nvgRGBA(99, 102, 241, 45); }

NVGcolor Palette::success()         { return nvgRGB(34, 197, 94); }
NVGcolor Palette::successSoftBg()   { return nvgRGBA(34, 197, 94, 42); }
NVGcolor Palette::warning()         { return nvgRGB(245, 158, 11); }
NVGcolor Palette::warningSoftBg()   { return nvgRGBA(245, 158, 11, 42); }
NVGcolor Palette::error()           { return nvgRGB(239, 68, 68); }
NVGcolor Palette::errorSoftBg()     { return nvgRGBA(239, 68, 68, 42); }
NVGcolor Palette::dlcViolet()       { return nvgRGB(167, 139, 250); }
NVGcolor Palette::dlcVioletSoftBg() { return nvgRGBA(139, 92, 246, 48); }

NVGcolor Palette::textPrimary()     { return nvgRGB(243, 244, 246); }
NVGcolor Palette::textSecondary()   { return nvgRGB(156, 163, 175); }
NVGcolor Palette::textMuted()       { return nvgRGB(107, 114, 128); }

namespace {

class NXExtractDarkBrlsTheme : public brls::HorizonDarkTheme {
  public:
    NXExtractDarkBrlsTheme() : brls::HorizonDarkTheme() {
        this->backgroundColor[0] = 17.0f / 255.0f;
        this->backgroundColor[1] = 19.0f / 255.0f;
        this->backgroundColor[2] = 26.0f / 255.0f;
        this->backgroundColorRGB = Palette::background();

        this->textColor        = Palette::textPrimary();
        this->descriptionColor = Palette::textSecondary();
        this->separatorColor   = Palette::border();

        this->sidebarColor          = Palette::headerBg();
        this->activeTabColor        = Palette::accentPrimary();
        this->sidebarSeparatorColor = Palette::border();

        this->highlightBackgroundColor = Palette::cardElevated();
        this->highlightColor1          = Palette::accentPrimary();
        this->highlightColor2          = Palette::accentGlow();

        this->listItemSeparatorColor  = Palette::borderSubtle();
        this->listItemValueColor      = Palette::accentGlow();
        this->listItemFaintValueColor = Palette::textMuted();

        this->buttonPrimaryEnabledBackgroundColor  = Palette::accentPrimary();
        this->buttonPrimaryDisabledBackgroundColor = nvgRGB(46, 51, 66);
        this->buttonPrimaryEnabledTextColor        = nvgRGB(255, 255, 255);
        this->buttonPrimaryDisabledTextColor       = Palette::textMuted();
        this->buttonRegularBackgroundColor         = Palette::cardBg();
        this->buttonRegularTextColor               = Palette::textPrimary();
        this->buttonRegularBorderColor             = Palette::border();
        this->buttonBorderedBorderColor            = Palette::accentPrimary();
        this->buttonBorderedTextColor              = Palette::textPrimary();

        this->dialogColor                = Palette::cardBg();
        this->dialogBackdrop             = nvgRGBA(5, 7, 12, 195);
        this->dialogButtonColor          = Palette::accentGlow();
        this->dialogButtonSeparatorColor = Palette::border();

        this->scrollBarColor       = Palette::accentPrimary();
        this->scrollBarAlphaNormal = 0.25f;
        this->scrollBarAlphaFull   = 0.65f;
    }
};

}

brls::LibraryViewsThemeVariantsWrapper* createNXExtractTheme() {
    return new brls::LibraryViewsThemeVariantsWrapper(
        new NXExtractDarkBrlsTheme(),
        new NXExtractDarkBrlsTheme());
}

brls::Style* createNXExtractStyle() {
    auto* style = new brls::HorizonStyle();
    style->Highlight.cornerRadius = 12.0f;
    style->Highlight.strokeWidth  = 3;
    style->Button.cornerRadius    = 10.0f;
    style->Dialog.cornerRadius    = 14.0f;
    return style;
}

float drawPillBadge(NVGcontext* vg,
                    float x,
                    float y,
                    float height,
                    const std::string& text,
                    NVGcolor bgColor,
                    NVGcolor textColor,
                    int fontId,
                    float fontSize,
                    float padX) {
    nvgFontFaceId(vg, fontId);
    nvgFontSize(vg, fontSize);
    float textW = nvgTextBounds(vg, 0, 0, text.c_str(), nullptr, nullptr);
    float pillW = textW + padX * 2.0f;

    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, pillW, height, height * 0.5f);
    nvgFillColor(vg, bgColor);
    nvgFill(vg);

    nvgFillColor(vg, textColor);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgText(vg, x + pillW * 0.5f, y + height * 0.5f + 0.5f, text.c_str(), nullptr);

    return pillW;
}

std::string ellipsizeText(NVGcontext* vg, const std::string& text, float maxWidth) {
    if (text.empty() || maxWidth <= 10.0f) return {};
    if (nvgTextBounds(vg, 0, 0, text.c_str(), nullptr, nullptr) <= maxWidth) {
        return text;
    }

    static const std::string kEllipsis = "...";
    float ellipsisW = nvgTextBounds(vg, 0, 0, kEllipsis.c_str(), nullptr, nullptr);
    if (ellipsisW >= maxWidth) return kEllipsis;

    std::string candidate = text;
    while (!candidate.empty()) {
        size_t pos = candidate.size() - 1;
        while (pos > 0 && (static_cast<unsigned char>(candidate[pos]) & 0xC0) == 0x80) {
            --pos;
        }
        candidate.resize(pos);
        if (candidate.empty()) break;

        std::string withEllipsis = candidate + kEllipsis;
        if (nvgTextBounds(vg, 0, 0, withEllipsis.c_str(), nullptr, nullptr) <= maxWidth) {
            return withEllipsis;
        }
    }
    return kEllipsis;
}

}
