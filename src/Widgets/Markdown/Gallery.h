#pragma once

#include "Style.h"
#include <QImage>
#include <QJsonArray>
#include <QWidget>

namespace Markdown
{
    class MediaButton;
    struct Photo
    {
        QString url, caption;
        QImage image;
    };

    class Gallery final : public QWidget
    {
        Q_OBJECT
    public:
        explicit Gallery(const QJsonObject &block, QWidget *parent);
        int arrange(int width, const Style &style);
        void setImage(const QString &url, const QImage &image);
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
        void imageRequested(const QString &url);
        void heightChanged();

    protected:
        void paintEvent(QPaintEvent *event) override;
        void mouseMoveEvent(QMouseEvent *event) override;
        void mouseReleaseEvent(QMouseEvent *event) override;
        void leaveEvent(QEvent *) override;
        void hideEvent(QHideEvent *) override;

    private:
        struct Tile
        {
            QString url, lightUrl, darkUrl, alt, title, href, tooltip;
            QSize size;
            QRect frame, caption;
            QImage image;
            bool requested = false;
            MediaButton *retry = nullptr;
        };
        QRect imageFrame(int index) const;
        void request(int index);
        void placeRetry(Tile &tile);
        int hit(QPoint pos) const;

        QList<Tile> _tiles;
        Style _style;
        int _columns, _percent;
        double _aspect;
        bool _contain;
        int _hover = -1;
    };
} // namespace Markdown
