#include "Gallery.h"
#include <QJsonObject>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>

namespace Markdown
{
    using namespace Metrics;

    namespace
    {
        QRect fitted(const QImage &image, const QRect &target, bool contain)
        {
            QRect frame(
                {}, image.size().scaled(target.size(), contain ? Qt::KeepAspectRatio : Qt::KeepAspectRatioByExpanding));
            frame.moveCenter(target.center());
            return frame;
        }
    } // namespace

    // 使用宿主窗口内的遮罩，WASM 与桌面共用，不创建新的浏览器窗口。
    class Lightbox final : public QWidget
    {
    public:
        Lightbox(Gallery *gallery, int index) :
            QWidget(gallery->window()),
            _gallery(gallery),
            _index(index)
        {
            setAttribute(Qt::WA_DeleteOnClose);
            setFocusPolicy(Qt::StrongFocus);
            setGeometry(parentWidget()->rect());
            parentWidget()->installEventFilter(this);
            connect(gallery, &QObject::destroyed, this, &QObject::deleteLater);
            show();
            raise();
            setFocus();
        }

    private:
        static constexpr int Button = 44;

        bool eventFilter(QObject *object, QEvent *event) override
        {
            if (object == parentWidget() && event->type() == QEvent::Resize)
                setGeometry(parentWidget()->rect());
            return false;
        }
        QRect control(Icon icon) const
        {
            if (icon == Icon::Close)
                return {width() - Button - Small, Small, Button, Button};
            return {icon == Icon::Previous ? Small : width() - Button - Small, (height() - Button) / 2, Button, Button};
        }
        void paintEvent(QPaintEvent *) override
        {
            if (!_gallery)
                return;
            QPainter p(this);
            p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
            p.fillRect(rect(), QColor(0, 0, 0, 222));
            const auto &tile = _gallery->_tiles.at(_index);
            const auto &s = _gallery->_style;
            const auto bounds = rect().adjusted(Small, Button + Gap, -Small, -Button - Gap);
            p.setFont(s.font);
            p.setPen(Qt::white);
            if (!tile.image.isNull())
                p.drawImage(fitted(tile.image, bounds, true), tile.image);
            else
                p.drawText(bounds, Qt::AlignCenter | Qt::TextWordWrap, tile.loaded ? tile.alt : "…");
            p.drawText(rect().adjusted(Gap, height() - Button - Gap, -Gap, 0), Qt::AlignCenter | Qt::TextWordWrap,
                       tile.title.isEmpty() ? tile.alt : tile.title);
            for (auto icon: {Icon::Close, Icon::Next, Icon::Previous})
            {
                if (icon != Icon::Close && _gallery->_tiles.size() == 1)
                    continue;
                const QRect r = control(icon);
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(0, 0, 0, 130));
                p.drawEllipse(r);
                s.icon(p, icon, r.adjusted(Small, Small, -Small, -Small), Qt::white);
            }
        }
        void advance(int delta)
        {
            const int count = _gallery->_tiles.size();
            _index = (_index + count + delta) % count;
            _gallery->request(_index);
            update();
        }
        void keyPressEvent(QKeyEvent *event) override
        {
            if (event->key() == Qt::Key_Escape)
                close();
            else if (event->key() == Qt::Key_Left)
                advance(-1);
            else if (event->key() == Qt::Key_Right)
                advance(1);
        }
        void mousePressEvent(QMouseEvent *event) override
        {
            _start = event->pos();
        }
        void mouseReleaseEvent(QMouseEvent *event) override
        {
            const int dx = event->pos().x() - _start.x();
            if (qAbs(dx) >= Button)
                advance(dx > 0 ? -1 : 1);
            else if (_gallery->_tiles.size() > 1 && control(Icon::Previous).contains(event->pos()))
                advance(-1);
            else if (_gallery->_tiles.size() > 1 && control(Icon::Next).contains(event->pos()))
                advance(1);
            else
                close();
        }
        QPointer<Gallery> _gallery;
        int _index;
        QPoint _start;
    };

    Gallery::Gallery(const QJsonObject &block, QWidget *parent) :
        QWidget(parent),
        _columns(block["columns"].toInt()),
        _percent(block["percent"].toInt()),
        _aspect(block["aspect"].toDouble(ImageRatio)),
        _contain(block["fit"] == "contain")
    {
        setMouseTracking(true);
        const auto images = _columns ? block["images"].toArray() : QJsonArray{block};
        for (const auto &value: images)
        {
            const auto image = value.toObject();
            Tile tile;
            tile.lightUrl = image["url"].toString();
            tile.darkUrl = image["darkUrl"].toString(tile.lightUrl);
            tile.url = tile.lightUrl;
            tile.alt = image["alt"].toString();
            tile.title = image["title"].toString();
            if (_columns && tile.title.isEmpty())
                tile.title = tile.alt;
            tile.size = QSize(image["width"].toInt(), image["height"].toInt());
            _tiles.append(tile);
        }
        if (!_tiles.isEmpty())
            setAccessibleName(_tiles.first().alt);
    }

    int Gallery::arrange(int width, const Style &style)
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
                    tile.image = {};
                    tile.requested = tile.loaded = false;
                }
                int left = qRound(col * stride);
                int w = qMax(1, qRound((col + 1) * stride) - left - Medium);
                double ratio = _aspect;
                if (!_columns)
                {
                    if (_percent)
                        w = qRound(width * _percent / 100.);
                    else if (!tile.size.isEmpty())
                        w = qMin(width, tile.size.width());
                    left = (width - w) / 2;
                    if (!tile.size.isEmpty())
                        ratio = double(tile.size.width()) / tile.size.height();
                }
                tile.frame = {left, top, w, qMax(1, qRound(w / ratio))};
                int y = tile.frame.bottom() + 1;
                if (!tile.title.isEmpty())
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
        if (_lightbox)
            _lightbox->update();
        return bottom;
    }

    void Gallery::request(int index)
    {
        auto &tile = _tiles[index];
        if (tile.requested || tile.loaded)
            return;
        tile.requested = true;
        // 仅在进入视口或灯箱翻页时索取原图，避免大图集一次解码占满 WASM 内存。
        QTimer::singleShot(0, this, [this, index] { emit imageRequested(_tiles[index].url); });
    }

    void Gallery::setImage(const QString &url, const QImage &image)
    {
        for (auto &tile: _tiles)
        {
            if (!tile.requested || tile.url != url)
                continue;
            tile.loaded = true;
            tile.image = image;
            if (!_columns && tile.size.isEmpty() && !image.isNull())
            {
                tile.size = image.size();
                emit heightChanged();
            }
            update(tile.frame);
            if (_lightbox)
                _lightbox->update();
        }
    }

    void Gallery::releaseOutside(const QRect &region)
    {
        if (_lightbox)
            return;
        for (auto &tile: _tiles)
            if (!tile.image.isNull() && !region.intersects(tile.frame))
            {
                tile.image = {};
                tile.requested = tile.loaded = false;
            }
    }

    void Gallery::paintEvent(QPaintEvent *event)
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        for (int i = 0; i < _tiles.size(); ++i)
        {
            const auto &tile = _tiles.at(i);
            p.setPen(_style.muted);
            if (!tile.caption.isEmpty())
                p.drawText(tile.caption, Qt::AlignCenter | Qt::TextWrapAnywhere | Qt::TextWordWrap, tile.title);
            if (!event->rect().intersects(tile.frame))
                continue;
            request(i);
            QPainterPath path;
            path.addRoundedRect(tile.frame, Radius, Radius);
            p.save();
            p.setClipPath(path);
            if (_columns || tile.image.isNull())
                p.fillPath(path, _style.high);
            if (!tile.image.isNull())
            {
                auto target = tile.frame;
                if (_columns && i == _hover)
                    target = target.marginsAdded(
                        {target.width() / 80, target.height() / 80, target.width() / 80, target.height() / 80});
                p.drawImage(fitted(tile.image, target, _contain), tile.image);
            }
            else if (tile.loaded)
                p.drawText(tile.frame, Qt::AlignCenter | Qt::TextWordWrap, tile.alt);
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
        setToolTip(index >= 0 ? _tiles[index].alt : QString());
        update();
    }
    void Gallery::leaveEvent(QEvent *)
    {
        _hover = -1;
        update();
    }
    void Gallery::hideEvent(QHideEvent *)
    {
        if (_lightbox)
            _lightbox->close();
        releaseOutside({});
    }
    void Gallery::mouseReleaseEvent(QMouseEvent *event)
    {
        const int index = hit(event->pos());
        if (event->button() == Qt::LeftButton && index >= 0)
            _lightbox = new Lightbox(this, index);
    }
} // namespace Markdown
