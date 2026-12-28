//
// Created by TX on 2026/6/25.
// 移植自 QWidget-FancyUI /src/Fancy/Widgets/ScrollBar/
//

#ifndef SHIRONE_QT_SCROLLBAR_H
#define SHIRONE_QT_SCROLLBAR_H

#include <QScrollBar>
#include <QTimer>
#include "Widgets/UiMotion.h"

class ScrollBar final : public QScrollBar
{
    Q_OBJECT

public:
    explicit ScrollBar(QWidget *parent = nullptr);

    explicit ScrollBar(Qt::Orientation orientation, QWidget *parent = nullptr);
    void reveal();
    qreal opacity() const
    {
        return _opacity;
    }

protected:
    void enterEvent(QEnterEvent *) override;
    void leaveEvent(QEvent *) override;

private:
    QTimer _idle;
    UiMotion _fade{this, UiMetrics::Motion::ShortMs, UiMetrics::Motion::Emphasized};
    qreal _opacity = 0;
};

#endif // SHIRONE_QT_SCROLLBAR_H
