//
// Created by TX on 2026/6/25.
// 移植自 QWidget-FancyUI /src/Fancy/Widgets/ScrollBar/
//

#ifndef SHIRONE_QT_SCROLLBAR_H
#define SHIRONE_QT_SCROLLBAR_H

#include <QScrollBar>

class ScrollBar final : public QScrollBar
{
    Q_OBJECT

public:
    explicit ScrollBar(QWidget *parent = nullptr);

    explicit ScrollBar(Qt::Orientation orientation, QWidget *parent = nullptr);
};

#endif // SHIRONE_QT_SCROLLBAR_H
