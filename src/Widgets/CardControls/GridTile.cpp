#include "GridTile.h"
#include "Core/AppResources/AppResources.h"
#include "Core/Paltette/Palette.h"
#include <QKeyEvent>
#include <QPainter>
#include <utility>

const QPixmap &CardImage::pixmap(QWidget *owner, QSize size, ImageScaler::Fit fit)
{
    if (!_url.isEmpty() &&
        owner->window()->rect().intersects(QRect(owner->mapTo(owner->window(), QPoint()), owner->size())))
    {
        auto &resources = AppResources::instance();
        auto *request = new QObject(owner);
        QObject::connect(&resources, &AppResources::imageReady, request,
                         [this, owner, request](QObject *recipient, const QUrl &, const QImage &image) {
                             if (recipient != request)
                                 return;
                             request->deleteLater();
                             // 外链封面有时直接指向原图。和生成器一样只保留预览尺寸。
                             constexpr int limit = 640;
                             _cache.setSource(
                                 qMax(image.width(), image.height()) > limit
                                     ? image.scaled(limit, limit, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                                     : image);
                             owner->update();
                         });
        resources.requestImage(QUrl(std::exchange(_url, QString())), request, false);
    }
    _cache.rebuild(size, owner->devicePixelRatioF(), fit);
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
