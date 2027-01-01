//
// Created by TX on 2026/6/25.
// 移植自 QWidget-FancyUI /src/Fancy/Widgets/ScrollBar/
//

#ifndef SHIRONE_QT_SCROLLBARSTYLE_H
#define SHIRONE_QT_SCROLLBARSTYLE_H

#include "Core/Defs.h"
#include <QProxyStyle>

class QScrollBar;

class ScrollBarStyle final : public QProxyStyle
{
    Q_OBJECT

public:
    explicit ScrollBarStyle(QScrollBar *parent);

    void drawComplexControl(ComplexControl control, const QStyleOptionComplex *option, QPainter *painter,
                            const QWidget *widget) const override;

    int pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const override;
    int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget,
                  QStyleHintReturn *data) const override;

    QRect subControlRect(ComplexControl control, const QStyleOptionComplex *option, SubControl subControl,
                         const QWidget *widget) const override;
    SubControl hitTestComplexControl(ComplexControl control, const QStyleOptionComplex *option, const QPoint &point,
                                     const QWidget *widget) const override;
};

#endif // SHIRONE_QT_SCROLLBARSTYLE_H
