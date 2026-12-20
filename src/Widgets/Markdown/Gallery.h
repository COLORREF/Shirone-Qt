#pragma once

#include "Style.h"
#include <QImage>
#include <QJsonArray>
#include <QPointer>
#include <QWidget>

namespace Markdown
{
    class Lightbox;

    class Gallery final : public QWidget
    {
        Q_OBJECT
    public:
        explicit Gallery(const QJsonObject &block, QWidget *parent);
        int arrange(int width, const Style &style);
        void setImage(const QString &url, const QImage &image);
        void releaseOutside(const QRect &region);

    signals:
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
            QString url, lightUrl, darkUrl, alt, title;
            QSize size;
            QRect frame, caption;
            QImage image;
            bool requested = false, loaded = false;
        };
        friend class Lightbox;
        void request(int index);
        int hit(QPoint pos) const;

        QList<Tile> _tiles;
        Style _style;
        int _columns, _percent;
        double _aspect;
        bool _contain;
        int _hover = -1;
        QPointer<Lightbox> _lightbox;
    };
} // namespace Markdown
