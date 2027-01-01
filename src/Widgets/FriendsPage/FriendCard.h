#pragma once

#include "Core/Home/HomeTypes.h"
#include "Widgets/CardControls/CardImage.h"
#include "Widgets/CardControls/GridTile.h"

class FriendCard final : public TileButton
{
    Q_OBJECT
public:
    FriendCard(const Home::Friend &item, int rem, QWidget *parent);
    QSize sizeHint() const override;
    int heightForWidth(int width) const override;

private:
    void paintContent(QPainter &painter) override;
    int layoutContent(int width, QPainter *painter) const;
    const Home::Friend _item;
    CardImage _avatar;
};
