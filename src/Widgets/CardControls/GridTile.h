#pragma once

#include "Widgets/UiMotion.h"
#include <QAbstractButton>

// 整张卡片作为按钮。友链使用静态样式，罗盘和相册在此基础上增加动效。
class TileButton : public QAbstractButton
{
public:
    TileButton(const QString &title, int rem, QWidget *parent);

protected:
    void paintTile(QPainter &painter, bool highlightOnHover);
    const int _rem;

private:
    virtual void paintContent(QPainter &painter) = 0;
    void keyPressEvent(QKeyEvent *event) override;
    void paintEvent(QPaintEvent *) override;
};

class GridTile : public TileButton
{
public:
    GridTile(const QString &title, int rem, QWidget *parent);
    void reveal(int index);

protected:
    qreal hover() const
    {
        return _hover.currentValue().toReal();
    }

private:
    bool event(QEvent *event) override;
    void paintEvent(QPaintEvent *) override;
    UiMotion _hover{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Decelerate};
    UiMotion _reveal{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Decelerate};
};
