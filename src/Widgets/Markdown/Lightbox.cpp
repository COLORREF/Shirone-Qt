#include "Lightbox.h"
#include <QApplication>
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPinchGesture>
#include <algorithm>
#include <cmath>
#ifdef Q_OS_WASM
#include <emscripten.h>
#endif

namespace Markdown
{
    using namespace Metrics;
    namespace
    {
        constexpr int SlideInterval = 3000, SwipeDistance = 44, ThumbGap = 6;
        constexpr int MaxRequests = 3, ThumbPixels = 160;
        constexpr qreal ZoomStep = 1.25, MaxZoom = 3;

        QSizeF contain(QSize size, QSize bounds)
        {
            if (size.isEmpty() || bounds.isEmpty())
                return {};
            return QSizeF(size) *
                   std::min({1., qreal(bounds.width()) / size.width(), qreal(bounds.height()) / size.height()});
        }
    } // namespace

    Lightbox::Lightbox(QWidget *owner, const Style &style, QList<Photo> photos, int index, int preload) :
        MediaOverlay(owner),
        _style(style),
        _photos(std::move(photos)),
        _index(index),
        _preload(preload),
        _showThumbs(_photos.size() > 1),
        _initialState(window()->windowState()),
        _initialFullscreen(fullscreen())
    {
        setMouseTracking(true);
        grabGesture(Qt::PinchGesture);
        const auto button = [this](Icon icon, const QString &label, auto action) {
            auto *b = new MediaButton(this, _style, icon, label, true);
            connect(b, &QAbstractButton::clicked, this, action);
            return b;
        };
        _tools = {button(Icon::ZoomIn, tr("放大"), [this] { zoom(ZoomStep, _viewport.center()); }),
                  button(Icon::ZoomOut, tr("缩小"), [this] { zoom(1 / ZoomStep, _viewport.center()); }),
                  button(Icon::ActualSize, tr("切换原始大小"), [this] { toggleSize(_viewport.center()); }),
                  button(Icon::RotateLeft, tr("逆时针旋转"), [this] { rotate(-90); }),
                  button(Icon::RotateRight, tr("顺时针旋转"), [this] { rotate(90); }),
                  button(Icon::FlipX, tr("水平镜像"),
                         [this] {
                             _flipX *= -1;
                             update();
                         }),
                  button(Icon::FlipY, tr("垂直镜像"),
                         [this] {
                             _flipY *= -1;
                             update();
                         }),
                  button(Icon::Restart, tr("重置视图"), [this] { reset(); })};
        _play = button(Icon::Play, tr("自动播放"), [this] { togglePlay(); });
        _fullscreen = button(Icon::Fullscreen, tr("进入全屏"), [this] { toggleFullscreen(); });
        _actions = {_play, _fullscreen,
                    button(Icon::Thumbs, tr("切换缩略图"),
                           [this] {
                               _showThumbs = !_showThumbs;
                               arrange();
                           }),
                    button(Icon::Close, tr("关闭"), [this] { close(); })};
        _prev = button(Icon::Previous, tr("上一张"), [this] { select(_index - 1); });
        _next = button(Icon::Next, tr("下一张"), [this] { select(_index + 1); });
        if (_photos.size() == 1)
        {
            _prev->hide();
            _next->hide();
            _play->hide();
            _actions[2]->hide();
            _actions = {_fullscreen, _actions.last()};
        }
        _timer.setInterval(SlideInterval);
        connect(&_timer, &QTimer::timeout, this, [this] { select(_index + 1); });
        _slide.setDuration(250);
        _slide.setEasingCurve(QEasingCurve::OutCubic);
        _slide.setStartValue(0.);
        _slide.setEndValue(1.);
        connect(&_slide, &QVariantAnimation::valueChanged, this, [this] { update(); });
        connect(&_slide, &QVariantAnimation::finished, this, [this] { _previous = {}; });
        setAccessibleName(_photos[_index].caption);
    }

    void Lightbox::setStyle(const Style &style)
    {
        _style = style;
        arrange();
    }

    void Lightbox::arrange()
    {
        const int count = _photos.size();
        const int margin = _style.compact ? 4 : 8;
        const int size = _style.singleColumn ? 36 : _style.compact ? 40 : 48;
        const int step = qBound(1, (width() - 2 * margin) / int(_tools.size()), size);
        const bool wrap = width() < 2 * margin + step * (_tools.size() + 2 * _actions.size());
        const int top = wrap ? size + margin : 0;
        int x = (width() - step * _tools.size()) / 2;
        for (auto *b: _tools)
        {
            b->setGeometry(x, top + margin, step, step);
            x += step;
        }
        x = width() - margin - size * _actions.size();
        for (auto *b: _actions)
        {
            b->setGeometry(x, margin, size, size);
            x += size;
        }
        _fullscreen->setAction(fullscreen() ? Icon::FullscreenExit : Icon::Fullscreen,
                               fullscreen() ? tr("退出全屏") : tr("进入全屏"));
        _prev->setGeometry(margin, (height() - size) / 2, size, size);
        _next->setGeometry(width() - size - margin, (height() - size) / 2, size, size);
        _thumb = _style.singleColumn ? 48 : 72;
        _visible = _showThumbs ? qMin(count, (width() - 2 * margin) / (_thumb + ThumbGap)) : 0;
        _first = qBound(0, _index - _visible / 2, count - _visible);
        const int stripWidth = _visible * (_thumb + ThumbGap);
        _strip = QRect((width() - stripWidth) / 2, height() - _thumb - 2 * margin, stripWidth, _thumb);
        auto font = _style.font;
        font.setPixelSize(qRound(_style.rem * (_style.singleColumn ? 0.8 : _style.compact ? 0.85 : 0.9)));
        setFont(font);
        const int bottom = _visible ? _strip.y() - margin : height() - margin;
        const int captionHeight = _photos[_index].caption.isEmpty() ? 0 : fontMetrics().height() + 2 * margin;
        _caption = QRect(2 * margin, bottom - captionHeight, width() - 4 * margin, captionHeight);
        _viewport = rect().adjusted(margin, top + size + 2 * margin, -margin, _caption.y() - height() - margin);
        constrain();
        fetch();
        update();
    }

    void Lightbox::resizeEvent(QResizeEvent *)
    {
        arrange();
    }

    void Lightbox::fetch()
    {
        // 只常驻相邻原图。缩略图条额外需要的图片缩小后即释放。
        const int count = _photos.size();
        for (int i = 0; i < count; ++i)
        {
            auto &photo = _photos[i];
            if (photo.image.isNull())
                continue;
            if (!_thumbnails.contains(photo.url))
            {
                const int side = qMin(photo.image.width(), photo.image.height());
                const QRect crop((photo.image.width() - side) / 2, (photo.image.height() - side) / 2, side, side);
                QImage thumb(ThumbPixels, ThumbPixels, QImage::Format_ARGB32_Premultiplied);
                QPainter painter(&thumb);
                painter.setCompositionMode(QPainter::CompositionMode_Source);
                painter.setRenderHint(QPainter::SmoothPixmapTransform);
                painter.drawImage(thumb.rect(), photo.image, crop);
                painter.end();
                _thumbnails.insert(photo.url, thumb);
            }
            const int distance = qAbs(i - _index);
            if (qMin(distance, count - distance) > _preload)
                photo.image = {};
        }
        // 当前页优先。限制并发解码，避免宽屏缩略图条同时索取几十张大图。
        auto request = [this](int index) {
            const auto &photo = _photos[index];
            if (!photo.image.isNull() || _pending.contains(photo.url) || _failed.contains(photo.url))
                return;
            _pending.insert(photo.url);
            emit imageRequested(photo.url);
        };
        request(_index);
        for (int offset = 1; offset <= qMin(_preload, count / 2); ++offset)
        {
            if (_pending.size() < MaxRequests)
                request((_index + offset) % count);
            if (_pending.size() < MaxRequests)
                request((_index + count - offset) % count);
        }
        for (int i = _first; i < _first + _visible && _pending.size() < MaxRequests; ++i)
            if (!_thumbnails.contains(_photos[i].url))
                request(i);
    }

    void Lightbox::setImage(const QString &url, const QImage &image)
    {
        if (!_pending.remove(url))
            return;
        if (image.isNull())
            _failed.insert(url);
        for (auto &photo: _photos)
            if (photo.url == url)
                photo.image = image;
        QTimer::singleShot(0, this, [this] {
            fetch();
            update();
        });
    }

    void Lightbox::select(int index)
    {
        const int count = _photos.size();
        const int next = (index + count) % count;
        if (next == _index)
            return;
        _slide.stop();
        _direction = index > _index ? 1 : -1;
        _previous = _photos[_index].image;
        _index = next;
        setAccessibleName(_photos[_index].caption);
        reset();
        arrange();
        if (!_style.reduceMotion && !_previous.isNull() && !_photos[_index].image.isNull())
            _slide.start();
        else
            _previous = {};
        if (_timer.isActive())
            _timer.start();
    }

    void Lightbox::togglePlay()
    {
        if (_timer.isActive())
            _timer.stop();
        else
            _timer.start();
        _play->setAction(_timer.isActive() ? Icon::Pause : Icon::Play,
                         _timer.isActive() ? tr("暂停播放") : tr("自动播放"));
    }

    bool Lightbox::fullscreen() const
    {
#ifdef Q_OS_WASM
        return EM_ASM_INT({ return document.fullscreenElement ? 1 : 0; });
#else
        return window()->isFullScreen();
#endif
    }

    void Lightbox::toggleFullscreen()
    {
#ifdef Q_OS_WASM
        EM_ASM({
            if (document.fullscreenElement)
                document.exitFullscreen();
            else if (document.fullscreenEnabled)
                document.documentElement.requestFullscreen().catch(function(error) { console.warn(error); });
        });
#else
        window()->setWindowState(fullscreen() ? (_initialState & ~Qt::WindowFullScreen) : Qt::WindowFullScreen);
#endif
        arrange();
    }

    void Lightbox::hideEvent(QHideEvent *event)
    {
        _timer.stop();
        if (fullscreen() != _initialFullscreen)
            toggleFullscreen();
        MediaOverlay::hideEvent(event);
    }

    QSizeF Lightbox::fittedSize() const
    {
        auto size = _photos[_index].image.size();
        if (_rotation % 180)
            size.transpose();
        return contain(size, _viewport.size());
    }

    QRectF Lightbox::target() const
    {
        QRectF bounds({}, fittedSize() * _zoom);
        bounds.moveCenter(QRectF(_viewport).center() + _pan);
        return bounds;
    }

    void Lightbox::constrain()
    {
        const auto overflow = target().size() - QSizeF(_viewport.size());
        const qreal dx = qMax(0., overflow.width() / 2), dy = qMax(0., overflow.height() / 2);
        _pan = {qBound(-dx, _pan.x(), dx), qBound(-dy, _pan.y(), dy)};
        setCursor(_zoom > 1 ? (_drag ? Qt::ClosedHandCursor : Qt::OpenHandCursor) : Qt::ArrowCursor);
    }

    void Lightbox::reset()
    {
        _zoom = 1;
        _rotation = 0;
        _flipX = _flipY = 1;
        _pan = {};
        constrain();
        update();
    }

    void Lightbox::rotate(int angle)
    {
        _rotation = (_rotation + angle + 360) % 360;
        std::swap(_flipX, _flipY);
        _pan = {};
        constrain();
        update();
    }

    qreal Lightbox::actualZoom() const
    {
        const auto size = fittedSize();
        if (size.isEmpty())
            return 1;
        const auto &image = _photos[_index].image;
        return image.width() / (_rotation % 180 ? size.height() : size.width());
    }

    void Lightbox::zoom(qreal factor, QPointF anchor)
    {
        if (fittedSize().isEmpty())
            return;
        const auto offset = anchor - QRectF(_viewport).center();
        // 高分辨率照片的原始尺寸可能超过适配尺寸的三倍。
        const auto next = qBound(1., _zoom * factor, qMax(MaxZoom, actualZoom()));
        _pan = offset + (_pan - offset) * (next / _zoom);
        _zoom = next;
        constrain();
        update();
    }

    void Lightbox::toggleSize(QPointF anchor)
    {
        const auto actual = actualZoom();
        zoom((qFuzzyCompare(actual, _zoom) ? 1. : actual) / _zoom, anchor);
    }

    void Lightbox::drawThumbs(QPainter &p) const
    {
        if (!_visible)
            return;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 153));
        p.drawRoundedRect(_strip.adjusted(-4, -4, 4, 4), Radius, Radius);
        for (int i = 0; i < _visible; ++i)
        {
            const int index = i + _first;
            const QRect tile(_strip.x() + i * (_thumb + ThumbGap) + ThumbGap / 2, _strip.y(), _thumb, _thumb);
            const auto image = _thumbnails.value(_photos[index].url);
            QPainterPath clip;
            clip.addRoundedRect(tile, Small, Small);
            p.save();
            p.setClipPath(clip);
            p.fillRect(tile, QColor(255, 255, 255, 30));
            if (!image.isNull())
                p.drawImage(tile, image);
            if (index == _index || index == _hover)
            {
                p.setPen(QPen(QColor(255, 255, 255, index == _index ? 255 : 128), 4));
                p.setBrush(Qt::NoBrush);
                p.drawPath(clip);
            }
            p.restore();
        }
    }

    void Lightbox::paintEvent(QPaintEvent *)
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        p.fillRect(rect(), QColor(0, 0, 0, 224));
        p.setPen(Qt::white);
        p.setFont(font());
        const auto &photo = _photos[_index];
        p.save();
        if (_slide.state() == QAbstractAnimation::Running)
        {
            const auto t = _slide.currentValue().toReal();
            QRectF old({}, contain(_previous.size(), _viewport.size()));
            old.moveCenter(QRectF(_viewport).center() - QPointF(_direction * t * width(), 0));
            p.drawImage(old, _previous);
            p.translate(_direction * (1 - t) * width(), 0);
        }
        if (!photo.image.isNull())
        {
            const auto frame = target();
            p.translate(frame.center());
            p.scale(_flipX, _flipY);
            p.rotate(_rotation);
            auto size = frame.size();
            if (_rotation % 180)
                size.transpose();
            p.drawImage(QRectF(-size.width() / 2, -size.height() / 2, size.width(), size.height()), photo.image);
        }
        else
            p.drawText(_viewport, Qt::AlignCenter,
                       _pending.contains(photo.url) ? QStringLiteral("…") : tr("图片加载失败"));
        p.restore();
        QLinearGradient top(0, 0, 0, _viewport.y());
        top.setColorAt(0, QColor(0, 0, 0, 128));
        top.setColorAt(1, Qt::transparent);
        p.fillRect(0, 0, width(), _viewport.y(), top);
        p.drawText(QRect(Gap, 0, 100, _fullscreen->height() + Gap), Qt::AlignVCenter | Qt::AlignLeft,
                   QString("%1 / %2").arg(_index + 1).arg(_photos.size()));
        if (!_caption.isEmpty())
        {
            QLinearGradient bg(0, _caption.top(), 0, _caption.bottom());
            bg.setColorAt(0, Qt::transparent);
            bg.setColorAt(1, QColor(0, 0, 0, 178));
            p.fillRect(_caption, bg);
            p.drawText(_caption, Qt::AlignCenter,
                       fontMetrics().elidedText(photo.caption, Qt::ElideRight, _caption.width()));
        }
        drawThumbs(p);
    }

    int Lightbox::thumbAt(QPoint point) const
    {
        return _strip.contains(point) ? _first + (point.x() - _strip.x()) / (_thumb + ThumbGap) : -1;
    }

    void Lightbox::mousePressEvent(QMouseEvent *event)
    {
        if (event->button() != Qt::LeftButton)
            return;
        _start = event->position();
        _origin = _pan;
        _drag = true;
    }

    void Lightbox::mouseMoveEvent(QMouseEvent *event)
    {
        if (!_drag)
        {
            const int hover = thumbAt(event->pos());
            if (hover != _hover)
            {
                _hover = hover;
                update(_strip);
            }
            return;
        }
        if (_zoom > 1)
        {
            _pan = _origin + event->position() - _start;
            constrain();
            update();
        }
    }

    void Lightbox::mouseReleaseEvent(QMouseEvent *event)
    {
        if (!_drag || event->button() != Qt::LeftButton)
            return;
        _drag = false;
        constrain();
        const auto delta = event->position() - _start;
        if (delta.manhattanLength() >= QApplication::startDragDistance())
        {
            if (_zoom > 1)
                return;
            if (qAbs(delta.y()) > qMax(qreal(SwipeDistance), qAbs(delta.x())))
                close();
            else if (qAbs(delta.x()) > SwipeDistance)
                select(_index + (delta.x() > 0 ? -1 : 1));
        }
        else if (const int index = thumbAt(event->pos()); index >= 0)
            select(index);
        else if (target().contains(event->position()))
        {
            if (_zoom > 1)
                zoom(1 / _zoom, event->position());
            else
                zoom(actualZoom() > 1 ? actualZoom() : 2, event->position());
        }
        else
            close();
    }

    void Lightbox::wheelEvent(QWheelEvent *event)
    {
        if (_strip.contains(event->position().toPoint()))
            select(_index + (event->angleDelta().y() > 0 ? -1 : 1));
        else
            zoom(std::pow(ZoomStep, event->angleDelta().y() / 120.), event->position());
        event->accept();
    }

    bool Lightbox::event(QEvent *event)
    {
        if (event->type() == QEvent::Gesture)
        {
            auto *gestures = static_cast<QGestureEvent *>(event);
            if (auto *pinch = static_cast<QPinchGesture *>(gestures->gesture(Qt::PinchGesture)))
            {
                _drag = false;
                zoom(pinch->scaleFactor(), mapFromGlobal(pinch->centerPoint()));
                gestures->accept(pinch);
                return true;
            }
        }
        return MediaOverlay::event(event);
    }

    void Lightbox::keyPressEvent(QKeyEvent *event)
    {
        switch (event->key())
        {
            case Qt::Key_Delete:
            case Qt::Key_Backspace:
            case Qt::Key_Escape:
                close();
                break;
            case Qt::Key_PageUp:
            case Qt::Key_Up:
            case Qt::Key_Right:
                select(_index + 1);
                break;
            case Qt::Key_PageDown:
            case Qt::Key_Down:
            case Qt::Key_Left:
                select(_index - 1);
                break;
            case Qt::Key_Equal:
            case Qt::Key_Plus:
                zoom(ZoomStep, _viewport.center());
                break;
            case Qt::Key_Minus:
                zoom(1 / ZoomStep, _viewport.center());
                break;
            case Qt::Key_0:
                reset();
                break;
            default:
                MediaOverlay::keyPressEvent(event);
        }
    }
} // namespace Markdown
