#include "StickyRegion.h"

#include <QEvent>
#include <QScrollArea>
#include <QVBoxLayout>

StickyRegion::StickyRegion(QWidget *parent) :
    QWidget(parent),
    _content(new QWidget(this)),
    _layout(new QVBoxLayout(_content))
{
    _layout->setContentsMargins(0, 0, 0, 0);
    _layout->setSpacing(0);
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
    _content->installEventFilter(this);
}

QVBoxLayout *StickyRegion::contentLayout() const
{
    return _layout;
}

void StickyRegion::setScrollArea(QScrollArea *area)
{
    if (_scrollArea == area)
        return;
    if (_scrollArea)
    {
        _scrollArea->viewport()->removeEventFilter(this);
        _scrollArea->widget()->removeEventFilter(this);
    }
    _scrollArea = area;
    if (area)
    {
        area->viewport()->installEventFilter(this);
        area->widget()->installEventFilter(this);
    }
    updatePosition();
}

void StickyRegion::setStickyEnabled(bool enabled)
{
    _stickyEnabled = enabled;
    updatePosition();
}

void StickyRegion::setTopOffset(int offset)
{
    _topOffset = offset;
    updatePosition();
}

QSize StickyRegion::sizeHint() const
{
    return _layout->totalSizeHint();
}

QSize StickyRegion::minimumSizeHint() const
{
    return _layout->totalMinimumSize();
}

int StickyRegion::heightForWidth(int width) const
{
    return _layout->hasHeightForWidth() ? _layout->totalHeightForWidth(width) : sizeHint().height();
}

bool StickyRegion::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == _content && event->type() == QEvent::LayoutRequest)
    {
        updateGeometry(); // 卡片增删、隐藏或换行后，通知外层布局重新计算自然高度。
        updateContentGeometry();
    }
    else if (event->type() == QEvent::Move || event->type() == QEvent::Resize)
    {
        // QScrollArea 移动内容根控件后读取实际坐标，无轮询和滚动信号时序依赖。
        updatePosition();
    }
    return QWidget::eventFilter(watched, event);
}

bool StickyRegion::event(QEvent *event)
{
    const bool handled = QWidget::event(event);
    switch (event->type())
    {
        case QEvent::Resize:
        case QEvent::Show:
        case QEvent::LayoutRequest:
            updateContentGeometry();
            break;
        case QEvent::Move:
            updatePosition();
            break;
        default:
            break;
    }
    return handled;
}

void StickyRegion::updateContentGeometry() const
{
    // 自然高度与停驻位移分离，避免位移反过来撑大滚动范围。
    _content->resize(width(), heightForWidth(width()));
    updatePosition();
}

void StickyRegion::updatePosition() const
{
    int offset = 0;
    if (_stickyEnabled && _scrollArea)
    {
        const int naturalTop = mapTo(_scrollArea->viewport(), QPoint()).y();
        offset = qBound(0, _topOffset - naturalTop, qMax(0, height() - _content->height()));
    }
    _content->move(0, offset);
}
