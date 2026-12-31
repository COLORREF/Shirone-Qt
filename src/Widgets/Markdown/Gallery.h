#pragma once

#include "Style.h"
#include "../ImageViewport.h"
#include <QImage>
#include <QJsonArray>
#include <QWidget>

class QMovie;

namespace Markdown
{
    class MediaButton;
    QMovie *createMovie(const QByteArray &data, QObject *parent);

    struct Photo
    {
        QString url, caption;
        QImage image;
        QByteArray animation;
    };

    class Gallery final : public QWidget
    {
        Q_OBJECT
    public:
        explicit Gallery(const QJsonObject &block, QWidget *parent);
        int arrange(int width, const Style &style, QSize inlineExtent = {});
        QSize inlineSize(int available) const;
        void setImage(const QString &url, const QImage &image, const QByteArray &animation = {});
        bool isGrid() const
        {
            return _columns > 0;
        }
        QList<Photo> photos() const;
        QRect previewFrame(int index) const;
        void releaseOutside(const QRect &region);

    signals:
        void activated(int index);
        void linkActivated(const QString &href);
        void imageRequested(const QString &url, QObject *request);
        void heightChanged();

    protected:
        void paintEvent(QPaintEvent *event) override;
        void mouseMoveEvent(QMouseEvent *event) override;
        void mouseReleaseEvent(QMouseEvent *event) override;
        void leaveEvent(QEvent *) override;

    private:
        struct Tile
        {
            QString url, lightUrl, darkUrl, alt, title, href, tooltip;
            QSize size;
            QRect frame, caption;
            QImage image, thumbnail;
            QByteArray animation;
            QMovie *movie = nullptr;
            QObject *request = nullptr;
            MediaButton *retry = nullptr;

            void release();
        };
        QRect imageFrame(int index) const;
        void request(int index);
        void play(int index);
        void placeRetry(Tile &tile);
        int hit(QPoint pos) const;

        ImageViewport _viewport;
        QList<Tile> _tiles;
        Style _style;
        int _columns, _percent;
        QSize _display;
        double _aspect;
        bool _contain;
        int _hover = -1;
    };
} // namespace Markdown
