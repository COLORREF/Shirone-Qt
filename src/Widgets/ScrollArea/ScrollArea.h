//
// Created by TX on 2026/6/12.
//

#ifndef SHIRONE_QT_SCROLLAREA_H
#define SHIRONE_QT_SCROLLAREA_H

#include <QScrollArea>

class ScrollArea : public QScrollArea
{
    Q_OBJECT

public:
    explicit ScrollArea(QWidget *parent = nullptr);

protected:
    bool event(QEvent *event) override;
    bool viewportEvent(QEvent *event) override;

private:
    bool _applyingScroll = false;
};

#endif // SHIRONE_QT_SCROLLAREA_H
