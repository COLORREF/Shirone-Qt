#include "ImageScaler.h"
#include <QtMath>

QImage ImageScaler::scale(const QImage &source, QSize target, qreal dpr, Fit fit, QPointF position)
{
    if (source.isNull() || target.isEmpty() || dpr <= 0)
        return {};
    const QSize pixels(qMax(1, qRound(target.width() * dpr)), qMax(1, qRound(target.height() * dpr)));
    QImage input = source;
    if (fit == Fit::Cover)
    {
        const qreal ratio = static_cast<qreal>(pixels.width()) / pixels.height();
        QSize crop = source.size();
        if (static_cast<qreal>(crop.width()) / crop.height() > ratio)
            crop.setWidth(qMax(1, qRound(crop.height() * ratio)));
        else
            crop.setHeight(qMax(1, qRound(crop.width() / ratio)));
        const int x = qRound((source.width() - crop.width()) * qBound(0.0, position.x(), 1.0));
        const int y = qRound((source.height() - crop.height()) * qBound(0.0, position.y(), 1.0));
        input = source.copy(QRect(QPoint(x, y), crop));
    }
    QImage result =
        input.scaled(pixels, fit == Fit::Cover ? Qt::IgnoreAspectRatio : Qt::KeepAspectRatio, Qt::SmoothTransformation);
    result.setDevicePixelRatio(dpr);
    return result;
}
