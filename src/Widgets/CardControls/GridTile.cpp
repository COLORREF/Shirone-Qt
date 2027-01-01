#include "GridTile.h"
#include "Core/Paltette/Palette.h"
#include <QKeyEvent>
#include <QPainter>

TileButton::TileButton(const QString &title, int rem, QWidget *parent) :
    QAbstractButton(parent),
    _rem(rem)
{
    setText(title);
    setAccessibleName(title);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setAttribute(Qt::WA_Hover);
    connect(&Palette::instance(), &Palette::appColorChange, this, qOverload<>(&QWidget::update));
}

GridTile::GridTile(const QString &title, int rem, QWidget *parent) :
    TileButton(title, rem, parent)
{
    _reveal.setEasingCurve(QEasingCurve::Linear);
    connect(&_reveal, &UiMotion::valueChanged, this, qOverload<>(&QWidget::update));
    connect(&_hover, &UiMotion::valueChanged, this, qOverload<>(&QWidget::update));
}

void GridTile::reveal(int index)
{
    // 每组依次入场，延迟合并到同一个时间轴，连续输入时不会遗留延时回调。
    const int delay = qMin(index, UiMetrics::Collection::MaxRevealSteps) * UiMetrics::Collection::RevealStepMs;
    _reveal.setDuration(delay + UiMetrics::Motion::MediumMs);
    _reveal.play(-qreal(delay) / UiMetrics::Motion::MediumMs, 1.);
}

bool GridTile::event(QEvent *event)
{
    const bool handled = TileButton::event(event);
    const auto type = event->type();
    if (type == QEvent::Enter || type == QEvent::Leave || type == QEvent::FocusIn || type == QEvent::FocusOut)
        _hover.play(_hover.currentValue().toReal(), underMouse() || hasFocus() ? 1. : 0.);
    return handled;
}

void TileButton::keyPressEvent(QKeyEvent *event)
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
    QPainter p(this);
    const qreal progress = _hover.easingCurve().valueForProgress(t);
    p.setOpacity(progress);
    p.translate(0, (1 - progress) * _rem / 4);
    paintTile(p, true);
}

void TileButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    paintTile(p, false);
}

void TileButton::paintTile(QPainter &p, bool highlightOnHover)
{
    const auto &colors = Palette::instance();
    p.setRenderHint(QPainter::Antialiasing);
    const bool highlighted = hasFocus() || (highlightOnHover && underMouse());
    const int stroke = hasFocus() ? UiMetrics::Button::FocusWidth : 1;
    const qreal d = stroke / 2.;
    const auto bounds = QRectF(rect()).adjusted(d, d, -d, -d);
    p.setPen(QPen(colors[highlighted ? ColorRole::Primary : ColorRole::OutlineVariant], stroke));
    p.setBrush(colors[ColorRole::CardBg]);
    p.drawRoundedRect(bounds, _rem, _rem);
    if (underMouse() || hasFocus() || isDown())
    {
        auto layer = colors[ColorRole::Primary];
        layer.setAlphaF(isDown() ? UiMetrics::Button::PressedOpacity : UiMetrics::Button::HoverOpacity);
        p.setBrush(layer);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(bounds, _rem, _rem);
    }
    paintContent(p);
}
