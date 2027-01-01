#include "PhotoButton.h"
#include "MarkdownHost.h"
#include "Widgets/CardControls/PreviewImage.h"
#include "Widgets/Markdown/Lightbox.h"
#include <QKeyEvent>
#include <QPointer>
#include <utility>

PhotoButton::PhotoButton(QWidget *parent, Mode mode) :
    QAbstractButton(parent),
    _mode(mode),
    _request(
        this, [this](const QImage &image, const QByteArray &animation) { setImage(image, animation); },
        [this] { clear(); })
{
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover);
}

void PhotoButton::setPhoto(const Home::Photo &item, int index)
{
    setToolTip(item.alt);
    const auto original = MarkdownHost::mediaUrl(item.url);
    if (_original != original)
        _request.release();
    _original = original;
    _source = _original;
    if (_mode == Mode::Preview)
    {
        setAccessibleName(tr("打开图片 %1").arg(index + 1) + (item.alt.isEmpty() ? QString() : "：" + item.alt));
        if (!item.thumbnail.isEmpty())
            _source = MarkdownHost::mediaUrl(item.thumbnail);
    }
    else
        setAccessibleName(tr("查看原图 %1").arg(item.alt));
    _request.setSource(_source);
    update();
}

void PhotoButton::reuseOriginal(const PhotoButton &preview)
{
    if (_mode != Mode::Original || !preview._hasOriginal || preview._original != _original || _request.active() ||
        _request.visibleRect().isEmpty())
        return;
    // 复用已解码的小图也要独立跟踪主图的可见范围，离屏或收起时照常释放。
    _request.watch();
    setImage(preview._image, preview._animation);
}

void PhotoButton::setImage(const QImage &image, const QByteArray &animation)
{
    _loaded = true;
    _image = _mode == Mode::Preview ? scaledPreview(image) : image;
    _cache.setSource(_image);
    // 只在实际持有完整原图时复用。独立缩略图和缩小后的原图不能替代灯箱的原图。
    _hasOriginal = !image.isNull() && _source == _original && _image.size() == image.size();
    if (_hasOriginal)
        _animation = animation;
    update();
    if (!image.isNull())
        emit imageLoaded(image.size());
}

void PhotoButton::clear()
{
    _loaded = _hasOriginal = false;
    _image = {};
    _animation.clear();
    _cache.setSource({});
}

const QPixmap &PhotoButton::pixmap(ImageScaler::Fit fit)
{
    _cache.rebuild(size(), devicePixelRatioF(), fit);
    return _cache.pixmap();
}

void PhotoButton::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        return click();
    QAbstractButton::keyPressEvent(event);
}

Markdown::Lightbox *PhotoButton::openLightbox(const Markdown::Style &style, const QList<PhotoButton *> &tiles,
                                             int index) const
{
    QList<Markdown::Photo> photos;
    photos.reserve(tiles.size());
    for (const auto *tile: tiles)
        photos.append({tile->_original.toString(QUrl::FullyEncoded), tile->toolTip(), {}, {}});
    if (_hasOriginal && _original == tiles[index]->_original)
    {
        photos[index].image = _image;
        photos[index].animation = _animation;
    }
    auto *box = new Markdown::Lightbox(parentWidget(), style, std::move(photos), index, 0);
    // 底栏只按需请求独立缩略图，避免为了预览下载相邻原图。
    MarkdownHost::bindLightbox(
        box, [owner = QPointer<QWidget>(parentWidget()), tiles, box](int i, QObject *request) -> QUrl {
            if (!owner)
                return {};
            const auto *tile = tiles[i];
            if (tile->_image.isNull() && tile->_source != tile->_original)
                return tile->_source;
            const auto provide = [tile, box, url = tile->_original] {
                if (tile->_original == url)
                    box->setThumbnail(url.toString(QUrl::FullyEncoded), tile->_image);
            };
            if (!tile->_image.isNull())
                provide();
            else
                // 没有独立缩略图时等网格图就绪，翻页或关闭灯箱会随底栏请求解除连接。
                QObject::connect(tile, &PhotoButton::imageLoaded, request, provide, Qt::SingleShotConnection);
            return {};
        });
    box->open(QRectF(mapTo(window(), QPoint{}), size()));
    return box;
}
