#ifndef SHIRONE_QT_IMAGESCALER_H
#define SHIRONE_QT_IMAGESCALER_H
#include <QImage>
#include <QPointF>

namespace ImageScaler
{
    enum class Fit
    {
        Cover,
        Contain
    };

    // Pure operation. Target is logical pixels; result carries the requested DPR.
    QImage scale(const QImage &source, QSize target, qreal dpr, Fit fit = Fit::Cover, QPointF position = {0.5, 0.5});
} // namespace ImageScaler

#endif // SHIRONE_QT_IMAGESCALER_H
