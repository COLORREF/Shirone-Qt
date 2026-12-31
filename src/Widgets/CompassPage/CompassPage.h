#pragma once

#include "Widgets/CardControls/CollectionPage.h"

class CardGrid;
class CompassTile;

class CompassPage final : public CollectionPage
{
    Q_OBJECT
public:
    CompassPage(const Home::Compass &data, QWidget *footer, QWidget *parent = nullptr);

private:
    struct Shelf
    {
        QWidget *panel;
        CardGrid *grid;
        QList<CompassTile *> tiles;
    };
    void buildFilters(CardFlow *flow) override;
    void buildList(QVBoxLayout *body) override;
    int showResults() override;

    const QVector<Home::CompassGroup> _groups;
    QList<Shelf> _shelves;
};
