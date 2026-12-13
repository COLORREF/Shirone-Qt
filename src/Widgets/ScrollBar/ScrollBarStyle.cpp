//
// Created by TX on 2026/6/25.
// 移植自 QWidget-FancyUI /src/Fancy/Widgets/ScrollBar/
//

#include "ScrollBarStyle.h"

#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QStyleOptionComplex>

#include "Core/Defs.h"
#include "Core/Paltette/Palette.h"

namespace Metrics = UiMetrics::ScrollBar;

static QColor thumbColor()
{
    return Palette::instance()[ColorRole::ScrollbarBg];
}

// ══════════════════════════════════════════════
//  ScrollBarStyle
// ══════════════════════════════════════════════

ScrollBarStyle::ScrollBarStyle(QScrollBar *parent) :
    QProxyStyle(nullptr)
{
    setParent(parent);
    connect(&Palette::instance(), &Palette::appColorChange, parent, QOverload<>::of(&QWidget::update));
    parent->setAttribute(Qt::WA_OpaquePaintEvent, false);
}

void ScrollBarStyle::drawComplexControl(ComplexControl control, const QStyleOptionComplex *option, QPainter *painter,
                                        const QWidget *widget) const
{
    if (control != CC_ScrollBar)
    {
        QProxyStyle::drawComplexControl(control, option, painter, widget);
        return;
    }

    const auto *opt = qstyleoption_cast<const QStyleOptionSlider *>(option);
    if (!opt)
    {
        QProxyStyle::drawComplexControl(control, option, painter, widget);
        return;
    }

    const bool isHorizontal = (opt->orientation == Qt::Horizontal);

    const QRectF sliderRect = subControlRect(control, option, SC_ScrollBarSlider, widget);
    const QRectF grooveRect = subControlRect(control, option, SC_ScrollBarGroove, widget);
    const QRectF rect = opt->rect;

    const qreal center = isHorizontal ? sliderRect.center().y() : sliderRect.center().x();

    const QRectF addArrowRect =
        isHorizontal ? QRectF{grooveRect.topRight(), rect.bottomRight()}.adjusted(
                           Metrics::LongInset, Metrics::CrossInset, -Metrics::ShortInset, -Metrics::CrossInset)
                     : QRectF{grooveRect.bottomLeft(), rect.bottomRight()}.adjusted(
                           Metrics::VerticalInset, Metrics::OuterInset, -Metrics::VerticalInset, -Metrics::InnerInset);
    const QRectF subArrowRect =
        isHorizontal
            ? QRectF{rect.topLeft(), grooveRect.bottomLeft()}.adjusted(Metrics::ShortInset, Metrics::CrossInset,
                                                                       -Metrics::LongInset, -Metrics::CrossInset)
            : QRectF{rect.topLeft(), grooveRect.topRight()}.adjusted(Metrics::VerticalInset, Metrics::InnerInset,
                                                                     -Metrics::VerticalInset, -Metrics::OuterInset);

    // 滑块（两端各缩 1px，增大与箭头间距）
    const QRectF slider = isHorizontal ? QRectF(sliderRect.left() + Metrics::EndInset, center - Metrics::CenterOffset,
                                                sliderRect.width() - 2 * Metrics::EndInset, Metrics::Thickness)
                                       : QRectF(center - Metrics::CenterOffset, sliderRect.top() + Metrics::EndInset,
                                                Metrics::Thickness, sliderRect.height() - 2 * Metrics::EndInset);

    const qreal sliderRadius = (isHorizontal ? slider.height() : slider.width()) / 2.0;

    const auto drawArrows = [painter, &addArrowRect, &subArrowRect](const bool horizontal) {
        if (horizontal)
        {
            drawArrow(painter, addArrowRect, Direction::Right);
            drawArrow(painter, subArrowRect, Direction::Left);
        }
        else
        {
            drawArrow(painter, addArrowRect, Direction::Down);
            drawArrow(painter, subArrowRect, Direction::Up);
        }
    };

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(Qt::NoPen);

    // ── 轨道背景（直角） ──
    {
        painter->setBrush(Palette::instance()[ColorRole::PageBg]);
    }
    painter->drawRect(rect);

    // ── 滑块 ──
    painter->setBrush(thumbColor());
    painter->drawRoundedRect(slider, sliderRadius, sliderRadius);

    // ── 末端箭头 ──
    drawArrows(isHorizontal);

    painter->restore();
}

int ScrollBarStyle::pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const
{
    switch (metric)
    {
        case PM_ScrollBarExtent:
            return Metrics::Extent;
        case PM_ScrollBarSliderMin:
            return Metrics::MinLength;
        default:
            break;
    }
    return QProxyStyle::pixelMetric(metric, option, widget);
}

void ScrollBarStyle::drawArrow(QPainter *painter, const QRectF &arrowRect, Direction dir)
{
    QPainterPath path;
    QPointF p1, p2, p3;

    switch (dir)
    {
        case Direction::Right:
            p1 = arrowRect.topLeft();
            p2 = arrowRect.bottomLeft();
            p3 = QPointF(arrowRect.right(), arrowRect.center().y());
            break;
        case Direction::Left:
            p1 = arrowRect.topRight();
            p2 = arrowRect.bottomRight();
            p3 = QPointF(arrowRect.left(), arrowRect.center().y());
            break;
        case Direction::Down:
            p1 = arrowRect.topLeft();
            p2 = arrowRect.topRight();
            p3 = QPointF(arrowRect.center().x(), arrowRect.bottom());
            break;
        case Direction::Up:
            p1 = arrowRect.bottomLeft();
            p2 = arrowRect.bottomRight();
            p3 = QPointF(arrowRect.center().x(), arrowRect.top());
            break;
        default:
            return;
    }

    path.moveTo(p1);
    path.lineTo(p2);
    path.lineTo(p3);
    path.closeSubpath();

    const QColor arrowColor = thumbColor();
    painter->fillPath(path, arrowColor);
    painter->strokePath(path, QPen(arrowColor, Metrics::Stroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
}
