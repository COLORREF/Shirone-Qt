#include "ImageViewport.h"
#include <QAbstractScrollArea>
#include <QEvent>
#include <QWidget>
#include <utility>

ImageViewport::ImageViewport(QWidget *owner, std::function<void(const QRect &)> retain) :
    QObject(owner),
    _owner(owner),
    _retain(std::move(retain))
{
    _owner->installEventFilter(this);
}

QRect ImageViewport::region(bool retain) const
{
    if (!_owner->isVisible())
        return {};
    // 转场或灯箱截图可能绘制整个内容树。按实际窗口和滚动区裁剪，不能仅依赖绘制事件的范围。
    QRect area = _owner->rect();
    QPoint offset;
    for (QWidget *w = _owner; !w->isWindow() && !area.isEmpty();)
    {
        offset += w->pos();
        w = w->parentWidget();
        auto bounds = w->rect();
        if (retain)
        {
            if (!w->isWindow() && !qobject_cast<QAbstractScrollArea *>(w->parentWidget()))
                continue;
            bounds.adjust(-bounds.width(), -bounds.height(), bounds.width(), bounds.height());
        }
        area &= bounds.translated(-offset);
    }
    return area;
}

QRect ImageViewport::visibleRect() const
{
    return region(false);
}

QObject *ImageViewport::watch()
{
    if (!_lifetime)
    {
        _lifetime = new QObject(this);
        for (auto *w = _owner; !w->isWindow();)
        {
            w = w->parentWidget();
            w->installEventFilter(this);
        }
    }
    return _lifetime;
}

void ImageViewport::stop()
{
    if (!_lifetime)
        return;
    for (auto *w = _owner; !w->isWindow();)
    {
        w = w->parentWidget();
        w->removeEventFilter(this);
    }
    delete std::exchange(_lifetime, nullptr);
}

bool ImageViewport::eventFilter(QObject *watched, QEvent *event)
{
    if (active())
    {
        if (watched == _owner && event->type() == QEvent::Hide)
            _retain({});
        else if (event->type() == QEvent::Move || event->type() == QEvent::Resize)
            _retain(region(true));
    }
    return false;
}
