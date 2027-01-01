#include "ScrollBarStyle.h"
#include "ScrollBar.h"
#include "Core/Paltette/Palette.h"
#include <QPainter>
#include <QStyleOptionSlider>

namespace M = UiMetrics::ScrollBar;

ScrollBarStyle::ScrollBarStyle(QScrollBar *parent) :
    QProxyStyle(nullptr)
{
    setParent(parent);
    connect(&Palette::instance(), &Palette::appColorChange, parent, qOverload<>(&QWidget::update));
}

int ScrollBarStyle::styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget,
                              QStyleHintReturn *data) const
{
    // 祖先设置样式表时，Qt 只为临时滚动条保留 PM_ScrollView_ScrollBarOverlap。
    if (hint == SH_ScrollBar_Transient)
        return 1;
    return QProxyStyle::styleHint(hint, option, widget, data);
}

int ScrollBarStyle::pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const
{
    switch (metric)
    {
        case PM_ScrollBarExtent:
        case PM_ScrollView_ScrollBarOverlap:
            if (const auto *bar = qobject_cast<const QScrollBar *>(widget))
                return qMin(M::Extent, bar->orientation() == Qt::Vertical ? bar->maximumWidth() : bar->maximumHeight());
            return M::Extent;
        case PM_ScrollBarSliderMin:
            return M::MinLength;
        default:
            return QProxyStyle::pixelMetric(metric, option, widget);
    }
}

// 绘制和命中测试共用整条无箭头轨道，滑块视觉宽度变化不改变拖拽范围。
QRect ScrollBarStyle::subControlRect(ComplexControl control, const QStyleOptionComplex *option, SubControl part,
                                     const QWidget *widget) const
{
    const auto *s = qstyleoption_cast<const QStyleOptionSlider *>(option);
    if (control != CC_ScrollBar || !s)
        return QProxyStyle::subControlRect(control, option, part, widget);
    const bool h = s->orientation == Qt::Horizontal;
    const int length = qMax(0, (h ? s->rect.width() : s->rect.height()) - 2 * M::TrackInset);
    const auto axis = [&](int offset, int size) {
        offset += M::TrackInset;
        return h ? QRect(offset, 0, size, s->rect.height()) : QRect(0, offset, s->rect.width(), size);
    };
    if (part == SC_ScrollBarGroove)
        return axis(0, length);
    const int range = s->maximum - s->minimum;
    const int thumb =
        range ? qMin(length, qMax(M::MinLength, qRound(length * qreal(s->pageStep) / (range + s->pageStep)))) : length;
    const int start = sliderPositionFromValue(s->minimum, s->maximum, s->sliderPosition, length - thumb, s->upsideDown);
    if (part == SC_ScrollBarSlider)
        return axis(start, thumb);
    if (part == SC_ScrollBarSubPage)
        return axis(0, start);
    if (part == SC_ScrollBarAddPage)
        return axis(start + thumb, length - start - thumb);
    return {};
}

QStyle::SubControl ScrollBarStyle::hitTestComplexControl(ComplexControl control, const QStyleOptionComplex *option,
                                                         const QPoint &point, const QWidget *widget) const
{
    if (control != CC_ScrollBar)
        return QProxyStyle::hitTestComplexControl(control, option, point, widget);
    for (auto part: {SC_ScrollBarSlider, SC_ScrollBarSubPage, SC_ScrollBarAddPage})
        if (subControlRect(control, option, part, widget).contains(point))
            return part;
    return SC_None;
}

void ScrollBarStyle::drawComplexControl(ComplexControl control, const QStyleOptionComplex *option, QPainter *p,
                                        const QWidget *widget) const
{
    const auto *bar = qobject_cast<const ScrollBar *>(widget);
    if (control != CC_ScrollBar || !bar)
        return QProxyStyle::drawComplexControl(control, option, p, widget);
    const bool active = bar->underMouse() || bar->isSliderDown();
    const int thickness = active ? M::ActiveThickness : M::IdleThickness;
    auto color = Palette::instance()[ColorRole::ScrollbarBg];
    if (active)
        color.setAlphaF(bar->isSliderDown() ? M::PressAlpha : M::HoverAlpha);
    color.setAlphaF(color.alphaF() * bar->opacity());
    QRectF box = subControlRect(control, option, SC_ScrollBarSlider, widget);
    const auto center = box.center();
    if (bar->orientation() == Qt::Vertical)
        box.setWidth(thickness);
    else
        box.setHeight(thickness);
    box.moveCenter(center);
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(Qt::NoPen);
    p->setBrush(color);
    p->drawRoundedRect(box, thickness / 2., thickness / 2.);
    p->restore();
}
