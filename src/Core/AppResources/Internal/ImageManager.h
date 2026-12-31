#ifndef SHIRONE_QT_IMAGEMANAGER_H
#define SHIRONE_QT_IMAGEMANAGER_H

#include <QImage>
#include <QList>
#include <QObject>
#include <QUrl>

class ImageManager final : public QObject
{
    Q_OBJECT

public:
    static ImageManager &instance();

    void requestImage(const QUrl &url, QObject *requester, int timeoutMs);

signals:
    void imageReady(QObject *requester, const QUrl &url, const QImage &image, const QByteArray &animation);

private:
    ImageManager();

    struct Request;
    struct Decoded
    {
        QImage image;
        QByteArray animation;
    };
    void start(Request *request);
    void decodeImage(Request *request, const QByteArray &bytes);
    void finish(Request *request, const Decoded &result);

    // 队首的 MaxActive 项正在下载或解码，其余按加入顺序等待。
    static constexpr int MaxActive = 4;
    QList<Request *> _requests;
};

#endif // SHIRONE_QT_IMAGEMANAGER_H
