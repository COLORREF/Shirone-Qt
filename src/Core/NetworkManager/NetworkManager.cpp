#include "NetworkManager.h"
#include <QCoreApplication>
#include <utility>

NetworkManager &NetworkManager::instance()
{
    static auto *manager = new NetworkManager;
    return *manager;
}

NetworkManager::NetworkManager() :
    QObject(qApp)
{}

QNetworkReply *NetworkManager::get(const QUrl &url, QObject *context, Callback callback, int timeoutMs)
{
    QNetworkRequest request(url);
    request.setTransferTimeout(timeoutMs);
    auto *reply = _network.get(request);
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    const auto delivery = connect(reply, &QNetworkReply::finished, reply, [reply, callback = std::move(callback)] {
        if (reply->error() != QNetworkReply::NoError)
        {
            if (reply->error() != QNetworkReply::OperationCanceledError)
                qWarning() << reply->url() << reply->errorString();
            callback({});
            return;
        }
        callback(reply->readAll());
    });
    connect(context, &QObject::destroyed, reply, [reply, delivery] {
        // 有些回复的 isFinished() 已为真，finished 信号仍在排队。先断开回调，再取消下载。
        QObject::disconnect(delivery);
        if (!reply->isFinished())
            reply->abort();
    });
    return reply;
}
