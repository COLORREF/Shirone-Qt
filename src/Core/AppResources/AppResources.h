#ifndef SHIRONE_QT_APPRESOURCES_H
#define SHIRONE_QT_APPRESOURCES_H
#include "Core/Defs.h"
#include "Core/Home/HomeTypes.h"
#include "Core/ResourcePath.h"
#include <QImage>
#include <QJsonObject>
#include <functional>
#include <QObject>

// 应用级资源单例：协调初始化并向控件提供统一的资源接口，独立于窗口生命周期。
class AppResources final : public QObject
{
    Q_OBJECT

public:
    static AppResources &instance();

    AppResources(const AppResources &) = delete;

    AppResources &operator=(const AppResources &) = delete;

    void initialize(const QUrl &baseUrl = ResourcePath::resolveServerUrl(QString()));

    [[nodiscard]] bool isReady() const
    {
        return _state == InitializationState::Ready;
    }

    [[nodiscard]] const Home::HomeData &home() const;

    [[nodiscard]] const QList<QUrl> &bannerImages(bool mobile, bool dark) const;

    [[nodiscard]] QUrl resourceUrl(const QUrl &url) const
    {
        return _baseUrl.resolved(url);
    }

    // 相同 URL 和超时的在途请求共享下载与解码。销毁 requester 即可取消自己的订阅。
    // 完成时发送 imageReady，下载/解码失败时发送空图。
    void requestImage(const QUrl &url, QObject *requester, int timeoutMs = ResourceDefaults::TimeoutMs);

    // 单次回调版。返回的请求对象属于 context，完成后自动释放，提前销毁可取消请求。
    QObject *loadImage(const QUrl &url, QObject *context,
                       std::function<void(const QImage &, const QByteArray &)> ready);

    void requestJson(const QUrl &url, QObject *requester, std::function<void(const QJsonObject &)> ready);

    void requestAlbum(const QString &id, QObject *requester,
                      std::function<void(const std::optional<Home::AlbumDetail> &)> ready);

signals:
    void ready();

    void failed(const QString &file);

    // image 是静态图或首帧。仅多帧图片附带编码数据，供需要播放的接收者使用。
    void imageReady(QObject *requester, const QUrl &url, const QImage &image, const QByteArray &animation);

private:
    AppResources();

    void onConfigReady();

    void onFontsReady();

    void onInitializationFailed(const QString &file);

    InitializationState _state = InitializationState::Idle;
    QUrl _baseUrl;
};

#endif // SHIRONE_QT_APPRESOURCES_H
