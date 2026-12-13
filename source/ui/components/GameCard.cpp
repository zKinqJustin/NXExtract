#include "ui/components/GameCard.hpp"
#include "ui/theme/Theme.hpp"

#include <cctype>
#include <vector>

namespace nxextract::ui {

namespace {
std::vector<int> g_deferredTextureDeletes;
}

GameCard::GameCard(const titles::GameEntry* game, std::function<void()> onSelect)
    : m_game(game), m_onSelect(std::move(onSelect)) {
    this->setWidth(kCardWidth);
    this->setHeight(kCardHeight);

    this->registerAction("Öffnen", brls::Key::A, [this]() {
        if (m_onSelect) {
            this->playClickAnimation();
            m_onSelect();
        }
        return true;
    });
}

GameCard::~GameCard() {
    if (m_coverImage >= 0) {
        g_deferredTextureDeletes.push_back(m_coverImage);
        m_coverImage = -1;
    }
}

void GameCard::onFocusGained() {
    this->focused = true;
    this->focusEvent.fire(this);
    if (this->hasParent()) {
        this->getParent()->onChildFocusGained(this);
    }
}

void GameCard::onFocusLost() {
    this->focused = false;
    if (this->hasParent()) {
        this->getParent()->onChildFocusLost(this);
    }
}

void GameCard::flushDeferredTextures(NVGcontext* vg) {
    if (!vg || g_deferredTextureDeletes.empty()) return;
    for (int img : g_deferredTextureDeletes) {
        if (img >= 0) {
            nvgDeleteImage(vg, img);
        }
    }
    g_deferredTextureDeletes.clear();
}

void GameCard::ensureCoverTexture(NVGcontext* vg) {
    if (m_coverAttempted || !m_allowCoverDecode || !m_game) return;
    m_coverAttempted = true;

    if (!m_game->iconJpeg.empty()) {
        m_coverImage = nvgCreateImageMem(
            vg, 0,
            const_cast<unsigned char*>(m_game->iconJpeg.data()),
            static_cast<int>(m_game->iconJpeg.size()));
    }
}

void GameCard::drawDefaultCover(NVGcontext* vg, float cx, float cy, float size, int fontId) {
    NVGpaint grad = nvgLinearGradient(vg, cx, cy, cx + size, cy + size,
                                      nvgRGB(36, 42, 66), nvgRGB(67, 56, 130));
    nvgBeginPath(vg);
    nvgRoundedRect(vg, cx, cy, size, size, 10.0f);
    nvgFillPaint(vg, grad);
    nvgFill(vg);

    nvgBeginPath(vg);
    nvgRoundedRect(vg, cx + 18.0f, cy + 18.0f, size - 36.0f, size - 36.0f, 8.0f);
    nvgStrokeColor(vg, nvgRGBA(255, 255, 255, 35));
    nvgStrokeWidth(vg, 1.5f);
    nvgStroke(vg);

    std::string mono = "NX";
    if (m_game && !m_game->name.empty()) {
        char first = m_game->name[0];
        if (std::isalnum(static_cast<unsigned char>(first))) {
            mono = std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(first))));
        }
    }

    nvgFontFaceId(vg, fontId);
    nvgFontSize(vg, 46.0f);
    nvgFillColor(vg, nvgRGBA(255, 255, 255, 210));
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgText(vg, cx + size * 0.5f, cy + size * 0.48f, mono.c_str(), nullptr);

    nvgFontSize(vg, 12.0f);
    nvgFillColor(vg, nvgRGBA(255, 255, 255, 120));
    nvgText(vg, cx + size * 0.5f, cy + size - 28.0f, "NXExtract", nullptr);
}

void GameCard::draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
                    brls::Style* style, brls::FrameContext* ctx) {
    (void)style;
    if (!m_game) return;

    ensureCoverTexture(vg);

    const float fx = static_cast<float>(x);
    const float fy = static_cast<float>(y);
    const float fw = static_cast<float>(width);
    const float fh = static_cast<float>(height);
    const float radius = 14.0f;
    const int fontRegular = ctx->fontStash->regular;

    NVGpaint shadow = nvgBoxGradient(vg, fx, fy + (this->focused ? 5.0f : 3.0f), fw, fh, radius,
                                     this->focused ? 20.0f : 12.0f,
                                     nvgRGBA(0, 0, 0, this->focused ? 125 : 70),
                                     nvgRGBA(0, 0, 0, 0));
    nvgBeginPath(vg);
    nvgRect(vg, fx - 14.0f, fy - 10.0f, fw + 28.0f, fh + 28.0f);
    nvgFillPaint(vg, shadow);
    nvgFill(vg);

    nvgBeginPath(vg);
    nvgRoundedRect(vg, fx, fy, fw, fh, radius);
    nvgFillColor(vg, a(this->focused ? Palette::cardElevated() : Palette::cardBg()));
    nvgFill(vg);

    nvgBeginPath(vg);
    nvgRoundedRect(vg, fx + 1.0f, fy + 1.0f, fw - 2.0f, fh - 2.0f, radius - 1.0f);
    if (this->focused) {
        NVGpaint borderGrad = nvgLinearGradient(vg, fx, fy, fx + fw, fy + fh,
                                                a(Palette::accentPrimary()), a(Palette::accentGlow()));
        nvgStrokePaint(vg, borderGrad);
        nvgStrokeWidth(vg, 2.5f);
    } else {
        nvgStrokeColor(vg, a(Palette::border()));
        nvgStrokeWidth(vg, 1.0f);
    }
    nvgStroke(vg);

    const float pad = 14.0f;
    const float coverSize = 158.0f;
    const float coverX = fx + (fw - coverSize) * 0.5f;
    const float coverY = fy + pad;

    if (m_coverImage >= 0) {
        NVGpaint imgPaint = nvgImagePattern(vg, coverX, coverY, coverSize, coverSize, 0.0f, m_coverImage, this->alpha);
        nvgBeginPath(vg);
        nvgRoundedRect(vg, coverX, coverY, coverSize, coverSize, 10.0f);
        nvgFillPaint(vg, imgPaint);
        nvgFill(vg);
    } else {
        drawDefaultCover(vg, coverX, coverY, coverSize, fontRegular);
    }

    nvgBeginPath(vg);
    nvgRoundedRect(vg, coverX, coverY, coverSize, coverSize, 10.0f);
    nvgStrokeColor(vg, a(Palette::borderSubtle()));
    nvgStrokeWidth(vg, 1.0f);
    nvgStroke(vg);

    const float textX = fx + pad;
    const float textMaxW = fw - pad * 2.0f;
    const float titleY = coverY + coverSize + 18.0f;

    nvgFontFaceId(vg, fontRegular);
    nvgFontSize(vg, 17.5f);
    nvgFillColor(vg, a(Palette::textPrimary()));
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    std::string titleText = ellipsizeText(vg, m_game->name, textMaxW);
    nvgText(vg, textX, titleY, titleText.c_str(), nullptr);

    const float subY = titleY + 23.0f;
    std::string subText = m_game->displayVersion;
    if (m_game->base.available && m_game->base.storage == titles::StorageOrigin::GameCard) {
        subText += " · Gamecard";
    }
    nvgFontSize(vg, 13.5f);
    nvgFillColor(vg, a(Palette::textSecondary()));
    std::string subEllipsized = ellipsizeText(vg, subText, textMaxW);
    nvgText(vg, textX, subY, subEllipsized.c_str(), nullptr);

    const float badgeY = fy + fh - 34.0f;
    const float badgeH = 22.0f;
    float bx = textX;

    if (m_game->base.available) {
        bx += drawPillBadge(vg, bx, badgeY, badgeH, "BASE",
                            a(Palette::accentSoftBg()), a(nvgRGB(165, 180, 252)),
                            fontRegular, 11.5f, 8.0f) + 6.0f;
    }

    if (m_game->update.available) {
        bx += drawPillBadge(vg, bx, badgeY, badgeH, "UPD",
                            a(Palette::successSoftBg()), a(Palette::success()),
                            fontRegular, 11.5f, 8.0f) + 6.0f;
    }

    if (!m_game->dlcs.empty()) {
        std::string dlcBadge = "DLC x" + std::to_string(m_game->dlcs.size());
        drawPillBadge(vg, bx, badgeY, badgeH, dlcBadge,
                      a(Palette::dlcVioletSoftBg()), a(Palette::dlcViolet()),
                      fontRegular, 11.5f, 8.0f);
    }
}

}
