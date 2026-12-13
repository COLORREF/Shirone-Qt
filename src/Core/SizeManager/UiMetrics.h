#ifndef SHIRONE_QT_UIMETRICS_H
#define SHIRONE_QT_UIMETRICS_H
#include <QtGlobal>

// Shared visual tokens; independent of viewport breakpoints.
namespace UiMetrics
{
    constexpr int PageWidth = 1536;
    constexpr int SidebarWidth = 280;
    constexpr int Gap = 16;
    constexpr int CardPadding = 12;
    constexpr int CardRadius = 16;

    namespace Scrolling
    {
        constexpr int WheelDurationMs = 180;
    }

    namespace Sidebar
    {
        constexpr int StickyTop = 80; // Shirone lg:top-20（5rem）。
    }

    namespace IconButton
    {
        constexpr int StandardSize = 40;
        constexpr int StandardIconSize = 20;
    } // namespace IconButton

    namespace ProfileLinks
    {
        constexpr int Gap = 8;
        constexpr int TopGap = 12;
        constexpr int BottomGap = 4;
    } // namespace ProfileLinks

    namespace Profile
    {
        constexpr int BioFontSize = 14;
        constexpr int BioLineHeight = 21;
    } // namespace Profile

    namespace Pagination
    {
        constexpr int PageSize = 8;
        constexpr int DesktopMinWidth = 640;
        constexpr int TargetSize = 48;
        constexpr int Radius = 12;
        constexpr int ArrowGap = 12;
        constexpr int NumberGap = 8;
        constexpr int EllipsisWidth = 24;
        constexpr qreal FontRem = 0.875;
        constexpr qreal IconRem = 1.5;
        constexpr int JumpWidthRem = 5;
        constexpr int AdjacentPages = 2;
    } // namespace Pagination

    namespace Banner
    {
        constexpr int PanelOverlap = 16;
        constexpr int CompactPanelOverlap = 7; // 0.5rem at the narrow layout's 14px root size.
        constexpr int TitleWeight = 700;
        constexpr int SubtitleWeight = 400;
        constexpr qreal TitleLineHeight = 1.1;
        constexpr qreal SubtitleLineHeightRem = 2;
        constexpr qreal TextGapRem = 0.75;
        constexpr qreal PaddingHorizontalRem = 1.5;
        constexpr int PaddingTopRem = 4;
        constexpr int PaddingBottomRem = 2;
        constexpr int ShadowOffsetY = 2;
        constexpr int ShadowBlur = 12;
    } // namespace Banner
} // namespace UiMetrics

#endif // SHIRONE_QT_UIMETRICS_H
