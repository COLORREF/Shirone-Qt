#include "GridTile.h"
#include "Core/Paltette/Palette.h"
#include <QKeyEvent>
#include <QPainter>
#include <QUrl>

CardImage::CardImage(QWidget *owner, const QString &url, int maxSide) :
    _request(
        owner,
        [this, owner, maxSide](const QImage &image, const QByteArray &) {
            // 外链可能直接指向原图，预览卡片只保留与生成器缩略图相同的最大尺寸。
            _cache.setSource(maxSide > 0 && qMax(image.width(), image.height()) > maxSide
                                 ? image.scaled(maxSide, maxSide, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                                 : image);
            owner->update();
        },
        [this] { _cache.setSource({}); })
{
    _request.setSource(QUrl(url));
}

const QPixmap &CardImage::pixmap(QSize size, qreal dpr, ImageScaler::Fit fit) const
{
    _cache.rebuild(size, dpr, fit);
    return _cache.pixmap();
}

GridTile::GridTile(const QString &title, int rem, QWidget *parent) :
    QAbstractButton(parent),
    _rem(rem)
{
    setText(title);
    setAccessibleName(title);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setAttribute(Qt::WA_Hover);
    _reveal.setEasingCurve(QEasingCurve::Linear);
    connect(&_reveal, &UiMotion::valueChanged, this, qOverload<>(&QWidget::update));
    connect(&_hover, &UiMotion::valueChanged, this, qOverload<>(&QWidget::update));
    connect(&Palette::instance(), &Palette::appColorChange, this, qOverload<>(&QWidget::update));
}

void GridTile::reveal(int index)
{
    // 每组依次入场，延迟合并到同一个时间轴，连续输入时不会遗留延时回调。
    const int delay = qMin(index, 7) * 45;
    _reveal.setDuration(delay + UiMetrics::Motion::MediumMs);
    _reveal.play(-qreal(delay) / UiMetrics::Motion::MediumMs, 1.);
}

bool GridTile::event(QEvent *event)
{
    const bool handled = QAbstractButton::event(event);
    const auto type = event->type();
    if (type == QEvent::Enter || type == QEvent::Leave || type == QEvent::FocusIn || type == QEvent::FocusOut)
        _hover.play(_hover.currentValue().toReal(), underMouse() || hasFocus() ? 1. : 0.);
    return handled;
}

void GridTile::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        return click();
    QAbstractButton::keyPressEvent(event);
}

void GridTile::paintEvent(QPaintEvent *)
{
    const qreal t = qMax(0., _reveal.currentValue().toReal());
    if (!t)
        return;
    const auto &colors = Palette::instance();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal progress = _hover.easingCurve().valueForProgress(t);
    p.setOpacity(progress);
    p.translate(0, (1 - progress) * _rem / 4);
    const bool highlighted = underMouse() || hasFocus();
    const int stroke = hasFocus() ? UiMetrics::Button::FocusWidth : 1;
    const qreal d = stroke / 2.;
    const auto bounds = QRectF(rect()).adjusted(d, d, -d, -d);
    p.setPen(QPen(colors[highlighted ? ColorRole::Primary : ColorRole::OutlineVariant], stroke));
    p.setBrush(colors[ColorRole::CardBg]);
    p.drawRoundedRect(bounds, _rem, _rem);
    if (highlighted || isDown())
    {
        auto layer = colors[ColorRole::Primary];
        layer.setAlphaF(isDown() ? UiMetrics::Button::PressedOpacity : UiMetrics::Button::HoverOpacity);
        p.setBrush(layer);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(bounds, _rem, _rem);
    }
    paintContent(p);
}
