#pragma once

#include "Core/Home/HomeTypes.h"
#include "Widgets/CardControls/CardImage.h"
#include <QAbstractButton>

class FriendCard final : public QAbstractButton
{
    Q_OBJECT
public:
    FriendCard(const Home::Friend &item, int rem, QWidget *parent);
    QSize sizeHint() const override;
    int heightForWidth(int width) const override;

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    int layoutContent(int width, QPainter *painter) const;
    int _rem;
    const Home::Friend _item;
    CardImage _avatar;
};
