#ifndef SHIRONE_QT_STARTUPRESOURCELOADER_H
#define SHIRONE_QT_STARTUPRESOURCELOADER_H

#include <QObject>
#include <QStringList>
#include <QUrl>
#include <functional>

// 一次启动批次。两个平台共用相同的逻辑路径和解析回调。
class StartupResourceLoader final : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;
    using Accept = std::function<bool(int, const QByteArray &)>;

    void load(const QUrl &baseUrl, const QStringList &paths, int timeoutMs, Accept accept);

signals:
    void ready();
    void failed(const QString &file);

private:
    int _pending = 0;
};

#endif // SHIRONE_QT_STARTUPRESOURCELOADER_H
