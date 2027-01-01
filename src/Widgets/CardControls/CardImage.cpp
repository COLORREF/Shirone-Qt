#include "CardImage.h"
#include "PreviewImage.h"
#include <QWidget>

CardImage::CardImage(QWidget *owner, const QString &url, int maxSide, std::function<void()> failed) :
    _request(
        owner,
        [this, owner, maxSide, failed](const QImage &image, const QByteArray &) {
            _cache.setSource(scaledPreview(image, maxSide));
            owner->update();
            if (image.isNull() && failed)
                failed();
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
