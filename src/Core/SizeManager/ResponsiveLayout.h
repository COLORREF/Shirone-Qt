#ifndef SHIRONE_QT_RESPONSIVELAYOUT_H
#define SHIRONE_QT_RESPONSIVELAYOUT_H
#include "UiMetrics.h"
#include <QSize>
#include <QtMath>

// All dimensions are Qt logical pixels. QWidget geometry is already DPI aware.
namespace ResponsiveLayout
{
    constexpr int Tablet = 1024; // Shirone lg: primary sidebar becomes a column
    constexpr int Desktop = 1280;

    struct Metrics
    {
        bool leftVisible;
        bool rightVisible;
        int margin;
        qreal titleSize;
        qreal subtitleSize;
        int gap = 16;
        int cardRadius = 16;
        int bannerHeight = 240;
        int bannerPanelOverlap = 0;
        int waveHeight = 0;
        bool stacked = false;
        bool compactPostCards = false; // Shirone 的视口 md 断点。
        qreal titleLineHeight = 0;
        qreal subtitleLineHeight = 0;
        qreal bannerTextGap = 0;
        int bannerPaddingHorizontal = 0;
        int bannerPaddingTop = 0;
        int bannerPaddingBottom = 0;
    };

    constexpr Metrics forWidth(int width)
    {
        const int rem = width < 768 ? 14 : 16;
        Metrics result{
            .leftVisible = true,
            .rightVisible = width >= Desktop,
            .margin = width < 768 ? 7 : 16,
            .titleSize = (width < Tablet ? 2.75 : 5) * rem,
            .subtitleSize = (width < Tablet ? 1.125 : 1.5) * rem,
            .gap = 16,
            .cardRadius = 16,
        }; // Shirone spacing/radius tokens are fixed CSS pixels.
        result.stacked = width < Tablet;
        result.compactPostCards = width < 768;
        result.titleLineHeight = result.titleSize * UiMetrics::Banner::TitleLineHeight;
        result.subtitleLineHeight = rem * UiMetrics::Banner::SubtitleLineHeightRem;
        result.bannerTextGap = rem * UiMetrics::Banner::TextGapRem;
        result.bannerPaddingHorizontal = static_cast<int>(rem * UiMetrics::Banner::PaddingHorizontalRem);
        result.bannerPaddingTop = rem * UiMetrics::Banner::PaddingTopRem;
        result.bannerPaddingBottom = rem * UiMetrics::Banner::PaddingBottomRem;
        return result;
    }
} // namespace ResponsiveLayout

// Pure calculation: no widget access, all values in Qt logical pixels.
inline ResponsiveLayout::Metrics layoutForViewport(QSize viewport)
{
    auto result = ResponsiveLayout::forWidth(viewport.width());
    // Shirone Layout.astro and BannerStage.astro; no legacy page scaling.
    const int width = viewport.width();
    result.bannerHeight = width < 480    ? qMax(392, qRound(viewport.height() * 0.70))
                          : width < 768  ? qMax(438, qRound(viewport.height() * 0.75))
                          : width < 1024 ? qMax(500, qRound(viewport.height() * 0.70))
                                         : qRound(viewport.height() * 0.65);
    result.bannerPanelOverlap = width < 768 ? UiMetrics::Banner::CompactPanelOverlap : UiMetrics::Banner::PanelOverlap;
    result.waveHeight = viewport.width() >= 768
                            ? qRound(qBound(72.0, viewport.height() * 0.15, 152.0))
                            : qRound(qBound(width < 480 ? 40.0 : 48.0, viewport.height() * 0.08, 72.0));
    return result;
}

#endif // SHIRONE_QT_RESPONSIVELAYOUT_H
