#include "PhotoView.h"
#include <QPainter>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGImageNode>
#include <cmath>

namespace Markdown
{
    namespace
    {
        constexpr qreal Shade = 0.88;
        constexpr int RevealMs = 350, ZoomInUpMs = 300;

        QEasingCurve cssEase()
        {
            QEasingCurve easing(QEasingCurve::BezierSpline);
            easing.addCubicBezierSegment({.25, .1}, {.25, 1}, {1, 1});
            return easing;
        }

        // Fancybox 的单位质量弹簧在首次到达目标时停止。按 60 Hz 采样，
        // 由 Qt 按实际经过的时间插值，掉帧或高刷新率不会改变动画时长。
        void spring(QVariantAnimation &animation, qreal tension, qreal friction)
        {
            constexpr int hz = 60;
            QList<qreal> values{0};
            qreal x = 0, velocity = 0;
            while (x < .999)
            {
                velocity += ((1 - x) * tension - velocity * friction) / hz;
                x += velocity / hz;
                values.append(qMin(x, 1.));
            }
            values.last() = 1;
            const int steps = values.size() - 1;
            QVariantAnimation::KeyValues keys;
            for (int i = 0; i <= steps; ++i)
                keys.append({qreal(i) / steps, values[i]});
            animation.setKeyValues(keys);
            animation.setEasingCurve(QEasingCurve::Linear);
            animation.setDuration(qRound(1000. * steps / hz));
        }
    } // namespace

    // 保留当前帧供场景图重建使用，视图变换本身不重新上传纹理。
    class PhotoView::TextureLayer final : public QQuickItem
    {
    public:
        explicit TextureLayer(QQuickItem *parent, bool mipmaps = true) :
            QQuickItem(parent),
            _mipmaps(mipmaps)
        {
            setFlag(ItemHasContents);
        }

        const QImage &image() const
        {
            return _image;
        }

        void setImage(const QImage &image)
        {
            _image = image;
            _dirty = true;
            update();
        }

        void setTransform(const QTransform &transform)
        {
            _matrix = QMatrix4x4(transform);
            update();
        }

    private:
        QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override
        {
            auto *node = static_cast<QSGTransformNode *>(old);
            if (_dirty)
            {
                delete node;
                node = nullptr;
                _dirty = false;
            }
            if (_image.isNull())
                return nullptr;
            if (!node)
            {
                QQuickWindow::CreateTextureOptions options;
                if (_mipmaps)
                    options |= QQuickWindow::TextureHasMipmaps;
                auto *texture = window()->createTextureFromImage(_image, options);
                if (!texture)
                    return nullptr;
                auto *image = window()->createImageNode();
                image->setOwnsTexture(true);
                image->setTexture(texture);
                image->setFiltering(QSGTexture::Linear);
                if (_mipmaps)
                    image->setMipmapFiltering(QSGTexture::Linear);
                image->setRect(-_image.width() / 2., -_image.height() / 2., _image.width(), _image.height());
                node = new QSGTransformNode;
                node->appendChildNode(image);
            }
            node->setMatrix(_matrix);
            return node;
        }

        QImage _image;
        QMatrix4x4 _matrix;
        const bool _mipmaps;
        bool _dirty = false;
    };

    PhotoView::PhotoView(QWidget *parent) :
        QQuickWidget(parent)
    {
        setFocusPolicy(Qt::NoFocus);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        // 场景已包含完整背景，让 Qt 跳过下层文章与动态纹理的重绘。
        setAttribute(Qt::WA_OpaquePaintEvent);
        setClearColor(Qt::black);
        setResizeMode(SizeRootObjectToView);
        auto *root = new QQuickItem;
        root->setSize(size());
        setContent({}, nullptr, root);
        _backdrop = new TextureLayer(root, false);
        _backdrop->setOpacity(1 - Shade);
        _previous = new TextureLayer(root);
        _current = new TextureLayer(root);
        _controls = new TextureLayer(root, false);

        _reveal.setDuration(RevealMs);
        _reveal.setEasingCurve(cssEase());
        _reveal.setStartValue(0.);
        _reveal.setEndValue(1.);
        connect(&_reveal, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            const auto opacity = value.toReal();
            _backdrop->setOpacity(1 - Shade * opacity);
            _controls->setOpacity(opacity);
        });
        connect(&_reveal, &QVariantAnimation::finished, this, [this] {
            _controls->setImage({});
            emit revealed();
        });
        connect(&_motion, &QVariantAnimation::valueChanged, this,
                [this](const QVariant &value) { transform(value.toReal()); });
        _slide.setDuration(250);
        _slide.setEasingCurve(QEasingCurve::OutCubic);
        _slide.setStartValue(0.);
        _slide.setEndValue(1.);
        connect(&_slide, &QVariantAnimation::valueChanged, this, &PhotoView::positionItems);
        connect(&_slide, &QVariantAnimation::finished, this, [this] {
            _previous->setImage({});
            positionItems();
        });
    }

    void PhotoView::resizeEvent(QResizeEvent *event)
    {
        QQuickWidget::resizeEvent(event);
        finishAnimations();
        fitBackdrop();
    }

    void PhotoView::captureBackdrop()
    {
        auto *host = QWidget::window();
        QImage image(host->size(), QImage::Format_RGB32);
        image.fill(Qt::black);
        host->render(&image);
        _backdrop->setImage(image);
        fitBackdrop();
    }

    void PhotoView::fitBackdrop()
    {
        const QSizeF size = _backdrop->image().size();
        if (size.isEmpty())
            return;
        _backdrop->setPosition(QRectF(rect()).center());
        _backdrop->setTransform(QTransform::fromScale(width() / size.width(), height() / size.height()));
    }

    void PhotoView::reveal(const QRectF &source, const QImage &controls)
    {
        _backdrop->setOpacity(1);
        _controls->setImage(controls);
        _controls->setPosition(QRectF(rect()).center());
        _controls->setOpacity(0);
        _reveal.start();
        if (_current->image().isNull())
            return;

        _from = _target;
        const QSizeF size = _current->image().size();
        if (!source.isEmpty() && source.intersects(rect()) &&
            qAbs(source.width() / source.height() - size.width() / size.height()) <= .1)
        {
            _from.center = source.center();
            _from.scale = source.width() / size.width();
            spring(_motion, 215, 25);
        }
        else
        {
            // 裁剪后的网格图无法等比展开，沿用 f-zoomInUp。
            _from.center.ry() += 16;
            _from.scale *= .975;
            _from.opacity = 0;
            _motion.setDuration(ZoomInUpMs);
            _motion.setEasingCurve(cssEase());
            _motion.setStartValue(0.);
            _motion.setEndValue(1.);
        }
        transform(0);
        _motion.start();
    }

    void PhotoView::finishAnimations()
    {
        for (auto *animation: {&_motion, &_slide, &_reveal})
            if (animation->state() == QAbstractAnimation::Running)
                animation->setCurrentTime(animation->duration());
    }

    void PhotoView::setPhoto(const QImage &image, int direction)
    {
        if (!direction && _current->image().cacheKey() == image.cacheKey())
            return;
        _motion.stop();
        _slide.stop();
        const bool slide = direction && !image.isNull() && !_current->image().isNull();
        if (slide)
        {
            std::swap(_current, _previous);
            _previousCenter = _previous->position();
        }
        else
            _previous->setImage({});
        _current->setImage(image);
        _direction = direction;
        if (slide)
            _slide.start();
    }

    void PhotoView::setMovieFrame(const QImage &image)
    {
        // 只替换当前纹理，保持切图、缩放与翻转的变换状态。
        _current->setImage(image);
    }

    void PhotoView::setFrame(const QRectF &frame, int rotation, int flipX, int flipY, bool animate)
    {
        if (frame.isEmpty())
            return;
        _motion.stop();
        _from = _shown;
        const auto scale = (rotation % 180 ? frame.height() : frame.width()) / _current->image().width();
        _target = {frame.center(), scale, qreal(rotation), qreal(flipX), qreal(flipY)};
        if (animate)
        {
            spring(_motion, 170, 17);
            _motion.start();
        }
        else
            transform(1);
    }

    void PhotoView::transform(qreal progress)
    {
        // 分别插值角度和两个镜像轴，连续点击时从当前可见帧接续。
        const auto mix = [progress](qreal a, qreal b) { return std::lerp(a, b, progress); };
        _shown = {_from.center * (1 - progress) + _target.center * progress,
                  mix(_from.scale, _target.scale),
                  mix(_from.angle, _target.angle),
                  mix(_from.flipX, _target.flipX),
                  mix(_from.flipY, _target.flipY),
                  mix(_from.opacity, _target.opacity)};
        _current->setOpacity(_shown.opacity);
        _current->setTransform(
            QTransform().scale(_shown.flipX * _shown.scale, _shown.flipY * _shown.scale).rotate(_shown.angle));
        positionItems();
    }

    void PhotoView::positionItems()
    {
        const auto t = _slide.state() == QAbstractAnimation::Running ? _slide.currentValue().toReal() : 1.;
        const QPointF delta(_direction * width(), 0);
        _current->setPosition(_shown.center + (1 - t) * delta);
        _previous->setPosition(_previousCenter - t * delta);
    }
} // namespace Markdown
