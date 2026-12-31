#pragma once

#include <QAbstractAnimation>
#include <QRect>

class QPainter;
class QWidget;

// 卡片和滑块共用的波浪轨道。由宿主传入进度和振幅，动画只负责水平流动。
class WavyProgress final : public QAbstractAnimation
{
public:
    explicit WavyProgress(QWidget *owner);
    void paint(QPainter &p, QRect area, qreal ratio, qreal amplitude, int thumb = 0);
    QRect area() const
    {
        return _area;
    }

private:
    int duration() const override
    {
        return 1000;
    }
    bool eventFilter(QObject *watched, QEvent *event) override;
    void updateCurrentTime(int) override;
    bool exposed() const;
    void suspend();

    QWidget *_owner;
    QRect _area;
};
