#ifndef SHIRONE_QT_RESPONSIVELAYOUT_H
#define SHIRONE_QT_RESPONSIVELAYOUT_H
#include "Core/Defs.h"
#include <QSize>
#include <QtMath>

// All dimensions are Qt logical pixels. QWidget geometry is already DPI aware.
namespace ResponsiveLayout
{
    namespace Viewport = UiMetrics::Viewport;
    namespace Banner = UiMetrics::Banner;

    struct Metrics
    {
        bool rightVisible = false;
        int margin = 0;
        qreal titleSize = 0;
        qreal subtitleSize = 0;
        int topBarHeight = UiMetrics::TopBar::HeightRem * Viewport::NormalRem;
        int topBarPadding = 0;
        int bannerHeight = Banner::DefaultHeight;
        int bannerPanelOverlap = 0;
        int waveHeight = 0;
        bool stacked = false;
        bool narrowArchive = false;
        bool stackedArchiveRows = false;
        bool singleImageColumn = false;
        bool wideAnimeList = false;
        bool wideAlbums = false;
        bool compact = false; // Shirone 的视口 md 断点。
        qreal titleLineHeight = 0;
        qreal subtitleLineHeight = 0;
        qreal bannerTextGap = 0;
        int bannerPaddingHorizontal = 0;
        int bannerPaddingTop = 0;
        int bannerPaddingBottom = 0;

        [[nodiscard]] constexpr int rootFontSize() const
        {
            return compact ? Viewport::CompactRem : Viewport::NormalRem;
        }
    };

    [[nodiscard]] constexpr Metrics forWidth(int width)
    {
        Metrics result{};
        result.singleImageColumn = width < Viewport::Small;
        result.wideAnimeList = width >= Viewport::AnimeListColumns;
        result.wideAlbums = width >= 1200; // 相册在 75rem 起显示三列。
        result.narrowArchive = width < UiMetrics::Archive::Small;
        result.stackedArchiveRows = width <= UiMetrics::Archive::StackedWidth;
        result.compact = width < Viewport::Medium;
        result.stacked = width < Viewport::Large;
        result.rightVisible = width >= Viewport::ExtraLarge;
        result.margin = result.compact ? Viewport::CompactMargin : Viewport::Margin;
        const int rem = result.rootFontSize();
        result.topBarHeight = UiMetrics::TopBar::HeightRem * rem;
        result.topBarPadding = qRound(rem * (result.compact ? UiMetrics::TopBar::CompactPaddingRem
                                                           : UiMetrics::TopBar::PaddingRem));
        result.titleSize = (result.stacked ? Banner::SmallTitleRem : Banner::TitleRem) * rem;
        result.subtitleSize = (result.stacked ? Banner::SmallSubtitleRem : Banner::SubtitleRem) * rem;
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
[[nodiscard]] inline ResponsiveLayout::Metrics layoutForViewport(QSize viewport)
{
    auto result = ResponsiveLayout::forWidth(viewport.width());
    // Shirone Layout.astro and BannerStage.astro; no legacy page scaling.
    const int width = viewport.width();
    namespace Viewport = UiMetrics::Viewport;
    namespace Banner = UiMetrics::Banner;
    namespace Wave = UiMetrics::Wave;
    const auto height = viewport.height();
    if (width < Viewport::Small)
        result.bannerHeight = qMax(Banner::SmallMin, qRound(height * Banner::SmallRatio));
    else if (result.compact)
        result.bannerHeight = qMax(Banner::MediumMin, qRound(height * Banner::MediumRatio));
    else if (result.stacked)
        result.bannerHeight = qMax(Banner::LargeMin, qRound(height * Banner::LargeRatio));
    else
        result.bannerHeight = qRound(height * Banner::DesktopRatio);
    result.bannerPanelOverlap = result.compact ? Banner::CompactPanelOverlap : Banner::PanelOverlap;
    result.waveHeight = result.compact ? qRound(qBound(width < Viewport::Small ? Wave::SmallMin : Wave::CompactMin,
                                                       height * Wave::CompactRatio, Wave::CompactMax))
                                       : qRound(qBound(Wave::MinHeight, height * Wave::HeightRatio, Wave::MaxHeight));
    return result;
}

#endif // SHIRONE_QT_RESPONSIVELAYOUT_H
