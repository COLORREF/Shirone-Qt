//
// Created by TX on 2026/6/13.
//

#include "ScrollAreaStyle.h"

#include <QScrollArea>
#include "Core/Defs.h"

int ScrollAreaStyle::pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const
{
    if (metric == PM_ScrollView_ScrollBarOverlap)
        return UiMetrics::ScrollBar::Extent;
    return QProxyStyle::pixelMetric(metric, option, widget);
}

ScrollAreaStyle::ScrollAreaStyle(QScrollArea *parent) :
    QProxyStyle(nullptr)
{
    setParent(parent);
}

void ScrollAreaStyle::drawPrimitive(PrimitiveElement, const QStyleOption *, QPainter *, const QWidget *) const {}

void ScrollAreaStyle::drawControl(ControlElement, const QStyleOption *, QPainter *, const QWidget *) const {}
