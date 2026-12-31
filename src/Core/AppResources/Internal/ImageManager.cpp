#include "ImageManager.h"
#include "Core/NetworkManager/NetworkManager.h"
#include <QApplication>
#include <QBuffer>
#include <QImageReader>
#include <QPointer>
#include <algorithm>
#include <utility>
#if QT_CONFIG(thread)
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>
#endif

struct ImageManager::Request final : QObject
{
    Request(const QUrl &url, int timeoutMs, QObject *parent) :
        QObject(parent),
        url(url),
        timeoutMs(timeoutMs)
    {}

    const QUrl url;
    const int timeoutMs;
    QList<QPointer<QObject>> subscribers;
    bool decoding = false;
};

ImageManager &ImageManager::instance()
{
    static auto *manager = new ImageManager;
    return *manager;
}

ImageManager::ImageManager() :
    QObject(qApp)
{}

void ImageManager::requestImage(const QUrl &url, QObject *requester, int timeoutMs)
{
    if (!requester)
        return;
    const auto it = std::find_if(_requests.cbegin(), _requests.cend(), [&](const Request *request) {
        return request->url == url && request->timeoutMs == timeoutMs;
    });
    const bool fresh = it == _requests.cend();
    auto *request = fresh ? new Request(url, timeoutMs, this) : *it;
    request->subscribers.append(requester);
    connect(requester, &QObject::destroyed, request, [this, request](QObject *owner) {
        request->subscribers.removeIf([owner](const auto &s) { return !s || s == owner; });
        // 已提交的解码无法中断，保留任务占位直到完成，期间仍可加入相同请求。
        if (request->subscribers.isEmpty() && !request->decoding)
            finish(request, {});
    });
    if (fresh)
    {
        _requests.append(request);
        if (_requests.size() <= MaxActive)
            start(request);
    }
}

void ImageManager::start(Request *request)
{
    NetworkManager::instance().get(
        request->url, request,
        [this, request](const QByteArray &bytes) {
            if (bytes.isEmpty())
                finish(request, {});
            else
                decodeImage(request, bytes);
        },
        request->timeoutMs);
}

void ImageManager::decodeImage(Request *request, const QByteArray &bytes)
{
    request->decoding = true;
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
    connect(watcher, &QFutureWatcher<Decoded>::finished, this, [this, watcher, request] {
        watcher->deleteLater();
        finish(request, watcher->result());
    });
    watcher->setFuture(QtConcurrent::run(decode));
#else
    // 单线程套件没有工作线程，直接在下载完成的回调中解码。
    finish(request, decode());
#endif
}

void ImageManager::finish(Request *request, const Decoded &result)
{
    // 通知前移除任务，避免回调中的新请求或接收者析构影响本次分发。
    const auto url = request->url;
    const auto subscribers = std::move(request->subscribers);
    const auto index = _requests.indexOf(request);
    _requests.removeAt(index);
    delete request;
    if (index < MaxActive && _requests.size() >= MaxActive)
        start(_requests.at(MaxActive - 1));

    for (const auto &subscriber: subscribers)
        if (subscriber)
            emit imageReady(subscriber, url, result.image, result.animation);
}
