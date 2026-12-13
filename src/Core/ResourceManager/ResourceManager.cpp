#include "ResourceManager.h"
#include <QCoreApplication>
#include <QNetworkAccessManager>
#include <QNetworkReply>

ResourceManager &ResourceManager::manager()
{
    static auto *inst = new ResourceManager(qApp);
    return *inst;
}

ResourceManager::~ResourceManager()
{
    // AppResources 独立于窗口存活；退出应用时先断开信号连接，再取消在途下载。
    for (auto *reply: _network->findChildren<QNetworkReply *>())
    {
        reply->disconnect();
        reply->abort();
    }
}

// 配置、字体和图片共用此入口；context 销毁后断开接收连接并取消请求。
QNetworkReply *ResourceManager::loadResource(const QUrl &url, QObject *context, int timeoutMs)
{
    QNetworkRequest request(url);
    request.setTransferTimeout(timeoutMs);
    auto *reply = _network->get(request);
    connect(context, &QObject::destroyed, reply, [this, reply, context] {
        QObject::disconnect(this, nullptr, context, nullptr);
        reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, &ResourceManager::onReplyFinished);
    return reply;
}

void ResourceManager::onReplyFinished()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    const QString error = reply->error() == QNetworkReply::NoError
                              ? QString()
                              : QStringLiteral("无法读取 %1：%2").arg(reply->url().toString(), reply->errorString());
    const auto bytes = error.isEmpty() ? reply->readAll() : QByteArray();
    reply->deleteLater();
    emit resourceFinished(reply, bytes, error);
}

ResourceManager::ResourceManager(QObject *parent) :
    QObject(parent),
    _network(new QNetworkAccessManager(this))
{}
