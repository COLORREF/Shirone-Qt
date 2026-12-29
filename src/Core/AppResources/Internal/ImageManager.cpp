#include "ImageManager.h"
#include "Core/NetworkManager/NetworkManager.h"
#include <QApplication>
#include <QBuffer>
#include <QImageReader>
#if QT_CONFIG(thread)
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>
#include <private/qguiapplication_p.h>
#include <qpa/qplatformintegration.h>
#endif

ImageManager &ImageManager::instance()
{
    static auto *manager = new ImageManager;
    return *manager;
}

ImageManager::ImageManager() :
    QObject(qApp)
{}

QNetworkReply *ImageManager::requestImage(const QUrl &url, QObject *requester, bool needPixmap, int timeoutMs)
{
    return NetworkManager::instance().get(
        url, requester,
        [this, receiver = QPointer<QObject>(requester), url, needPixmap](const QByteArray &bytes) {
            if (bytes.isEmpty())
                deliverImage({}, receiver, url, needPixmap);
            else
                decodeImage(bytes, receiver, url, needPixmap);
        },
        timeoutMs);
}

void ImageManager::decodeImage(const QByteArray &bytes, const QPointer<QObject> &requester, const QUrl &url,
                               bool needPixmap)
{
    const auto decode = [bytes] {
        QBuffer data;
        data.setData(bytes);
        data.open(QIODevice::ReadOnly);
        QImageReader reader(&data);
        Decoded result{reader.read(), {}};
        // 由格式插件判断帧数，兼容无扩展名地址和静态 WebP。
        if (!result.image.isNull() && reader.supportsAnimation() && reader.imageCount() > 1)
            result.animation = bytes;
        return result;
    };
#if QT_CONFIG(thread)
    auto *watcher = new QFutureWatcher<Decoded>(this);
    connect(watcher, &QFutureWatcher<Decoded>::finished, this, [this, watcher, requester, url, needPixmap] {
        watcher->deleteLater();
        deliverImage(watcher->result(), requester, url, needPixmap);
    });
    watcher->setFuture(QtConcurrent::run(decode));
#else
    // 单线程套件没有工作线程，直接在下载完成的回调中解码。
    deliverImage(decode(), requester, url, needPixmap);
#endif
}

void ImageManager::deliverImage(const Decoded &result, const QPointer<QObject> &requester, const QUrl &url,
                                bool needPixmap)
{
    if (!requester)
        return;
    emit imageReady(requester, url, result.image, result.animation);
    // 接收 imageReady 的槽可能销毁请求者，此时不再安排转换。
    if (needPixmap && requester)
        convertPixmap(result.image, requester, url);
}

void ImageManager::convertPixmap(const QImage &image, const QPointer<QObject> &requester, const QUrl &url)
{
    if (image.isNull())
    {
        emit pixmapReady(requester, url, {});
        return;
    }
#if QT_CONFIG(thread)
    const auto *integration = QGuiApplicationPrivate::platformIntegration();
    if (!integration || !integration->hasCapability(QPlatformIntegration::ThreadedPixmaps))
    {
        // 不支持工作线程 QPixmap 的平台必须在 GUI 线程转换。
        emit pixmapReady(requester, url, QPixmap::fromImage(image));
        return;
    }
    auto *watcher = new QFutureWatcher<QPixmap>(this);
    connect(watcher, &QFutureWatcher<QPixmap>::finished, this, [this, watcher, requester, url] {
        watcher->deleteLater();
        if (requester)
            emit pixmapReady(requester, url, watcher->result());
    });
    watcher->setFuture(QtConcurrent::run([image] { return QPixmap::fromImage(image); }));
#else
    emit pixmapReady(requester, url, QPixmap::fromImage(image));
#endif
}
