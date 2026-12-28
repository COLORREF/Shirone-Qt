#pragma once
#include "Core/DisplaySettings/DisplaySettings.h"
#include <QVariantAnimation>

// 共用的数值过渡；切换到减少动态效果时直接到达目标状态。
class UiMotion final : public QVariantAnimation
{
public:
    UiMotion(QObject *parent, int duration, const std::array<QPointF, 2> &curve) :
        QVariantAnimation(parent)
    {
        QEasingCurve easing(QEasingCurve::BezierSpline);
        easing.addCubicBezierSegment(curve[0], curve[1], {1, 1});
        setEasingCurve(easing);
        setDuration(duration);
        connect(&DisplaySettings::instance(), &DisplaySettings::motionChanged, this, [this](bool reduced) {
            if (reduced && state() == Running)
                setCurrentTime(this->duration());
        });
    }

    void play(qreal from, qreal to)
    {
        // 双向均正向应用缓动曲线，快速反向时从当前画面接续。
        stop();
        {
            const QSignalBlocker blocker(this);
            setCurrentTime(0);
            setStartValue(from);
            setEndValue(to);
        }
        start();
        if (DisplaySettings::instance().options().reduceMotion)
            setCurrentTime(duration());
    }
};
