#include "widget.h"
#include "Core/SizeManager/SizeManager.h"

Widget::Widget(QWidget *parent) :
    BasicFramework(parent)
{}

Widget::~Widget() = default;

void Widget::resizeEvent(QResizeEvent *event)
{
    BasicFramework::resizeEvent(event);
    // QAbstractScrollArea 的事件尺寸来自扣除滚动条后的内容区。
    // CSS 媒体查询使用窗口宽度，断点计算也应包含滚动条占用的宽度。
    SizeManager::manager()->setViewportSize(size());
}
