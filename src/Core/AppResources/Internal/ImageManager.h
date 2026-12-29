#ifndef SHIRONE_QT_IMAGEMANAGER_H
#define SHIRONE_QT_IMAGEMANAGER_H

#include "Core/Defs.h"
#include <QImage>
#include <QNetworkReply>
#include <QPixmap>
#include <QPointer>

class ImageManager final : public QObject
{
    Q_OBJECT

public:
    static ImageManager &instance();

    QNetworkReply *requestImage(const QUrl &url, QObject *requester, bool needPixmap = true,
                                int timeoutMs = ResourceDefaults::TimeoutMs);

signals:
    void pixmapReady(QObject *requester, const QUrl &url, const QPixmap &image);

    void imageReady(QObject *requester, const QUrl &url, const QImage &image, const QByteArray &animation);

private:
    ImageManager();

    void decodeImage(const QByteArray &bytes, const QPointer<QObject> &requester, const QUrl &url, bool needPixmap);

    struct Decoded
    {
        QImage image;
        QByteArray animation;
    };
    void deliverImage(const Decoded &result, const QPointer<QObject> &requester, const QUrl &url, bool needPixmap);

    void convertPixmap(const QImage &image, const QPointer<QObject> &requester, const QUrl &url);
};

#endif // SHIRONE_QT_IMAGEMANAGER_H
