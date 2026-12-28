#include "ScrollBar.h"
#include "ScrollBarStyle.h"

namespace M = UiMetrics::ScrollBar;

ScrollBar::ScrollBar(QWidget *parent) :
    ScrollBar(Qt::Vertical, parent)
{}

ScrollBar::ScrollBar(Qt::Orientation orientation, QWidget *parent) :
    QScrollBar(orientation, parent)
{
    setStyle(new ScrollBarStyle(this));
    setAttribute(Qt::WA_OpaquePaintEvent, false);
    _idle.setSingleShot(true);
    _idle.setInterval(M::HideDelayMs);
    connect(&_idle, &QTimer::timeout, this, [this] {
        if (!underMouse() && !isSliderDown())
            _fade.play(_opacity, 0);
    });
    connect(&_fade, &UiMotion::valueChanged, this, [this](const QVariant &v) {
        _opacity = v.toReal();
        update();
    });
    connect(this, &QScrollBar::valueChanged, this, &ScrollBar::reveal);
    connect(this, &QScrollBar::sliderReleased, this, &ScrollBar::reveal);
}

void ScrollBar::reveal()
{
    if (!isVisible())
        return;
    _idle.start();
    if (_opacity == 1 && _fade.state() != QAbstractAnimation::Running)
        return;
    _fade.stop();
    _opacity = 1;
    update();
}

void ScrollBar::enterEvent(QEnterEvent *event)
{
    QScrollBar::enterEvent(event);
    reveal();
}
void ScrollBar::leaveEvent(QEvent *event)
{
    QScrollBar::leaveEvent(event);
    _idle.start();
    update();
}
