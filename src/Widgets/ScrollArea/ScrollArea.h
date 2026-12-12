//
// Created by TX on 2026/6/12.
//

#ifndef MIZUKI_QT_SCROLLAREA_H
#define MIZUKI_QT_SCROLLAREA_H


#include <QScrollArea>
#include <QVariantAnimation>


class ScrollArea : public QScrollArea
{
    Q_OBJECT

public:
    explicit ScrollArea(QWidget *parent = nullptr);

protected:
    void wheelEvent(QWheelEvent *event) override;

private:
    QVariantAnimation _wheelAnimation;
    bool _applyingWheelFrame = false;
};


#endif //MIZUKI_QT_SCROLLAREA_H
