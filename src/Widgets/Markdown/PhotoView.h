#pragma once
#include <QQuickWidget>
#include <QVariantAnimation>

namespace Markdown
{
    class PhotoView final : public QQuickWidget
    {
        Q_OBJECT
    public:
        explicit PhotoView(QWidget *parent);
        void captureBackdrop();
        void reveal(const QRectF &source, const QImage &controls);
        void finishAnimations();
        void setPhoto(const QImage &image, int direction = 0);
        void setMovieFrame(const QImage &image);
        void setFrame(const QRectF &frame, int rotation, int flipX, int flipY, bool animate);

    signals:
        void revealed();

    private:
        class TextureLayer;
        struct Frame
        {
            QPointF center;
            qreal scale = 1, angle = 0, flipX = 1, flipY = 1, opacity = 1;
        };

        void resizeEvent(QResizeEvent *event) override;
        void fitBackdrop();
        void transform(qreal progress);
        void positionItems();

        TextureLayer *_backdrop, *_current, *_previous, *_controls;
        Frame _from, _shown, _target;
        QPointF _previousCenter;
        int _direction = 0;
        QVariantAnimation _motion, _reveal, _slide;
    };
} // namespace Markdown
