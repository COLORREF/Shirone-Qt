#include "AlbumGallery.h"
#include "Core/Paltette/Palette.h"
#include "Core/SizeManager/SizeManager.h"
#include "ImageProcessing/ImageRenderCache.h"
#include "Widgets/ArticlePage/ArticleMedia.h"
#include "Widgets/Markdown/Lightbox.h"
#include "Widgets/UiMotion.h"
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <algorithm>
#include <numeric>
#include <utility>

namespace
{
    constexpr int Gap = 12, Radius = 12, ThumbnailLimit = 640;

    int orientation(const Home::MomentImage &photo)
    {
        const auto size = photo.size;
        if (size.isEmpty() || size.width() == size.height())
            return 1;
        return size.width() < size.height() ? 0 : 2;
    }

    // 与 CSS 多栏一样先从上往下排，保持键盘焦点、灯箱翻页与视觉阅读顺序一致。
    int balancedHeight(const QList<int> &heights, int columns)
    {
        int low = *std::max_element(heights.begin(), heights.end());
        int high = std::accumulate(heights.begin(), heights.end(), 0);
        while (low < high)
        {
            const int limit = low + (high - low) / 2;
            int used = 1, y = 0;
            for (int h: heights)
            {
                if (y + h > limit)
                {
                    ++used;
                    y = 0;
                }
                y += h;
            }
            if (used > columns)
                low = limit + 1;
            else
                high = limit;
        }
        return low;
    }
} // namespace

class AlbumGallery::Tile final : public QAbstractButton
{
public:
    Tile(AlbumGallery *gallery, const Home::MomentImage &item, int index) :
        QAbstractButton(gallery),
        photo{articleMediaUrl(item.url).toString(QUrl::FullyEncoded), item.alt, {}, {}},
        _gallery(gallery),
        _thumbnail(item.thumbnail.isEmpty() ? QUrl(photo.url) : articleMediaUrl(item.thumbnail)),
        _size(item.size)
    {
        setObjectName("albumPhoto");
        setAccessibleName(tr("打开图片 %1").arg(index + 1) + (item.alt.isEmpty() ? QString() : "：" + item.alt));
        setToolTip(item.alt);
        setFocusPolicy(Qt::TabFocus);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
        connect(this, &QAbstractButton::clicked, gallery, [gallery, index] { gallery->openPhoto(index); });
        connect(&_hover, &UiMotion::valueChanged, this, qOverload<>(&QWidget::update));
    }

    int heightForWidth(int width) const override
    {
        const auto size = _size.isEmpty() ? QSize(4, 3) : _size;
        return qRound(qBound(1., qreal(width) * size.height() / size.width(), 32768.));
    }

    void provideThumbnail(Markdown::Lightbox *box)
    {
        if (!_image.isNull())
            box->setThumbnail(photo.url, _image);
        else if (_thumbnail != QUrl(photo.url))
            request();
    }

    Markdown::Photo photo;

private:
    void request()
    {
        if (_requested)
            return;
        _requested = true;
        auto &resources = AppResources::instance();
        auto *request = new QObject(this);
        connect(&resources, &AppResources::imageReady, request,
                [this, request](QObject *owner, const QUrl &, const QImage &image, const QByteArray &animation) {
                    if (owner != request)
                        return;
                    request->deleteLater();
                    _failed = image.isNull();
                    // 外链可能未提供缩略图，照片墙不常驻整套大图。
                    if (qMax(image.width(), image.height()) > ThumbnailLimit)
                        _image =
                            image.scaled(ThumbnailLimit, ThumbnailLimit, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                    else
                        _image = image;
                    _cache.setSource(_image);
                    if (_thumbnail == QUrl(photo.url) && _image.size() == image.size())
                    {
                        photo.image = image;
                        photo.animation = animation;
                    }
                    if (_gallery->_box)
                        _gallery->_box->setThumbnail(photo.url, _image);
                    if (_size.isEmpty() && !image.isNull())
                    {
                        _size = image.size();
                        _gallery->arrange();
                    }
                    update();
                });
        resources.requestImage(_thumbnail, request, false);
    }

    bool event(QEvent *event) override
    {
        const bool handled = QAbstractButton::event(event);
        const auto type = event->type();
        if (type == QEvent::Enter || type == QEvent::Leave || type == QEvent::FocusIn || type == QEvent::FocusOut)
            _hover.play(_hover.currentValue().toReal(), underMouse() || hasFocus() ? 1. : 0.);
        return handled;
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
            return click();
        QAbstractButton::keyPressEvent(event);
    }

    void paintEvent(QPaintEvent *) override
    {
        // 页面转场会截取整张卡片，离屏照片等到实际滚入窗口再加载。
        if (!_requested && window()->rect().intersects(QRect(mapTo(window(), QPoint()), size())))
            request();
        const auto &style = _gallery->_style;
        const QRectF bounds(rect());
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        QPainterPath clip;
        clip.addRoundedRect(bounds, Radius, Radius);
        p.setClipPath(clip);
        p.fillRect(bounds, style.high);
        if (_cache.hasSource())
        {
            _cache.rebuild(size(), devicePixelRatioF());
            const qreal t = _hover.currentValue().toReal();
            QRectF target(QPointF(), bounds.size() * (style.reduceMotion ? 1. : 1. + .025 * t));
            target.moveCenter(bounds.center());
            p.drawPixmap(target, _cache.pixmap(), QRectF(_cache.pixmap().rect()));
            p.fillRect(bounds, QColor(0, 0, 0, isDown() ? 40 : qRound(20 * t)));
        }
        else if (_failed)
        {
            p.setFont(style.font);
            p.setPen(style.muted);
            const auto text = photo.caption.isEmpty() ? tr("图片加载失败") : photo.caption;
            p.drawText(bounds, Qt::AlignCenter, p.fontMetrics().elidedText(text, Qt::ElideRight, width() - 8));
        }
        if (hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange))
        {
            p.setPen(QPen(style.primary, 3));
            p.drawRoundedRect(bounds.adjusted(1.5, 1.5, -1.5, -1.5), Radius - 1, Radius - 1);
        }
    }

    AlbumGallery *_gallery;
    QUrl _thumbnail;
    QSize _size;
    QImage _image;
    ImageRenderCache _cache;
    UiMotion _hover{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Decelerate};
    bool _requested = false, _failed = false;
};

AlbumGallery::AlbumGallery(const QVector<Home::MomentImage> &photos, bool masonry, int columns,
                           const ResponsiveLayout::Metrics &metrics, QWidget *parent) :
    QWidget(parent),
    _masonry(masonry),
    _columns(qBound(2, columns, 4)),
    _style(markdownStyle(metrics))
{
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    setAccessibleName(tr("图片浏览"));
    auto ordered = photos;
    if (masonry)
        std::stable_sort(ordered.begin(), ordered.end(),
                         [](const auto &a, const auto &b) { return orientation(a) < orientation(b); });
    for (const auto &item: std::as_const(ordered))
        _tiles.append(new Tile(this, item, _tiles.size()));

    const auto refresh = [this] {
        _style = markdownStyle();
        if (_box)
            _box->setStyle(_style);
        update();
    };
    connect(&Palette::instance(), &Palette::appColorChange, this, refresh);
    connect(&DisplaySettings::instance(), &DisplaySettings::motionChanged, this, refresh);
    connect(SizeManager::manager(), &SizeManager::layoutMetricsChanged, this,
            [this, refresh](const ResponsiveLayout::Metrics &layout) {
                if (layout.compact != _style.compact || layout.singleImageColumn != _style.singleColumn)
                {
                    refresh();
                    arrange();
                }
            });
    arrange();
}

void AlbumGallery::arrange()
{
    if (_tiles.isEmpty())
        return setFixedHeight(0);

    const int minWidth = _style.singleColumn ? 140 : _style.compact ? 180 : 240;
    const int cols = _masonry ? qMax(1, (width() + Gap) / (minWidth + Gap)) : _style.singleColumn ? 2 : _columns;
    const int w = qMax(1, (width() + Gap) / cols - Gap);
    if (_masonry)
    {
        QList<int> heights;
        for (const auto *tile: std::as_const(_tiles))
            heights.append(tile->heightForWidth(w) + Gap);
        const int limit = balancedHeight(heights, cols);
        int col = 0, y = 0;
        for (int i = 0; i < _tiles.size(); ++i)
        {
            if (y + heights[i] > limit || (y && _tiles.size() - i <= cols - col - 1))
            {
                ++col;
                y = 0;
            }
            _tiles[i]->setGeometry(col * (w + Gap), y, w, heights[i] - Gap);
            y += heights[i];
        }
        setFixedHeight(limit - Gap);
        return;
    }

    int y = 0;
    for (int i = 0; i < _tiles.size(); i += cols)
    {
        const int end = qMin(i + cols, int(_tiles.size()));
        int h = 0;
        for (int j = i; j < end; ++j)
            h = qMax(h, _tiles[j]->heightForWidth(w));
        for (int j = i; j < end; ++j)
            _tiles[j]->setGeometry((j - i) * (w + Gap), y, w, h);
        y += h + Gap;
    }
    setFixedHeight(y - Gap);
}

void AlbumGallery::openPhoto(int index)
{
    QList<Markdown::Photo> photos;
    for (const auto *tile: std::as_const(_tiles))
        photos.append(tile->photo);
    auto *box = new Markdown::Lightbox(this, _style, std::move(photos), index, 0);
    _box = box;
    connect(box, &Markdown::Lightbox::thumbnailRequested, this,
            [this, box](int i) { _tiles[i]->provideThumbnail(box); });
    connect(box, &Markdown::Lightbox::imageRequested, box,
            [box](const QString &source) { AppResources::instance().requestImage(QUrl(source), box, false); });
    connect(&AppResources::instance(), &AppResources::imageReady, box,
            [box](QObject *owner, const QUrl &url, const QImage &image, const QByteArray &bytes) {
                if (owner == box)
                    box->setImage(url.toString(QUrl::FullyEncoded), image, bytes);
            });
    const auto *origin = _tiles[index];
    box->open(QRectF(origin->mapTo(window(), QPoint{}), origin->size()));
}

void AlbumGallery::resizeEvent(QResizeEvent *event)
{
    if (event->oldSize().width() != width())
        arrange();
}

void AlbumGallery::hideEvent(QHideEvent *)
{
    if (_box)
        _box->close();
}
