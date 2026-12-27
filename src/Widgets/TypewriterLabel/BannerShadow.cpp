#include "BannerShadow.h"
#include "Core/Defs.h"
#include "Core/Paltette/Palette.h"
#include <QLabel>
#include <QPainter>
#include <QWidget>
#include <private/qpixmapfilter_p.h>

BannerShadow::BannerShadow(QWidget *owner) :
    QGraphicsDropShadowEffect(owner),
    _owner(owner)
{
    setOffset(0, UiMetrics::Banner::ShadowOffsetY);
    setBlurRadius(UiMetrics::Banner::ShadowBlur);
    const auto refresh = [this] {
        setColor(Palette::instance()[ColorRole::BannerShadow]);
        invalidate();
    };
    connect(&Palette::instance(), &Palette::appColorChange, this, refresh);
    refresh();
}

void BannerShadow::invalidate()
{
    _image = {};
    update();
}

void BannerShadow::setScrolling(bool active)
{
    _scrolling = active;
    if (!active && _deferred)
    {
        _deferred = false;
        update();
    }
}

void BannerShadow::setTextBounds(const QRect &bounds)
{
    _textBounds = bounds;
    invalidate();
}

void BannerShadow::draw(QPainter *painter)
{
    const auto dpr = painter->device()->devicePixelRatioF();
    QRect content = _textBounds.isNull() ? _owner->rect() : _owner->rect().intersected(_textBounds);
    if (const auto *label = qobject_cast<QLabel *>(_owner))
    {
        if (_text != label->text())
        {
            _image = {};
            _text = label->text();
        }
        if (_text.isEmpty())
            return;
        // 居中短行只需覆盖文字及字形外伸，长行和换行沿用完整宽度。
        if (_image.isNull())
        {
            const int w = label->fontMetrics().horizontalAdvance(_text) + 2 * label->fontMetrics().height();
            _textBounds = QRect(0, 0, qMin(w, label->width()), label->height());
            _textBounds.moveCenter(label->rect().center());
        }
        content = _textBounds;
    }
    if (content.isEmpty())
        return;
    // Qt 的模糊会先将源图缩小一半。按 8 个逻辑像素对齐裁剪原点，
    // 在 100%、125%、150%、175%、200% 下都与整幅渲染落在同一采样网格。
    constexpr int alignment = 8;
    content.setLeft(content.left() / alignment * alignment);
    content.setTop(content.top() / alignment * alignment);
    const auto area = boundingRectFor(content).toAlignedRect();
    if (_image.isNull() || area != _area || dpr != _image.devicePixelRatioF())
    {
        // 已缓存的阴影直接复用。新文章先绘制文字，待滚动结束后再构建模糊层。
        if (_scrolling)
        {
            _deferred = true;
            drawSource(painter);
            return;
        }
        _area = area;
        // 与 QWidget 的效果源一样，只渲染控件本身，不把后面的轮播背景带进缓存。
        QPixmap source(area.size() * dpr);
        source.setDevicePixelRatio(dpr);
        source.fill(Qt::transparent);
        _owner->render(&source, content.topLeft() - area.topLeft(), content, QWidget::DrawChildren);

        // 复用 QGraphicsDropShadowEffect 的滤镜，模糊半径和偏移保持原来的像素语义。
        QPixmapDropShadowFilter filter;
        filter.setOffset(offset());
        filter.setBlurRadius(blurRadius());
        filter.setColor(color());
        _image = QPixmap(source.size());
        _image.setDevicePixelRatio(dpr);
        _image.fill(Qt::transparent);
        QPainter cache(&_image);
        filter.draw(&cache, {}, source);
    }
    painter->drawPixmap(area.topLeft(), _image);
}
