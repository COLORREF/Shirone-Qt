#include "WavyProgress.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "Core/Paltette/Palette.h"
#include <QEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWidget>

namespace Track = UiMetrics::WavyProgress;

namespace
{
    // 每秒向左移动一个波长。首尾只取半波中落在进度范围内的那段曲线，保留圆头。
    QPainterPath wavePath(qreal left, qreal end, qreal y, qreal phase, qreal amplitude)
    {
        constexpr qreal half = Track::HalfWavelength;
        QPainterPath path;
        qreal h = Track::ControlHeight * amplitude;
        for (qreal x = left - phase * 2 * half; x < end; x += half, h = -h)
        {
            const qreal a = qMax(left, x), b = qMin(end, x + half);
            if (b <= a)
                continue;
            const qreal u = (a - x) / half, v = (b - x) / half;
            if (path.isEmpty())
                path.moveTo(a, y + 2 * h * u * (1 - u));
            path.quadTo((a + b) / 2, y + h * (u + v - 2 * u * v), b, y + 2 * h * v * (1 - v));
        }
        return path;
    }
} // namespace

int WavyProgress::duration() const
{
    return Track::PeriodMs;
}

WavyProgress::WavyProgress(QWidget *owner) :
    QAbstractAnimation(owner),
    _owner(owner)
{
    setLoopCount(-1);
    owner->installEventFilter(this);
    connect(&DisplaySettings::instance(), &DisplaySettings::motionChanged, this, [this](bool reduced) {
        if (reduced)
            suspend();
        else
            _owner->update(_area);
    });
}

bool WavyProgress::eventFilter(QObject *, QEvent *event)
{
    if (event->type() == QEvent::Hide)
        suspend();
    return false;
}

bool WavyProgress::exposed() const
{
    return _owner->visibleRegion().intersects(_area);
}

void WavyProgress::suspend()
{
    if (state() == Running)
        pause();
}

void WavyProgress::updateCurrentTime(int)
{
    if (exposed())
        _owner->update(_area);
    else
        suspend();
}

void WavyProgress::paint(QPainter &p, QRect area, qreal ratio, qreal amplitude, int thumb)
{
    _area = area;
    constexpr int cap = Track::TrackWidth / 2;
    const int y = area.center().y(), left = area.left() + cap, right = area.right() - cap;
    const int inset = qMax(0, thumb / 2 - cap);
    if (right - left <= 2 * inset)
        return suspend();

    const auto &colors = Palette::instance();
    // 滑块中心留出半径，轨道仍延伸到两端，刚开始播放时也能看到波动。
    const qreal end = left + inset + (right - left - 2 * inset) * qBound(0., ratio, 1.);
    const qreal track = ratio > 0 ? end + (thumb ? 10 : 8) : left;
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(colors[ColorRole::SecondaryContainer], Track::TrackWidth, Qt::SolidLine, Qt::RoundCap));
    if (track < right)
        p.drawLine(QPointF(track, y), QPointF(right, y));

    p.setPen(QPen(colors[ColorRole::Primary], Track::TrackWidth, Qt::SolidLine, Qt::RoundCap));
    if (ratio > 0 && amplitude > 0)
    {
        if (state() != Running && !DisplaySettings::instance().options().reduceMotion && exposed())
        {
            if (state() == Paused)
                resume();
            else
                start();
        }
        p.drawPath(wavePath(left, end, y, qreal(currentLoopTime()) / duration(), amplitude));
    }
    else
    {
        suspend();
        if (ratio > 0)
            p.drawLine(QPointF(left, y), QPointF(end, y));
    }

    if (thumb)
    {
        p.setPen(QPen(colors[ColorRole::SurfaceContainerLowest], 2));
        p.setBrush(colors[ColorRole::Primary]);
        const qreal radius = thumb / 2. - 1;
        p.drawEllipse(QPointF(end, y), radius, radius);
    }
    else
        p.drawPoint(right, y);
}
