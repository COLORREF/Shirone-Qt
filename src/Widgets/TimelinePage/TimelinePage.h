#pragma once

#include "Widgets/CardControls/CollectionPage.h"

class CardGrid;
class TimelineCard;

class TimelinePage final : public CollectionPage
{
    Q_OBJECT
public:
    TimelinePage(const Home::Timeline &data, QWidget *footer, QWidget *parent = nullptr);

private:
    void buildList(QVBoxLayout *body) override;
    int showResults() override;
    const QVector<Home::TimelineItem> _items;
    CardGrid *_grid = nullptr;
    QList<TimelineCard *> _cards;
};
