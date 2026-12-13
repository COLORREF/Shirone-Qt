//
// Created by TX on 2026/6/26.
//

#include "ShironeButton.h"
#include "ShironeButtonStyle.h"

#include <QtMath>

ShironeButton::ShironeButton(QWidget *parent) :
    QPushButton(parent)
{
    setStyle(new ShironeButtonStyle(this));
    setCursor(Qt::PointingHandCursor);
}

void ShironeButton::setCornerRadius(const int radius)
{
    if (auto *s = qobject_cast<ShironeButtonStyle *>(style()))
        s->setCornerRadius(radius);
}

int ShironeButton::cornerRadius() const
{
    if (const auto *s = qobject_cast<ShironeButtonStyle *>(style()))
        return s->cornerRadius();
    return 0;
}
