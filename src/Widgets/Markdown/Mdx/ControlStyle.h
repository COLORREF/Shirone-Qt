#pragma once

#include "Atom.h"
#include <QVariantAnimation>

namespace Markdown::Mdx::Controls
{
    using namespace Metrics;

    // 参考 M3E 的间距与字号随根字号缩放，描边、圆角和状态层为固定令牌。
    inline constexpr qreal Disabled = .38, Hover = .08, Press = .12;
    inline constexpr int ShortMs = 150, MediumMs = 250;
    inline constexpr int FocusWidth = 2, SegmentGap = 2, ChipCheck = 18;

    inline bool keyboardFocus(const QWidget &widget)
    {
        return widget.hasFocus() && widget.testAttribute(Qt::WA_KeyboardFocusChange);
    }

    inline QColor opacity(QColor color, qreal fraction)
    {
        color.setAlphaF(fraction);
        return color;
    }

    class Transition final : public QVariantAnimation
    {
    public:
        explicit Transition(QWidget *owner)
        {
            QEasingCurve ease(QEasingCurve::BezierSpline);
            ease.addCubicBezierSegment({.2, 0}, {0, 1}, {1, 1});
            setEasingCurve(ease);
            connect(this, &QVariantAnimation::valueChanged, owner, qOverload<>(&QWidget::update));
        }

        void moveTo(bool active, bool reduceMotion, int ms = MediumMs)
        {
            stop();
            const qreal target = active ? 1. : 0.;
            const qreal from = reduceMotion ? target : value();
            setDuration(ms);
            setStartValue(from);
            setEndValue(target);
            start();
            if (from == target)
                setCurrentTime(ms);
        }

        qreal value() const
        {
            return currentValue().toReal();
        }
    };

    Atom *createInput(const QString &kind, const QJsonObject &props, QWidget *parent);
} // namespace Markdown::Mdx::Controls
