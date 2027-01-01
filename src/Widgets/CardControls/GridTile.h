#pragma once

#include "Widgets/UiMotion.h"
#include <QAbstractButton>

class GridTile : public QAbstractButton
{
public:
    GridTile(const QString &title, int rem, QWidget *parent);
    void reveal(int index);

protected:
    qreal hover() const
    {
        return _hover.currentValue().toReal();
    }
    const int _rem;

private:
    virtual void paintContent(QPainter &painter) = 0;
    bool event(QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void paintEvent(QPaintEvent *) override;
    UiMotion _hover{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Decelerate};
    UiMotion _reveal{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Decelerate};
};
