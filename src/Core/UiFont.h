#ifndef SHIRONE_QT_UIFONT_H
#define SHIRONE_QT_UIFONT_H
#include "Core/Defs.h"
#include <QFont>
#include <QPaintDevice>
#include <QStringList>

namespace UiFont
{
    struct Families
    {
        QStringList regular;
        QString medium;
        QStringList calendar;
        QStringList mono;
    };

    // 由 AppResources 在字体注册前设置，控件创建后只读。
    inline Families families;

    inline QString calendarFamilies()
    {
        const auto &names = families.calendar.isEmpty() ? families.regular : families.calendar;
        return "'" + names.join("','") + "'";
    }

    // 灰度抗锯齿避免小字号的彩色边缘，无 hinting 保留矢量轮廓。
    inline QFont make(int pixels, QFont::Weight weight = UiMetrics::Font::DefaultWeight)
    {
        QFont font;
        auto names = families.regular;
        if (weight == QFont::Medium && !families.medium.isEmpty())
            names.prepend(families.medium);
        if (!names.isEmpty())
            font.setFamilies(names);
        font.setPixelSize(pixels);
        font.setWeight(weight);
        font.setStyleStrategy(static_cast<QFont::StyleStrategy>(QFont::PreferAntialias | QFont::NoSubpixelAntialias));
        font.setHintingPreference(QFont::PreferNoHinting);
        return font;
    }
    // QFont 的像素字号只支持整数，通过设备 DPI 换算点数保留 CSS 的小数字号。
    inline QFont make(qreal pixels, QFont::Weight weight, const QPaintDevice *device)
    {
        auto font = make(qRound(pixels), weight);
        font.setPointSizeF(pixels * UiMetrics::Font::PointsPerInch / device->logicalDpiY());
        return font;
    }
} // namespace UiFont

#endif // SHIRONE_QT_UIFONT_H
