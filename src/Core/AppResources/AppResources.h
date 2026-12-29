#ifndef SHIRONE_QT_APPRESOURCES_H
#define SHIRONE_QT_APPRESOURCES_H
#include "Core/Defs.h"
#include "Core/Home/HomeTypes.h"
#include "Core/ResourcePath.h"
#include <QImage>
#include <QJsonObject>
#include <functional>
#include <QNetworkReply>
#include <QObject>
#include <QPixmap>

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

    // 始终发送 imageReady；下载/解码失败时发送空图，不区分错误原因。
    // needPixmap=true 时再发送 pixmapReady（失败时同样为空）。
    QNetworkReply *requestImage(const QUrl &url, QObject *requester, bool needPixmap = true,
                                int timeoutMs = ResourceDefaults::TimeoutMs);

    void requestJson(const QUrl &url, QObject *requester, std::function<void(const QJsonObject &)> ready);

signals:
    void ready();

    void failed();

    void pixmapReady(QObject *requester, const QUrl &url, const QPixmap &image);

    // image 是静态图或首帧。仅多帧图片附带编码数据，供需要播放的接收者使用。
    void imageReady(QObject *requester, const QUrl &url, const QImage &image, const QByteArray &animation);

private:
    AppResources();

    void onConfigReady();

    void onFontsReady();

    void onInitializationFailed();

    InitializationState _state = InitializationState::Idle;
    QUrl _baseUrl;
};

#endif // SHIRONE_QT_APPRESOURCES_H
