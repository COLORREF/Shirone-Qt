#ifndef SHIRONE_QT_IMAGESCALER_H
#define SHIRONE_QT_IMAGESCALER_H
#include "Core/Defs.h"
#include <QImage>
#include <QPointF>

namespace ImageScaler
{

    // Pure operation. Target is logical pixels; result carries the requested DPR.
    QImage scale(const QImage &source, QSize target, qreal dpr, Fit fit = Fit::Cover,
                 QPointF position = ImageDefaults::Center);
} // namespace ImageScaler

#endif // SHIRONE_QT_IMAGESCALER_H
