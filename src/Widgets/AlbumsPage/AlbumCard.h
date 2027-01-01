#pragma once

#include "Core/Home/HomeTypes.h"
#include "Widgets/CardControls/CardImage.h"
#include "Widgets/CardControls/GridTile.h"

class AlbumCard final : public GridTile
{
public:
    AlbumCard(const Home::Album &album, int rem, QWidget *parent);
    int heightForWidth(int width) const override;

private:
    void paintContent(QPainter &painter) override;
    int layoutBody(int width, QPainter *painter) const;
    const Home::Album _album;
    CardImage _cover;
};

class AlbumHeader final : public QWidget
{
public:
    AlbumHeader(const Home::Album &album, int rem, QWidget *parent);
    QAbstractButton *back;

private:
    void resizeEvent(QResizeEvent *) override;
    void paintEvent(QPaintEvent *) override;
    const int _rem;
    const bool _hasCover;
    CardImage _cover;
    QRect _area;
};
