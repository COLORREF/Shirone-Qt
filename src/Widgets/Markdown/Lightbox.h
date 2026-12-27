#pragma once
#include "Gallery.h"
#include "MediaControls.h"
#include <QTimer>
#include <QVariantAnimation>

namespace Markdown
{
    class Lightbox final : public MediaOverlay
    {
        Q_OBJECT
    public:
        Lightbox(QWidget *owner, const Style &style, QList<Photo> photos, int index, int preload);
        void setImage(const QString &url, const QImage &image);
        void setStyle(const Style &style);

    signals:
        void imageRequested(const QString &url);

    private:
        void paintEvent(QPaintEvent *) override;
        void resizeEvent(QResizeEvent *) override;
        void keyPressEvent(QKeyEvent *) override;
        void mousePressEvent(QMouseEvent *) override;
        void mouseMoveEvent(QMouseEvent *) override;
        void mouseReleaseEvent(QMouseEvent *) override;
        void wheelEvent(QWheelEvent *) override;
        void hideEvent(QHideEvent *) override;
        bool event(QEvent *) override;

        void arrange();
        void select(int index);
        void fetch();
        void reset();
        void zoom(qreal factor, QPointF anchor);
        void toggleSize(QPointF anchor);
        void rotate(int angle);
        void constrain();
        void togglePlay();
        void toggleFullscreen();
        bool fullscreen() const;
        qreal actualZoom() const;
        QSizeF fittedSize() const;
        QRectF target() const;
        void drawThumbs(QPainter &p) const;
        int thumbAt(QPoint point) const;

        Style _style;
        QList<Photo> _photos;
        int _index, _preload;
        QHash<QString, QImage> _thumbnails;
        QSet<QString> _pending, _failed;
        QList<MediaButton *> _tools, _actions;
        MediaButton *_play, *_fullscreen, *_prev, *_next;
        QRect _viewport, _strip, _caption;
        int _first = 0, _visible = 0, _thumb = 0, _hover = -1;
        bool _showThumbs, _drag = false;
        qreal _zoom = 1;
        int _rotation = 0, _flipX = 1, _flipY = 1;
        QPointF _pan, _start, _origin;
        QTimer _timer;
        QVariantAnimation _slide;
        QImage _previous;
        int _direction = 1;
        Qt::WindowStates _initialState;
        bool _initialFullscreen;
    };
} // namespace Markdown
