#ifndef SHIRONE_QT_IMAGERENDERCACHE_H
#define SHIRONE_QT_IMAGERENDERCACHE_H
#include "ImageScaler.h"
#include <QPixmap>

// One GUI-thread image slot. The widget owns scheduling and debounce.
class ImageRenderCache
{
public:
    void setSource(const QImage &source);

    [[nodiscard]] bool hasSource() const
    {
        return !_source.isNull();
    }

    void rebuild(QSize target, qreal dpr, ImageScaler::Fit fit = ImageScaler::Fit::Cover,
                 QPointF position = ImageDefaults::Center);

    [[nodiscard]] const QPixmap &pixmap() const
    {
        return _pixmap;
    }

private:
    QImage _source;
    QPixmap _pixmap;
    QSize _target;
    qreal _dpr = 0;
    ImageScaler::Fit _fit = ImageScaler::Fit::Cover;
    QPointF _position;
};

#endif // SHIRONE_QT_IMAGERENDERCACHE_H
