#ifndef SHIRONE_QT_NETWORKMANAGER_H
#define SHIRONE_QT_NETWORKMANAGER_H

#include "Core/Defs.h"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <functional>

class NetworkManager final : public QObject
{
    Q_OBJECT

public:
    static NetworkManager &instance();

    using Callback = std::function<void(const QByteArray &)>;

    // 失败返回空数据，context 销毁时取消下载且不再回调。句柄只在请求期间有效。
    QNetworkReply *get(const QUrl &url, QObject *context, Callback callback,
                       int timeoutMs = ResourceDefaults::TimeoutMs);

private:
    NetworkManager();

    QNetworkAccessManager _network;
};

#endif // SHIRONE_QT_NETWORKMANAGER_H
