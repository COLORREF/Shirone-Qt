#ifndef SHIRONE_QT_SVGICON_H
#define SHIRONE_QT_SVGICON_H
#include "Core/Defs.h"
#include <QColor>
#include <QRectF>
#include <QString>
class QPainter;

// 参考项目 SVG 图标的资源映射、主题着色与 DPR 感知显示缓存。
class SvgIcon
{
public:
    using Kind = UiMetrics::IconKind;

    static QString resourcePath(Kind icon);

    static void paint(QPainter &painter, Kind icon, const QRectF &rect, QColor color);
};

#endif // SHIRONE_QT_SVGICON_H
