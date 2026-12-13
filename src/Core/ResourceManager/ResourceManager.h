#ifndef SHIRONE_QT_RESOURCEMANAGER_H
#define SHIRONE_QT_RESOURCEMANAGER_H
#include "Core/Defs.h"
#include <QObject>
#include <QUrl>
#include <QNetworkReply>

class QNetworkAccessManager;

// 只负责异步下载字节，不解析配置、不解码图片、不持有 UI 数据。
class ResourceManager : public QObject
{
    Q_OBJECT

public:
    static ResourceManager &manager();

    ~ResourceManager() override;

    ResourceManager(const ResourceManager &) = delete;

    ResourceManager &operator=(const ResourceManager &) = delete;

    // 返回请求句柄用于取消；下载完成统一由 resourceFinished 通知。
    QNetworkReply *loadResource(const QUrl &url, QObject *context, int timeoutMs = ResourceDefaults::TimeoutMs);

signals:
    void resourceFinished(QNetworkReply *request, const QByteArray &bytes, const QString &error);

private slots:
    void onReplyFinished();

private:
    explicit ResourceManager(QObject *parent = nullptr);

    QNetworkAccessManager *_network;
};
#endif
