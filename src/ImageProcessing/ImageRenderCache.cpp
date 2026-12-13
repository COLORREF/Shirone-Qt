#include "ImageRenderCache.h"

void ImageRenderCache::setSource(const QImage &source)
{
    _source = source;
    _pixmap = {};
    _target = {};
}

void ImageRenderCache::rebuild(QSize target, qreal dpr, ImageScaler::Fit fit, QPointF position)
{
    if (target == _target && dpr == _dpr && fit == _fit && position == _position)
        return;
    _pixmap = QPixmap::fromImage(ImageScaler::scale(_source, target, dpr, fit, position));
    _target = target;
    _dpr = dpr;
    _fit = fit;
    _position = position;
}
