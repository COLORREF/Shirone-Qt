#pragma once

#include "Core/Home/HomeTypes.h"
#include "Widgets/CardControls/CardImage.h"
#include "Widgets/CardControls/GridTile.h"

class CompassTile final : public GridTile
{
public:
    CompassTile(const Home::CompassEntry &entry, int rem, QWidget *parent);
    int heightForWidth(int width) const override;

private:
    void paintContent(QPainter &painter) override;
    int layoutContent(int width, QPainter *painter) const;
    void paintIcon(QPainter &p, const QRect &box) const;

    const UiMetrics::IconKind _icon;
    QString _initial, _note;
    CardImage _image;
};
