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
    inline constexpr qreal HeaderRem = 2.5;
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

    inline QColor ansi(int index, bool dark)
    {
        constexpr unsigned lightColors[] = {0x24292e, 0xb31d28, 0x22863a, 0x735c0f, 0x005cc5, 0x6f42c1,
                                            0x1b7c83, 0x6a737d, 0x586069, 0xd73a49, 0x28a745, 0xb08800,
                                            0x0366d6, 0x8a63d2, 0x3192aa, 0x959da5};
        constexpr unsigned darkColors[] = {0x1b1f23, 0xf97583, 0x85e89d, 0xffea7f, 0x79b8ff, 0xb392f0,
                                           0x56d4dd, 0xd1d5da, 0x6a737d, 0xfdaeb7, 0xbef5cb, 0xfff5b1,
                                           0xc8e1ff, 0xd1bcf9, 0xb3f0ff, 0xffffff};
        index = qBound(0, index, 255);
        if (index < 16)
            return dark ? darkColors[index] : lightColors[index];
        if (index >= 232)
        {
            const int gray = 8 + 10 * (index - 232);
            return QColor(gray, gray, gray);
        }
        auto channel = [](int n) { return n ? 55 + 40 * n : 0; };
        index -= 16;
        return QColor(channel(index / 36), channel(index / 6 % 6), channel(index % 6));
    }

    // GitHub Light/Dark 的语义色独立于站点色相。框架、按钮和选区使用宿主主题。
    inline QColor syntax(QStringView kind, bool dark)
    {
        if (kind == u"keyword" || kind == u"operator")
            return dark ? 0xf97583 : 0xd73a49;
        if (kind == u"string")
            return dark ? 0x9ecbff : 0x032f62;
        if (kind == u"number" || kind == u"constant")
            return dark ? 0x79b8ff : 0x005cc5;
        if (kind == u"comment")
            return dark ? 0x959da5 : 0x6a737d;
        if (kind == u"function" || kind == u"type")
            return dark ? 0xb392f0 : 0x6f42c1;
        if (kind == u"variable")
            return dark ? 0xffab70 : 0xe36209;
        if (kind == u"tag")
            return dark ? 0x85e89d : 0x22863a;
        return dark ? 0xe1e4e8 : 0x24292e;
    }

    inline QColor marker(QStringView mark, bool dark, int alpha = 255)
    {
        const int hue = mark == u"del" ? 0 : mark == u"ins" ? 180 : 250;
        return QColor::fromHsl(hue, 166, dark ? 165 : 100, alpha);
    }
} // namespace Markdown::CodeStyle

#endif
