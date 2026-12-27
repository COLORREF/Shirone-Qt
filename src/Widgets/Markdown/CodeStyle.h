#ifndef SHIRONE_QT_MARKDOWN_CODESTYLE_H
#define SHIRONE_QT_MARKDOWN_CODESTYLE_H

#include <QColor>
#include <QStringView>

namespace Markdown::CodeStyle
{
    // 对应 Shirone 的 expressiveCodeShared、expressive-code.css 与 code-collapse.ts。
    inline constexpr qreal FontRem = .875;
    inline constexpr qreal LineRem = 1.5;
    inline constexpr qreal RadiusRem = .75;
    inline constexpr qreal PaddingRem = 1.35;
    inline constexpr qreal HeaderRem = 2.25;
    inline constexpr qreal TitleRem = .9;
    inline constexpr qreal BorderWidth = 1.5;
    inline constexpr qreal MarkerRem = .15;
    inline constexpr qreal MarkerRadiusRem = .2;
    inline constexpr int MinNumberDigits = 2, NumberPaddingChars = 2;
    inline constexpr qreal BadgeRem = .75;
    inline constexpr qreal BadgeHeightRem = 1.35;
    inline constexpr int ActionSize = 32;
    inline constexpr int ActionInset = 12;
    inline constexpr int CompactInset = 8;
    inline constexpr int ActionRadius = 8;
    inline constexpr int ScrollHeight = 8;
    inline constexpr int TabSpaces = 4;
    inline constexpr int CopyFeedbackMs = 1000;
    inline constexpr int CollapseThreshold = 20;
    inline constexpr int PreviewLines = 10;
    inline constexpr qreal FadeRem = 5.5;

    // Expressive Code 的 github-light / github-dark 样式。行标记是半透明色，叠在宿主背景上。
    inline QColor foreground(bool dark)
    {
        return dark ? 0xe1e4e8 : 0x24292e;
    }

    inline QColor titleForeground(bool dark)
    {
        return dark ? 0xe1e4e8 : 0x2f363d;
    }

    inline QColor gutter(bool dark)
    {
        return dark ? QColor(0x444d56) : QColor::fromRgba(0x4d1b1f23);
    }

    inline QColor separator(bool dark)
    {
        return QColor::fromRgba(dark ? 0x33444d56 : 0x331b1f23);
    }

    struct Marker
    {
        QColor fill, border, sign;
    };

    inline Marker marker(QStringView mark, bool dark)
    {
        if (mark == u"del")
            return {QColor::fromRgba(dark ? 0x80822c4d : 0x80fd9cba), QColor::fromRgba(0xd0af5573),
                    QColor::fromRgba(dark ? 0xd0e686a4 : 0xd0984060)};
        if (mark == u"ins")
            return {QColor::fromRgba(dark ? 0x80005a4a : 0x804cccb7), QColor::fromRgba(0xd0008371),
                    QColor::fromRgba(dark ? 0xd02fb6a2 : 0xd0006e5d)};
        return {QColor::fromRgba(dark ? 0x80005486 : 0x8057c3fd), QColor::fromRgba(0xd0007cb1), {}};
    }
} // namespace Markdown::CodeStyle

#endif
