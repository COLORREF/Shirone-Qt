#include "Gallery.h"
#include "Document.h"
#include "MediaControls.h"
#include <QBuffer>
#include <QJsonObject>
#include <QMouseEvent>
#include <QMovie>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>

namespace Markdown
{
    using namespace Metrics;

    namespace
    {
        int imageExtent(qreal pixels)
        {
            // 先限制按比例换算后的像素数，再转成控件使用的整数坐标。
            return qRound(qBound(1., pixels, 32768.));
        }

        QRect fitted(const QImage &image, const QRect &target, bool contain)
        {
            QRect frame(
                {}, image.size().scaled(target.size(), contain ? Qt::KeepAspectRatio : Qt::KeepAspectRatioByExpanding));
            frame.moveCenter(target.center());
            return frame;
        }
    } // namespace

    QMovie *createMovie(const QByteArray &data, QObject *parent)
    {
        // 可回绕的设备让 QMovie 按原帧间隔和循环次数解码，无需缓存全部帧。
        auto *movie = new QMovie(parent);
        auto *buffer = new QBuffer(movie);
        buffer->setData(data);
        buffer->open(QIODevice::ReadOnly);
        movie->setDevice(buffer);
        return movie;
    }

    QList<Photo> Gallery::photos() const
    {
        QList<Photo> photos;
        for (const auto &tile: _tiles)
            photos.append({tile.url, tile.title.isEmpty() ? tile.alt : tile.title, tile.image, tile.animation});
        return photos;
    }

    QRect Gallery::imageFrame(int index) const
    {
        const auto &tile = _tiles.at(index);
        auto frame = tile.frame;
        if (_columns && index == _hover)
            frame =
                frame.marginsAdded({frame.width() / 80, frame.height() / 80, frame.width() / 80, frame.height() / 80});
        return fitted(tile.image, frame, _contain);
    }

    QRect Gallery::previewFrame(int index) const
    {
        const auto frame = _contain ? imageFrame(index) : _tiles.at(index).frame;
        return {mapTo(window(), frame.topLeft()), frame.size()};
    }

    Gallery::Gallery(const QJsonObject &block, QWidget *parent) :
        QWidget(parent),
        _viewport(this, [this](const QRect &region) { releaseOutside(region); }),
        _columns(block["type"] == "grid" ? qMax(1, block["columns"].toInt()) : 0),
        _percent(qBound(0, block["percent"].toInt(), 100)),
        _display(block["display_width"].toInt(), block["display_height"].toInt()),
        _aspect(qBound(.01, block["aspect"].toDouble(ImageRatio), 100.)),
        _contain(block["fit"] == "contain")
    {
        setMouseTracking(true);
        const auto images = _columns ? block["images"].toArray() : QJsonArray{block};
        for (const auto &value: images)
        {
            auto image = value.toObject();
            if (image.contains("type") && image.value("type") != "image")
                image = {{"alt", fallbackText(image)}};
            Tile tile;
            tile.lightUrl = safeUrl(image.value("url").toString(), Resource::Image);
            tile.darkUrl = safeUrl(image.value("darkUrl").toString(), Resource::Image);
            if (tile.darkUrl.isEmpty())
                tile.darkUrl = tile.lightUrl;
            tile.url = tile.lightUrl;
            tile.alt = image.value("alt").toString();
            if (tile.lightUrl.isEmpty() && tile.alt.isEmpty())
                tile.alt = fallbackText(image);
            tile.title = image["title"].toString();
            tile.href = safeUrl(image.value("href").toString());
            tile.tooltip = image["tooltip"].toString(tile.href.isEmpty() ? tile.alt : tile.href);
            if (_columns && tile.title.isEmpty())
                tile.title = tile.alt;
            tile.size = QSize(image["width"].toInt(), image["height"].toInt());
            _tiles.append(tile);
        }
        if (!_tiles.isEmpty())
            setAccessibleName(_tiles.first().alt);
    }

    QSize Gallery::inlineSize(int available) const
    {
        const auto size = _tiles.first().size;
        const qreal ratio = size.isEmpty() ? _aspect : qreal(size.width()) / size.height();
        const qreal width = _percent            ? qreal(available) * _percent / 100.
                            : _display.width()  ? _display.width()
                            : _display.height() ? _display.height() * ratio
                            : size.isEmpty()    ? available
                                                : size.width();
        const int w = imageExtent(width);
        const auto natural = QSize(w, imageExtent(_display.height() ? _display.height() : w / ratio));
        return natural.width() <= available
                   ? natural
                   : QSize(available, qMax(1, qRound(qreal(available) * natural.height() / natural.width())));
    }

    int Gallery::arrange(int width, const Style &style, QSize inlineExtent)
    {
        _style = style;
        auto captionFont = style.font;
        captionFont.setPixelSize(qRound(style.rem * CaptionSize));
        setFont(captionFont);
        int columns = style.singleColumn ? 1 : style.compact ? qMin(2, _columns) : _columns;
        columns = qMax(1, columns);
        const qreal stride = qreal(width + Medium) / columns;
        int bottom = 0;
        for (int i = 0; i < _tiles.size();)
        {
            const int top = i == 0 ? 0 : bottom + Medium;
            for (int col = 0; col < columns && i < _tiles.size(); ++col, ++i)
            {
                auto &tile = _tiles[i];
                const auto &url = style.dark ? tile.darkUrl : tile.lightUrl;
                if (tile.url != url)
                {
                    tile.url = url;
                    if (tile.retry)
                        tile.retry->hide();
                    tile.release();
                }
                int left = qRound(col * stride);
                int w = qMax(1, qRound((col + 1) * stride) - left - Medium);
                if (_columns)
                    tile.frame = {left, top, w, imageExtent(w / _aspect)};
                else
                {
                    const auto size = inlineExtent.isEmpty() ? inlineSize(width) : inlineExtent;
                    w = size.width();
                    left = (width - w) / 2;
                    tile.frame = {QPoint(left, top), size};
                }
                if (tile.retry)
                    placeRetry(tile);
                int y = tile.frame.bottom() + 1;
                if (inlineExtent.isEmpty() && !tile.title.isEmpty())
                {
                    const int h =
                        fontMetrics()
                            .boundingRect(QRect(0, 0, w, 0), Qt::TextWrapAnywhere | Qt::TextWordWrap, tile.title)
                            .height();
                    tile.caption = QRect(left, y + Small, w, qMax(h, style.rem));
                    y = tile.caption.bottom() + 1;
                }
                bottom = qMax(bottom, y);
            }
        }
        update();
        return bottom;
    }

    void Gallery::placeRetry(Tile &tile)
    {
        const int size = qMin(RetrySize, qMin(tile.frame.width(), tile.frame.height()));
        QRect button(0, 0, size, size);
        button.moveCenter(tile.frame.center() + QPoint(0, tile.frame.height() >= size + 2 * Large ? Medium : 0));
        tile.retry->setGeometry(button);
    }

    void Gallery::request(int index)
    {
        auto &tile = _tiles[index];
        if (tile.request || tile.url.isEmpty())
            return;
        tile.request = new QObject(_viewport.watch());
        // 仅在进入视口时索取原图，避免大图集一次解码占满 WASM 内存。
        QTimer::singleShot(0, tile.request, [this, index] {
            const auto &tile = _tiles.at(index);
            emit imageRequested(tile.url, tile.request);
        });
    }

    void Gallery::setImage(const QString &url, const QImage &image, const QByteArray &animation)
    {
        for (int i = 0; i < _tiles.size(); ++i)
        {
            auto &tile = _tiles[i];
            if (!tile.request || tile.url != url || !tile.image.isNull())
                continue;
            if (image.isNull() && !tile.url.isEmpty() && !tile.retry)
            {
                tile.retry = new MediaButton(this, _style, Icon::Restart, tr("重新加载图片"));
                connect(tile.retry, &QAbstractButton::clicked, this, [this, i] {
                    auto &failed = _tiles[i];
                    // 先交还焦点，避免隐藏按钮时滚动区自动跳到下一个可聚焦控件。
                    setFocus(Qt::OtherFocusReason);
                    failed.retry->hide();
                    failed.release();
                    request(i);
                    update(failed.frame);
                });
                placeRetry(tile);
            }
            if (tile.retry)
                tile.retry->setVisible(image.isNull() && !tile.url.isEmpty());
            tile.image = image;
            tile.animation = animation;
            if (!_columns && tile.size.isEmpty() && !image.isNull())
            {
                tile.size = image.size();
                emit heightChanged();
            }
            update(tile.frame);
        }
    }

    void Gallery::play(int index)
    {
        auto &tile = _tiles[index];
        if (tile.movie)
        {
            // 有限循环结束后保持最后一帧，不能因重绘重新播放。
            if (tile.movie->state() == QMovie::Paused)
                tile.movie->setPaused(false);
            return;
        }
        tile.movie = createMovie(tile.animation, this);
        connect(tile.movie, &QMovie::frameChanged, this, [this, index] {
            auto &current = _tiles[index];
            current.image = current.movie->currentImage();
            if (visibleRegion().intersects(current.frame))
                update(current.frame);
            else
                current.movie->setPaused(true);
        });
        tile.movie->start();
    }

    void Gallery::Tile::release()
    {
        delete movie;
        movie = nullptr;
        animation.clear();
        image = {};
        thumbnail = {};
        delete request;
        request = nullptr;
    }

    void Gallery::releaseOutside(const QRect &region)
    {
        bool active = false;
        for (auto &tile: _tiles)
        {
            if (tile.request && !region.intersects(tile.frame))
            {
                if (tile.retry)
                    tile.retry->hide();
                tile.release();
            }
            active |= tile.request != nullptr;
        }
        if (!active)
            _viewport.stop();
    }

    void Gallery::paintEvent(QPaintEvent *event)
    {
        const auto visible = _viewport.visibleRect();
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        for (int i = 0; i < _tiles.size(); ++i)
        {
            auto &tile = _tiles[i];
            p.setPen(_style.muted);
            if (!tile.caption.isEmpty())
                p.drawText(tile.caption, Qt::AlignCenter | Qt::TextWrapAnywhere | Qt::TextWordWrap, tile.title);
            if (!event->rect().intersects(tile.frame))
                continue;
            if (visible.intersects(tile.frame))
            {
                request(i);
                if (!tile.animation.isEmpty())
                    play(i);
            }
            QPainterPath path;
            path.addRoundedRect(tile.frame, Radius, Radius);
            p.save();
            p.setClipPath(path);
            if (_columns || tile.image.isNull())
                p.fillPath(path, _style.high);
            if (!tile.image.isNull())
            {
                const auto target = imageFrame(i);
                const auto pixels = target.size() * devicePixelRatioF();
                // 大幅缩小时先做面积采样，避免小尺寸行内图出现锯齿。动画保持逐帧绘制。
                if (tile.animation.isEmpty() && tile.image.width() > 2 * pixels.width() && !pixels.isEmpty())
                {
                    if (tile.thumbnail.size() != pixels)
                        tile.thumbnail = tile.image.scaled(pixels, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
                    p.drawImage(target, tile.thumbnail);
                }
                else
                    p.drawImage(target, tile.image);
            }
            else if (tile.retry && !tile.retry->isHidden())
            {
                auto label = tile.frame;
                label.setBottom(tile.retry->y() - 1);
                const auto text = tile.alt.isEmpty() ? tr("图片加载失败") : tile.alt;
                if (label.height() >= fontMetrics().height())
                    p.drawText(label, Qt::AlignHCenter | Qt::AlignBottom,
                               fontMetrics().elidedText(text, Qt::ElideRight, label.width()));
            }
            else if (tile.url.isEmpty())
                p.drawText(tile.frame, Qt::AlignCenter | Qt::TextWordWrap, tile.alt);
            if (!tile.href.isEmpty() && _style.icon)
            {
                const int side = 2 * _style.rem;
                const QRect badge(tile.frame.right() - Small - side, tile.frame.top() + Small, side, side);
                p.setPen(Qt::NoPen);
                p.setBrush(_hover == i ? _style.primary : _style.surface);
                p.drawEllipse(badge);
                _style.icon(p, Icon::Link, badge.adjusted(Small, Small, -Small, -Small),
                            _hover == i ? _style.onPrimary : _style.primary);
            }
            p.restore();
        }
    }

    int Gallery::hit(QPoint point) const
    {
        for (int i = 0; i < _tiles.size(); ++i)
            if (_tiles[i].frame.contains(point) && !_tiles[i].image.isNull())
                return i;
        return -1;
    }

    void Gallery::mouseMoveEvent(QMouseEvent *event)
    {
        const int index = hit(event->pos());
        if (_hover == index)
            return;
        _hover = index;
        setCursor(index >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        setToolTip(index >= 0 ? _tiles[index].tooltip : QString());
        update();
    }
    void Gallery::leaveEvent(QEvent *)
    {
        _hover = -1;
        update();
    }
    void Gallery::mouseReleaseEvent(QMouseEvent *event)
    {
        const int index = hit(event->pos());
        if (event->button() != Qt::LeftButton || index < 0)
            return;
        if (const auto &href = _tiles[index].href; !href.isEmpty())
            emit linkActivated(href);
        else
            emit activated(index);
    }
} // namespace Markdown
