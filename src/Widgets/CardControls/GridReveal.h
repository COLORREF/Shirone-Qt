#pragma once

#include "Widgets/UiMotion.h"
#include <QPainter>
#include <QWidget>

// 卡片和内部按钮共用一次入场计时，只移动画面，不改变栅格布局。
class GridReveal final
{
public:
    explicit GridReveal(QWidget *owner) :
        _motion(owner, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Decelerate),
        _curve(_motion.easingCurve())
    {
        _motion.setEasingCurve(QEasingCurve::Linear);
        QObject::connect(&_motion, &UiMotion::valueChanged, owner, qOverload<>(&QWidget::update));
    }

    void play(int index)
    {
        // 延迟合并到同一个时间轴，连续筛选时不会遗留延时回调。
        const int delay = qMin(index, UiMetrics::Collection::MaxRevealSteps) * UiMetrics::Collection::RevealStepMs;
        _motion.setDuration(delay + UiMetrics::Motion::MediumMs);
        _motion.play(-qreal(delay) / UiMetrics::Motion::MediumMs, 1.);
    }

    void apply(QPainter &p, int rem) const
    {
        if (_motion.state() == QAbstractAnimation::Stopped)
            return;
        const qreal progress = _curve.valueForProgress(qMax(0., _motion.currentValue().toReal()));
        p.setOpacity(progress);
        p.translate(0, (1 - progress) * rem / 4);
    }

private:
    UiMotion _motion;
    const QEasingCurve _curve;
};
