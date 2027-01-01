#include "CardImage.h"
#include "PreviewImage.h"
#include <QWidget>

CardImage::CardImage(QWidget *owner, const QString &url, int maxSide) :
    _request(
        owner,
        [this, owner, maxSide](const QImage &image, const QByteArray &) {
            _cache.setSource(scaledPreview(image, maxSide));
            owner->update();
        },
        [this] { _cache.setSource({}); })
{
    _request.setSource(QUrl(url));
}

const QPixmap &CardImage::pixmap(QSize size, qreal dpr, ImageScaler::Fit fit) const
{
    _cache.rebuild(size, dpr, fit);
    return _cache.pixmap();
}
