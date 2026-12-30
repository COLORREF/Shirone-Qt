#pragma once

#include "Style.h"
#include <QPen>
#include <QTextCharFormat>

namespace Markdown::Typography
{
    // Qt 的字体后端会将点数换算为整数像素。保留小数字号对应的字形前进量，
    // 避免窄屏的 12.25px 正文、17.5px 标题在整行上累计取整误差。
    inline QFont sized(QFont font, qreal pixels)
    {
        const int rasterSize = qRound(pixels);
        font.setPixelSize(rasterSize);
        if (pixels != rasterSize)
            font.setLetterSpacing(QFont::PercentageSpacing, 100 * pixels / rasterSize);
        return font;
    }

    // 参考页在常规字形上加粗。深色背景的浅色字额外补偿灰度抗锯齿带来的笔画损失。
    inline QPen stroke(const QColor &ink, qreal pixels, bool bold, bool dark)
    {
        constexpr qreal boldEm = 1. / 24, lightInkEm = 1. / 48;
        const auto width = pixels * ((bold ? boldEm : 0) + (dark ? lightInkEm : 0));
        return QPen(ink, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    }
} // namespace Markdown::Typography
