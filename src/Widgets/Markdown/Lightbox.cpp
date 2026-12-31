#include "Lightbox.h"
#include "PhotoView.h"
#include <QApplication>
#include <QGraphicsOpacityEffect>
#include <QKeyEvent>
#include <QMetaMethod>
#include <QMovie>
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

    // 图注、计数器和缩略图独立于场景，不跟随主图的矩阵变换。
    class Lightbox::Decorations final : public QWidget
    {
    public:
        explicit Decorations(Lightbox *owner) :
            QWidget(owner),
            _owner(owner)
        {
            setMouseTracking(true);
        }

    private:
        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            _owner->drawDecorations(p);
        }
        Lightbox *_owner;
    };

    Lightbox::Lightbox(QWidget *owner, const Style &style, QList<Photo> photos, int index, int preload) :
        MediaOverlay(owner),
        _view(new PhotoView(this)),
        _decorations(new Decorations(this)),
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
            auto *b = new MediaButton(_decorations, _style, icon, label, true);
            // 鼠标点击工具后仍由灯箱接收方向键，同时保留 Tab 导航。
            b->setFocusPolicy(Qt::TabFocus);
            connect(b, &QAbstractButton::clicked, this, action);
            return b;
        };
        _tools = {button(Icon::ZoomIn, tr("放大"), [this] { zoomCentered(ZoomStep); }),
                  button(Icon::ZoomOut, tr("缩小"), [this] { zoomCentered(1 / ZoomStep); }),
                  button(Icon::ActualSize, tr("切换原始大小"), [this] { toggleSize(); }),
                  button(Icon::RotateLeft, tr("逆时针旋转"), [this] { rotate(-90); }),
                  button(Icon::RotateRight, tr("顺时针旋转"), [this] { rotate(90); }),
                  button(Icon::FlipX, tr("水平镜像"),
                         [this] {
                             _flipX *= -1;
                             updateFrame(true);
                         }),
                  button(Icon::FlipY, tr("垂直镜像"),
                         [this] {
                             _flipY *= -1;
                             updateFrame(true);
                         }),
                  button(Icon::Restart, tr("重置视图"), [this] { reset(); })};
        _retry = button(Icon::Restart, tr("重新加载图片"), [this] {
            _failed.remove(_photos[_index].url);
            setFocus(Qt::OtherFocusReason);
            _retry->hide();
            fetch();
            _decorations->update(_viewport);
        });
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
        connect(_view, &PhotoView::revealed, this, [this] { _decorations->setGraphicsEffect(nullptr); });
        _timer.setInterval(SlideInterval);
        connect(&_timer, &QTimer::timeout, this, [this] { select(_index + 1); });
        setAccessibleName(_photos[_index].caption);
    }

    void Lightbox::open(const QRectF &source)
    {
        // render 会派发待处理的尺寸事件，等控件和图片请求连接就绪后再截取。
        _view->captureBackdrop();
        MediaOverlay::open();
        if (!_style.reduceMotion)
        {
            // 淡入期间仅合成纹理。控件保留输入和焦点，避免每帧重绘整个窗口。
            QImage controls(size(), QImage::Format_ARGB32_Premultiplied);
            controls.fill(Qt::transparent);
            _decorations->render(&controls, {}, {}, QWidget::DrawChildren);
            auto *effect = new QGraphicsOpacityEffect;
            effect->setOpacity(0);
            _decorations->setGraphicsEffect(effect);
            _view->reveal(source, controls);
        }
    }

    void Lightbox::setStyle(const Style &style)
    {
        _style = style;
        if (style.reduceMotion)
            _view->finishAnimations();
        arrange();
    }

    void Lightbox::arrange(int direction)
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
        _retry->setGeometry(_viewport.center().x() - RetrySize / 2, _viewport.center().y() + Small, RetrySize,
                            RetrySize);
        _retry->setVisible(_failed.contains(_photos[_index].url));
        _view->setGeometry(rect());
        _decorations->setGeometry(rect());
        present(direction);
        fetch();
        _decorations->update();
    }

    void Lightbox::resizeEvent(QResizeEvent *)
    {
        arrange();
    }

    void Lightbox::setThumbnail(const QString &url, const QImage &image)
    {
        if (image.isNull() || _thumbnails.contains(url))
            return;
        const int side = qMin(image.width(), image.height());
        const QRect crop((image.width() - side) / 2, (image.height() - side) / 2, side, side);
        QImage thumb(ThumbPixels, ThumbPixels, QImage::Format_ARGB32_Premultiplied);
        QPainter painter(&thumb);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawImage(thumb.rect(), image, crop);
        painter.end();
        _thumbnails.insert(url, thumb);
        _decorations->update(_strip);
    }

    void Lightbox::fetch()
    {
        if (isHidden())
            return;
        const int count = _photos.size();
        const bool separate = isSignalConnected(QMetaMethod::fromSignal(&Lightbox::thumbnailRequested));
        QSet<QString> strip, wanted;
        for (int i = _first; i < _first + _visible; ++i)
            strip.insert(_photos[i].url);
        if (!separate)
            wanted = strip;
        // 只保留当前及相邻原图，底栏只留可见缩略图。快速翻页时同步撤销已移出范围的请求。
        for (int i = 0; i < count; ++i)
        {
            auto &photo = _photos[i];
            if (strip.contains(photo.url))
                setThumbnail(photo.url, photo.image);
            const int distance = qAbs(i - _index);
            if (qMin(distance, count - distance) <= _preload)
                wanted.insert(photo.url);
            else
            {
                photo.image = {};
                photo.animation.clear();
            }
        }
        _thumbnails.removeIf([&](auto it) { return !strip.contains(it.key()); });
        const auto cancelOutside = [](auto &pending, const auto &keys) {
            pending.removeIf([&](auto it) {
                if (keys.contains(it.key()))
                    return false;
                delete it.value();
                return true;
            });
        };
        cancelOutside(_pending, wanted);
        cancelOutside(_thumbRequests, strip);

        // 当前页优先。限制并发解码，避免宽屏缩略图条同时索取几十张大图。
        auto request = [this](int index) {
            const auto &photo = _photos[index];
            if (photo.url.isEmpty() || !photo.image.isNull() || _pending.contains(photo.url) ||
                _failed.contains(photo.url))
                return;
            auto *request = new QObject(this);
            _pending.insert(photo.url, request);
            emit imageRequested(photo.url, request);
        };
        request(_index);
        for (int offset = 1; offset <= qMin(_preload, count / 2); ++offset)
        {
            if (_pending.size() < MaxRequests)
                request((_index + offset) % count);
            if (_pending.size() < MaxRequests)
                request((_index + count - offset) % count);
        }
        for (int i = _first; i < _first + _visible; ++i)
        {
            const auto &url = _photos[i].url;
            if (url.isEmpty() || _thumbnails.contains(url) || _thumbRequests.contains(url))
                continue;
            if (separate)
            {
                auto *token = new QObject(this);
                _thumbRequests.insert(url, token);
                emit thumbnailRequested(i, url, token);
            }
            else if (_pending.size() < MaxRequests)
                request(i);
        }
    }

    void Lightbox::present(int direction)
    {
        const auto &photo = _photos[_index];
        if (!_movie)
        {
            _view->setPhoto(photo.image, direction);
            if (!photo.animation.isEmpty())
            {
                _movie = createMovie(photo.animation, this);
                connect(_movie, &QMovie::frameChanged, this, [this] { _view->setMovieFrame(_movie->currentImage()); });
                _movie->start();
            }
        }
        updateFrame();
    }

    void Lightbox::setImage(const QString &url, const QImage &image, const QByteArray &animation)
    {
        auto *request = _pending.take(url);
        if (!request)
            return;
        request->deleteLater();
        if (image.isNull())
            _failed.insert(url);
        for (auto &photo: _photos)
            if (photo.url == url)
            {
                photo.image = image;
                photo.animation = animation;
            }
        if (url == _photos[_index].url)
        {
            _retry->setVisible(image.isNull());
            present();
            _decorations->update(_viewport);
        }
        QTimer::singleShot(0, this, [this] {
            fetch();
            _decorations->update(_strip);
        });
    }

    void Lightbox::select(int index)
    {
        const int count = _photos.size();
        const int next = (index + count) % count;
        if (next == _index)
            return;
        delete _movie;
        _movie = nullptr;
        const int direction = index > _index ? 1 : -1;
        _index = next;
        setAccessibleName(_photos[_index].caption);
        resetTransform();
        arrange(_style.reduceMotion ? 0 : direction);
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

    void Lightbox::updateFrame(bool animate)
    {
        constrain();
        _view->setFrame(target(), _rotation, _flipX, _flipY, animate && !_style.reduceMotion);
    }

    void Lightbox::reset()
    {
        resetTransform();
        updateFrame();
    }

    void Lightbox::resetTransform()
    {
        _zoom = 1;
        _rotation = 0;
        _flipX = _flipY = 1;
        _pan = {};
    }

    void Lightbox::rotate(int angle)
    {
        // 保留累积角度，经过 360° 时仍按用户指定的方向旋转。
        _rotation += angle;
        _pan = {};
        updateFrame(true);
    }

    qreal Lightbox::actualZoom() const
    {
        const auto size = fittedSize();
        if (size.isEmpty())
            return 1;
        const auto &image = _photos[_index].image;
        return image.width() / (_rotation % 180 ? size.height() : size.width());
    }

    void Lightbox::zoomCentered(qreal factor)
    {
        zoom(factor, QRectF(_viewport).center());
    }

    void Lightbox::zoom(qreal factor, QPointF anchor, bool animate)
    {
        if (fittedSize().isEmpty())
            return;
        const auto offset = anchor - QRectF(_viewport).center();
        // 高分辨率照片的原始尺寸可能超过适配尺寸的三倍。
        const auto next = qBound(1., _zoom * factor, qMax(MaxZoom, actualZoom()));
        if (qFuzzyCompare(next, _zoom))
            return;
        _pan = offset + (_pan - offset) * (next / _zoom);
        _zoom = next;
        updateFrame(animate);
    }

    void Lightbox::toggleSize()
    {
        const auto actual = actualZoom();
        zoomCentered((qFuzzyCompare(actual, _zoom) ? 1. : actual) / _zoom);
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

    void Lightbox::drawDecorations(QPainter &p) const
    {
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        p.setPen(Qt::white);
        p.setFont(font());
        const auto &photo = _photos[_index];
        if (photo.image.isNull())
            p.drawText(_viewport.translated(0, -Medium), Qt::AlignCenter,
                       _pending.contains(photo.url) ? QStringLiteral("…") : tr("图片加载失败"));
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
                _decorations->update(_strip);
            }
            return;
        }
        if (_zoom > 1)
        {
            _pan = _origin + event->position() - _start;
            updateFrame();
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
            zoom(std::pow(ZoomStep, event->angleDelta().y() / 120.), event->position(), false);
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
                zoom(pinch->scaleFactor(), mapFromGlobal(pinch->centerPoint()), false);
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
                zoomCentered(ZoomStep);
                break;
            case Qt::Key_Minus:
                zoomCentered(1 / ZoomStep);
                break;
            case Qt::Key_0:
                reset();
                break;
            default:
                MediaOverlay::keyPressEvent(event);
        }
    }
} // namespace Markdown
