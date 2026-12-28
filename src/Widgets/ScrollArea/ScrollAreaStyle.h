//
// Created by TX on 2026/6/13.
//

#ifndef SHIRONE_QT_SCROLLAREASTYLE_H
#define SHIRONE_QT_SCROLLAREASTYLE_H

#include <QProxyStyle>
class QScrollArea;

class ScrollAreaStyle : public QProxyStyle
{
    Q_OBJECT

public:
    explicit ScrollAreaStyle(QScrollArea *parent);

    int pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const override;
    void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                       const QWidget *widget) const override;

    void drawControl(ControlElement element, const QStyleOption *option, QPainter *painter,
                     const QWidget *widget) const override;
};

#endif // SHIRONE_QT_SCROLLAREASTYLE_H
