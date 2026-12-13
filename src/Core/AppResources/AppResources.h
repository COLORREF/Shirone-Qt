#ifndef SHIRONE_QT_APPRESOURCES_H
#define SHIRONE_QT_APPRESOURCES_H
#include "Core/Defs.h"
#include "AppResourceTypes.h"
#include "Core/Home/HomeTypes.h"
#include "Core/ResourcePath.h"
#include <QHash>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QObject>
#include <QPixmap>
#include <QPointer>

// 应用级资源单例：解析配置、注册字体并持有数据，独立于窗口生命周期。
class AppResources : public QObject
{
    Q_OBJECT

public:
    static AppResources &instance();

    AppResources(const AppResources &) = delete;

    AppResources &operator=(const AppResources &) = delete;

    void initialize(const QUrl &baseUrl = ResourcePath::resolveServerUrl(QString()));

    [[nodiscard]] bool isReady() const
    {
        return _ready;
    }

    [[nodiscard]] const Home::HomeData &home() const
    {
        return _home;
    }

    [[nodiscard]] const QList<QUrl> &bannerImages(bool mobile, bool dark) const;

    [[nodiscard]] QUrl resourceUrl(const QUrl &url) const
    {
        return _baseUrl.resolved(url);
    }

    // 始终发送 imageReady；下载/解码失败时发送空图，不区分错误原因。
    // needPixmap=true 时再发送 pixmapReady（失败时同样为空）。
    QNetworkReply *requestImage(const QUrl &url, QObject *requester, bool needPixmap = true,
                                int timeoutMs = ResourceDefaults::TimeoutMs);

signals:
    void ready();

    void failed(const QString &message);

    void pixmapReady(QObject *requester, const QUrl &url, const QPixmap &image);

    void imageReady(QObject *requester, const QUrl &url, const QImage &image);

private:
    AppResources();

    void fail(const QString &error);

    void applyConfig(ResourcePath::Server::ConfigId id, const QJsonDocument &json);

    void loadFonts();

    void finishInitialization();

private slots:
    void onResourceFinished(QNetworkReply *request, const QByteArray &bytes, const QString &error);

private:
    void deliverImage(const QImage &image, const QPointer<QObject> &requester, const QUrl &url, bool needPixmap);

    void convertPixmap(const QImage &image, const QPointer<QObject> &requester, const QUrl &url);

    struct ImageRequest
    {
        QPointer<QObject> requester;
        QUrl url;
        bool needPixmap;
    };

    QHash<QNetworkReply *, ResourcePath::Server::ConfigId> _configRequests;
    QHash<QNetworkReply *, QString> _fontRequests;
    QHash<QNetworkReply *, ImageRequest> _imageRequests;
    Home::HomeData _home;
    BannerSources _banner;
    QUrl _baseUrl;
    QJsonArray _fonts;
    bool _loading = false;
    bool _ready = false;
};

#endif // SHIRONE_QT_APPRESOURCES_H
