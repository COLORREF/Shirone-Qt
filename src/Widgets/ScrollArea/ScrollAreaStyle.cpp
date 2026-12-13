//
// Created by TX on 2026/6/13.
//

#include "ScrollAreaStyle.h"

#include <QScrollArea>

ScrollAreaStyle::ScrollAreaStyle(QScrollArea *parent) :
    QProxyStyle(nullptr)
{
    setParent(parent);
}

void ScrollAreaStyle::drawPrimitive(PrimitiveElement, const QStyleOption *, QPainter *, const QWidget *) const {}

void ScrollAreaStyle::drawControl(ControlElement, const QStyleOption *, QPainter *, const QWidget *) const {}
