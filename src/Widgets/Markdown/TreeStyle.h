#pragma once
#include "Style.h"

namespace Markdown::TreeStyle
{
    // 对应参考站 trees.css 的固定 M3 间距与随根字号变化的分栏尺寸。
    inline constexpr int Border = 1, Radius = 16, DialogRadius = 28, RowRadius = 8;
    inline constexpr int Header = 36, Action = 24, HeaderIcon = 20, HeaderInset = 12;
    inline constexpr int Gap = 4, Padding = 8, Glyph = 16, Row = 28, NavRow = 24;
    inline constexpr int Indent = 25, NavIndent = 17;
    inline constexpr int LabelSize = 14, SmallSize = 12;
    inline constexpr int CommentBreakpoint = 576;
    inline constexpr qreal CommentFraction = .4;
    inline constexpr qreal Selected = .05, Hover = .08, Added = .12, Deleted = .10;
    inline constexpr int BodyHeight = 420, MinBodyRem = 18, MaxCodeRem = 28, MaxNavRem = 10;
    inline constexpr int NavRem = 14, DialogNavRem = 18, DialogMaxNavRem = 14;
    inline constexpr int DialogWidthRem = 86, DialogHeightRem = 58;
    inline constexpr qreal DialogWidth = .94, DialogHeight = .90, DialogNavHeight = .30, Scrim = .48;
} // namespace Markdown::TreeStyle
