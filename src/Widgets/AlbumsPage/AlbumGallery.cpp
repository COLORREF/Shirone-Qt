#include "AlbumGallery.h"
#include "Core/Paltette/Palette.h"
#include "Core/SizeManager/SizeManager.h"
#include "Widgets/CardControls/GridLayout.h"
#include "Widgets/Markdown/Lightbox.h"
#include "Widgets/MarkdownHost/MarkdownHost.h"
#include "Widgets/MarkdownHost/PhotoButton.h"
#include "Widgets/UiMotion.h"
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <algorithm>
#include <numeric>
#include <utility>

namespace
{
    constexpr int Gap = 12, Radius = 12;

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

class AlbumGallery::Tile final : public PhotoButton
{
public:
    Tile(AlbumGallery *gallery, const Home::MomentImage &item, int index) :
        PhotoButton(gallery),
        _gallery(gallery),
        _size(item.size)
    {
        setPhoto(item, index);
        setObjectName("albumPhoto");
        setFocusPolicy(Qt::TabFocus);
        connect(this, &QAbstractButton::clicked, gallery,
                [this, gallery, index] { gallery->_box = openLightbox(gallery->_style, gallery->_tiles, index); });
        if (_size.isEmpty())
            connect(
                this, &PhotoButton::imageLoaded, this,
                [this](QSize size) {
                    _size = size;
                    _gallery->arrange();
                },
                Qt::SingleShotConnection);
        connect(&_hover, &UiMotion::valueChanged, this, qOverload<>(&QWidget::update));
    }

    int heightForWidth(int width) const override
    {
        const auto size = _size.isEmpty() ? QSize(4, 3) : _size;
        return qRound(qBound(1., qreal(width) * size.height() / size.width(), 32768.));
    }

private:
    bool event(QEvent *event) override
    {
        const bool handled = QAbstractButton::event(event);
        const auto type = event->type();
        if (type == QEvent::Enter || type == QEvent::Leave || type == QEvent::FocusIn || type == QEvent::FocusOut)
            _hover.play(_hover.currentValue().toReal(), underMouse() || hasFocus() ? 1. : 0.);
        return handled;
    }

    void paintEvent(QPaintEvent *) override
    {
        const auto &style = _gallery->_style;
        const QRectF bounds(rect());
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        QPainterPath clip;
        clip.addRoundedRect(bounds, Radius, Radius);
        p.setClipPath(clip);
        p.fillRect(bounds, style.high);
        if (!image().isNull())
        {
            const auto &preview = pixmap();
            const qreal t = _hover.currentValue().toReal();
            QRectF target(QPointF(), bounds.size() * (style.reduceMotion ? 1. : 1. + .025 * t));
            target.moveCenter(bounds.center());
            p.drawPixmap(target, preview, QRectF(preview.rect()));
            p.fillRect(bounds, QColor(0, 0, 0, isDown() ? 40 : qRound(20 * t)));
        }
        else if (loaded())
        {
            p.setFont(style.font);
            p.setPen(style.muted);
            const auto text = toolTip().isEmpty() ? tr("图片加载失败") : toolTip();
            p.drawText(bounds, Qt::AlignCenter, p.fontMetrics().elidedText(text, Qt::ElideRight, width() - 8));
        }
        if (hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange))
        {
            p.setPen(QPen(style.primary, 3));
            p.drawRoundedRect(bounds.adjusted(1.5, 1.5, -1.5, -1.5), Radius - 1, Radius - 1);
        }
    }

    AlbumGallery *_gallery;
    QSize _size;
    UiMotion _hover{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Decelerate};
};

AlbumGallery::AlbumGallery(const QVector<Home::MomentImage> &photos, bool masonry, int columns,
                           const ResponsiveLayout::Metrics &metrics, QWidget *parent) :
    QWidget(parent),
    _masonry(masonry),
    _columns(qBound(2, columns, 4)),
    _style(MarkdownHost::style(metrics))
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
        _style = MarkdownHost::style();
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

    setFixedHeight(arrangeGridRows(_tiles, cols, w, Gap));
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
