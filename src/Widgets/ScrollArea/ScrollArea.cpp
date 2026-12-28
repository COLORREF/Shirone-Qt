//
// Created by TX on 2026/6/12.
//

#include "ScrollArea.h"

#include "ScrollAreaStyle.h"
#include "Widgets/ScrollBar/ScrollBar.h"

#include <QEvent>
#include <QScopedValueRollback>
#include <QScroller>

ScrollArea::ScrollArea(QWidget *parent) :
    QScrollArea(parent)
{
    QPalette p = palette();
    p.setColor(QPalette::Base, Qt::transparent);
    p.setColor(QPalette::Window, Qt::transparent);
    setPalette(p);
    setStyle(new ScrollAreaStyle(this));

    setAttribute(Qt::WA_Hover);
    setFocusPolicy(Qt::NoFocus);
    QScroller::grabGesture(viewport(), QScroller::TouchGesture);
    setVerticalScrollBar(new ScrollBar(Qt::Vertical, this));
    setHorizontalScrollBar(new ScrollBar(Qt::Horizontal, this));

    auto *scroller = QScroller::scroller(viewport());
    connect(verticalScrollBar(), &QScrollBar::sliderPressed, scroller, &QScroller::stop);
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this, scroller](int value) {
        if (_applyingScroll || scroller->state() == QScroller::Inactive)
            return;
        // stop() 会发送最后一帧，恢复调用方指定的即时位置。
        scroller->stop();
        verticalScrollBar()->setValue(value);
    });
}

bool ScrollArea::event(QEvent *event)
{
    if (event->type() == QEvent::HoverMove)
    {
        static_cast<ScrollBar *>(verticalScrollBar())->reveal();
        static_cast<ScrollBar *>(horizontalScrollBar())->reveal();
    }
    return QScrollArea::event(event);
}

bool ScrollArea::viewportEvent(QEvent *event)
{
    // 区分 QScroller 自身的滚动帧和外部定位，滚轮和触控板仍由 Qt 处理。
    if (event->type() == QEvent::Scroll)
    {
        const QScopedValueRollback applying(_applyingScroll, true);
        return QScrollArea::viewportEvent(event);
    }
    if (event->type() == QEvent::Wheel)
        QScroller::scroller(viewport())->stop();
    return QScrollArea::viewportEvent(event);
}
