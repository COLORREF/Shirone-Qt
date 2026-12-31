#pragma once
#include "Gallery.h"
#include "MediaControls.h"
#include <QTimer>

namespace Markdown
{
    class PhotoView;

    class Lightbox final : public MediaOverlay
    {
        Q_OBJECT
    public:
        Lightbox(QWidget *owner, const Style &style, QList<Photo> photos, int index, int preload);
        void open(const QRectF &source = {});
        void setThumbnail(const QString &url, const QImage &image);
        void setImage(const QString &url, const QImage &image, const QByteArray &animation = {});
        void setStyle(const Style &style);

    signals:
        void imageRequested(const QString &url, QObject *request);
        // 有独立缩略图的宿主按需提供底栏预览，其余沿用原图缩放。
        void thumbnailRequested(int index, const QString &url, QObject *request);

    private:
        class Decorations;
        void drawDecorations(QPainter &p) const;
        void resizeEvent(QResizeEvent *) override;
        void keyPressEvent(QKeyEvent *) override;
        void mousePressEvent(QMouseEvent *) override;
        void mouseMoveEvent(QMouseEvent *) override;
        void mouseReleaseEvent(QMouseEvent *) override;
        void wheelEvent(QWheelEvent *) override;
        void hideEvent(QHideEvent *) override;
        bool event(QEvent *) override;

        void arrange(int direction = 0);
        void select(int index);
        void fetch();
        void present(int direction = 0);
        void reset();
        void resetTransform();
        void updateFrame(bool animate = false);
        void zoomCentered(qreal factor);
        void zoom(qreal factor, QPointF anchor, bool animate = true);
        void toggleSize();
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

        PhotoView *_view;
        QMovie *_movie = nullptr;
        Decorations *_decorations;
        Style _style;
        QList<Photo> _photos;
        int _index, _preload;
        QHash<QString, QImage> _thumbnails;
        QHash<QString, QObject *> _pending, _thumbRequests;
        QSet<QString> _failed;
        QList<MediaButton *> _tools, _actions;
        MediaButton *_retry, *_play, *_fullscreen, *_prev, *_next;
        QRect _viewport, _strip, _caption;
        int _first = 0, _visible = 0, _thumb = 0, _hover = -1;
        bool _showThumbs, _drag = false;
        qreal _zoom = 1;
        int _rotation = 0, _flipX = 1, _flipY = 1;
        QPointF _pan, _start, _origin;
        QTimer _timer;
        Qt::WindowStates _initialState;
        bool _initialFullscreen;
    };
} // namespace Markdown
