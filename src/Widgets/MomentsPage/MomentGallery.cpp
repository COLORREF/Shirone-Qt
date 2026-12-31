#include "MomentGallery.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "ImageProcessing/ImageRenderCache.h"
#include "Widgets/ArticlePage/ArticleMedia.h"
#include "Widgets/Markdown/Lightbox.h"
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <utility>

namespace
{
    constexpr int GridLimit = 6, GridGap = 4, Gap = 8;
}

class MomentGallery::Picture final : public QAbstractButton
{
public:
    Picture(MomentGallery *gallery, int index) :
        QAbstractButton(gallery),
        _gallery(gallery),
        _index(index)
    {
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
        installEventFilter(gallery);
    }

    void setSource(const QString &url, const QString &alt)
    {
        setToolTip(alt);
        if (_source == url)
            return;
        // 切换主图时取消旧请求，迟到的解码结果也不会覆盖当前图片。
        delete _request;
        _request = nullptr;
        _source = url;
        image = {};
        _cache.setSource({});
        animation.clear();
        _loaded = false;
        update();
    }

    QImage image;
    QByteArray animation;

private:
    void paintEvent(QPaintEvent *) override
    {
        const bool stage = _index < 0;
        if (!_loaded && !_request && !_source.isEmpty())
        {
            auto &resources = AppResources::instance();
            _request = new QObject(this);
            connect(&resources, &AppResources::imageReady, _request,
                    [this, request = _request](QObject *owner, const QUrl &, const QImage &result,
                                               const QByteArray &bytes) {
                        if (owner != request)
                            return;
                        owner->deleteLater();
                        _request = nullptr;
                        image = result;
                        _cache.setSource(image);
                        if (_index < 0)
                            animation = bytes;
                        _loaded = true;
                        update();
                    });
            resources.requestImage(articleMediaUrl(_source), _request, false);
        }

        const auto &style = _gallery->_style;
        const int count = _gallery->_images.size();
        const int radius = stage || count == 1 ? _gallery->_rem : Gap;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath clip;
        clip.addRoundedRect(rect(), radius, radius);
        p.setClipPath(clip);
        p.fillRect(rect(), style.high);
        if (!image.isNull())
        {
            _cache.rebuild(size(), devicePixelRatioF(), stage ? ImageScaler::Fit::Contain : ImageScaler::Fit::Cover);
            const auto &pixmap = _cache.pixmap();
            if (!stage && _gallery->_index >= 0 && _gallery->_index != _index && !underMouse())
                p.setOpacity(.7);
            const auto offset = (QSizeF(size()) - pixmap.deviceIndependentSize()) / 2;
            p.drawPixmap(QPointF(offset.width(), offset.height()), pixmap);
            p.setOpacity(1);
        }
        else if (_loaded || stage)
        {
            p.setFont(UiFont::make(qRound(.85 * _gallery->_rem)));
            p.setPen(style.muted);
            const auto text = !_loaded ? tr("加载中…") : toolTip().isEmpty() ? tr("图片加载失败") : toolTip();
            p.drawText(rect(), Qt::AlignCenter, p.fontMetrics().elidedText(text, Qt::ElideRight, width() - 8));
        }
        if (_gallery->_index < 0 && _index == GridLimit - 1 && count > GridLimit)
        {
            p.fillRect(rect(), QColor(0, 0, 0, 150));
            p.setPen(Qt::white);
            p.setFont(UiFont::make(qRound(1.5 * _gallery->_rem), QFont::DemiBold));
            p.drawText(rect(), Qt::AlignCenter, QStringLiteral("+%1").arg(count - GridLimit));
        }
        else if (underMouse())
            p.fillRect(rect(), QColor(0, 0, 0, isDown() ? 40 : 16));
        if ((!stage && _index == _gallery->_index) || (hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange)))
        {
            p.setPen(QPen(style.primary, 3));
            p.drawRoundedRect(QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5), radius - 1, radius - 1);
        }
    }

    MomentGallery *_gallery;
    ImageRenderCache _cache;
    int _index;
    QObject *_request = nullptr;
    QString _source;
    bool _loaded = false;
};

MomentGallery::MomentGallery(const QVector<Home::MomentImage> &images, int rem, QWidget *parent) :
    QWidget(parent),
    _images(images),
    _style(markdownStyle()),
    _rem(rem)
{
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    setFocusPolicy(Qt::ClickFocus);
    installEventFilter(this);
    auto action = [this](const QString &name, Markdown::Icon icon, const QString &label, auto callback) {
        auto *button = new Markdown::MediaButton(this, _style, icon, label);
        button->setObjectName(name);
        button->installEventFilter(this);
        connect(button, &QAbstractButton::clicked, this, callback);
        return button;
    };
    _original = action("momentOriginal", Markdown::Icon::Fullscreen, tr("查看原图"), &MomentGallery::openOriginal);
    _collapse = action("momentCollapse", Markdown::Icon::Thumbs, tr("收起预览"), &MomentGallery::collapse);
    _previous = action("momentPrevious", Markdown::Icon::Previous, tr("上一张"), [this] { select(_index - 1); });
    _stage = new Picture(this, -1);
    _stage->setObjectName("momentStage");
    connect(_stage, &QAbstractButton::clicked, this, &MomentGallery::openOriginal);
    _next = action("momentNext", Markdown::Icon::Next, tr("下一张"), [this] { select(_index + 1); });
    for (int i = 0; i < images.size(); ++i)
    {
        const auto &item = images[i];
        auto *tile = new Picture(this, i);
        tile->setSource(item.thumbnail.isEmpty() ? item.url : item.thumbnail, item.alt);
        tile->setAccessibleName(tr("打开图片 %1").arg(i + 1) + (item.alt.isEmpty() ? QString() : "：" + item.alt));
        connect(tile, &QAbstractButton::clicked, this, [this, i] {
            if (_images.size() == 1)
                openOriginal();
            else
                select(i);
        });
        _tiles.append(tile);
    }
    auto refresh = [this] {
        _style = markdownStyle();
        if (_box)
            _box->setStyle(_style);
        update();
    };
    connect(&Palette::instance(), &Palette::appColorChange, this, refresh);
    connect(&DisplaySettings::instance(), &DisplaySettings::motionChanged, this, refresh);
    arrange();
}

void MomentGallery::arrange()
{
    const bool viewer = _index >= 0;
    const int count = _tiles.size();
    for (auto *button: {_original, _collapse, _previous, _next})
        button->setVisible(viewer);
    _stage->setVisible(viewer);
    if (!viewer)
    {
        const int w = qMin(width(), (count <= 4 ? 30 : 38) * _rem);
        const int cols = count == 3 || count > 4 ? 3 : 2;
        const int side = qMax(0, (w + GridGap) / cols - GridGap);
        const int h = count == 1 ? w * 3 / 4 : count == 2 ? side : 2 * side + GridGap;
        for (int i = 0; i < count; ++i)
        {
            auto *tile = _tiles[i];
            tile->setVisible(i < GridLimit);
            tile->setObjectName(i < GridLimit ? "momentTile" : "");
            if (count == 1)
                tile->setGeometry(0, 0, w, h);
            else if (count == 3)
                tile->setGeometry(i == 0 ? QRect(0, 0, w - side - GridGap, h)
                                         : QRect(w - side, (i - 1) * (side + GridGap), side, side));
            else
                tile->setGeometry(i % cols * (side + GridGap), i / cols * (side + GridGap), side, side);
        }
        setFixedHeight(count ? h : 0);
        return;
    }

    // 主图和说明都预留固定空间，图片加载、横竖切换不会推动下方动态。
    const int w = qMax(1, width() - 2 * Gap);
    const int button = qMin(w / 4, qMax(_style.touchTarget, qRound(2.25 * _rem)));
    _collapse->setGeometry(width() - Gap - button, Gap, button, button);
    _original->setGeometry(_collapse->x() - button - GridGap, Gap, button, button);
    const int y = button + 2 * Gap;
    const int stageWidth = qMax(1, w - 2 * (button + Gap));
    const int stageHeight = qBound(button, stageWidth * 9 / 16, (_style.compact ? 18 : 26) * _rem);
    _stage->setGeometry(2 * Gap + button, y, stageWidth, stageHeight);
    const int top = y + (stageHeight - button) / 2;
    _previous->setGeometry(Gap, top, button, button);
    _next->setGeometry(width() - Gap - button, top, button, button);
    _previous->setEnabled(_index > 0);
    _next->setEnabled(_index + 1 < count);

    const int side = qMin(w, qMax(_style.touchTarget, qRound((_style.compact ? 2.75 : 3.5) * _rem)));
    const int visible = qMin(count, (w + Gap) / (side + Gap));
    const int first = qBound(0, _index - visible / 2, count - visible);
    const int left = (width() - visible * (side + Gap) + Gap) / 2;
    const int bottom = y + stageHeight + 2 * _rem;
    for (int i = 0; i < count; ++i)
    {
        auto *tile = _tiles[i];
        tile->setObjectName("momentThumb");
        tile->setVisible(i >= first && i < first + visible);
        tile->setGeometry(left + (i - first) * (side + Gap), bottom, side, side);
        tile->update();
    }
    setFixedHeight(bottom + side + Gap);
}

void MomentGallery::select(int index)
{
    if (index < 0 || index >= _images.size() || _index == index)
        return;
    if (_index < 0)
        _openedFrom = index;
    _index = index;
    const auto &item = _images[index];
    setAccessibleName(tr("图片预览 %1 / %2").arg(index + 1).arg(_images.size()));
    setFocus();
    _stage->setSource(item.url, item.alt);
    _stage->setAccessibleName(tr("查看原图 %1").arg(item.alt));
    arrange();
    update();
}

void MomentGallery::collapse()
{
    _index = -1;
    setAccessibleName({});
    _stage->setSource({}, {});
    arrange();
    _tiles[_openedFrom]->setFocus();
    update();
}

void MomentGallery::openOriginal()
{
    const int index = qMax(0, _index);
    QList<Markdown::Photo> photos;
    for (const auto &item: std::as_const(_images))
        photos.append({articleMediaUrl(item.url).toString(QUrl::FullyEncoded), item.alt, {}, {}});
    photos[index].image = _stage->image;
    photos[index].animation = _stage->animation;
    auto *box = new Markdown::Lightbox(this, _style, photos, index, 0);
    _box = box;
    // 灯箱底栏沿用网格已解码的缩略图，避免为同一排缩略图再下载整组原图。
    for (int i = 0; i < _tiles.size(); ++i)
        box->setThumbnail(photos[i].url, _tiles[i]->image);
    connect(box, &Markdown::Lightbox::imageRequested, box,
            [box](const QString &source) { AppResources::instance().requestImage(QUrl(source), box, false); });
    connect(&AppResources::instance(), &AppResources::imageReady, box,
            [box](QObject *owner, const QUrl &url, const QImage &image, const QByteArray &bytes) {
                if (owner == box)
                    box->setImage(url.toString(QUrl::FullyEncoded), image, bytes);
            });
    const auto *origin = _index < 0 ? _tiles.first() : _stage;
    box->open(QRectF(origin->mapTo(window(), QPoint{}), origin->size()));
}

bool MomentGallery::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() != QEvent::KeyPress)
        return false;
    const int key = static_cast<QKeyEvent *>(event)->key();
    if (watched != this && (key == Qt::Key_Enter || key == Qt::Key_Return))
    {
        static_cast<QAbstractButton *>(watched)->click();
        return true;
    }
    if (_index < 0)
        return false;
    switch (key)
    {
        case Qt::Key_Left:
            select(_index - 1);
            break;
        case Qt::Key_Right:
            select(_index + 1);
            break;
        case Qt::Key_Home:
            select(0);
            break;
        case Qt::Key_End:
            select(_images.size() - 1);
            break;
        case Qt::Key_Escape:
            collapse();
            break;
        default:
            return false;
    }
    return true;
}

void MomentGallery::resizeEvent(QResizeEvent *event)
{
    if (event->oldSize().width() != width())
        arrange();
}

void MomentGallery::hideEvent(QHideEvent *)
{
    if (_box)
        _box->close();
}

void MomentGallery::paintEvent(QPaintEvent *)
{
    if (_index < 0)
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(_style.low);
    p.drawRoundedRect(rect(), _rem, _rem);
    p.setBrush(_style.secondaryContainer);
    p.drawEllipse(_previous->geometry());
    p.drawEllipse(_next->geometry());
    p.setFont(UiFont::make(qRound(.875 * _rem), QFont::Medium));
    const auto count = QStringLiteral("%1 / %2").arg(_index + 1).arg(_images.size());
    const int h = qRound(1.75 * _rem);
    const QRect chip(Gap, Gap + (_collapse->height() - h) / 2, p.fontMetrics().horizontalAdvance(count) + 3 * Gap, h);
    p.drawRoundedRect(chip, h / 2., h / 2.);
    p.setPen(_style.onSecondaryContainer);
    p.drawText(chip, Qt::AlignCenter, count);
    const QRect caption(Gap, _stage->geometry().bottom() + 1, width() - 2 * Gap, 2 * _rem);
    p.setPen(_style.muted);
    p.drawText(caption, Qt::AlignCenter,
               p.fontMetrics().elidedText(_images[_index].alt, Qt::ElideRight, caption.width()));
}
