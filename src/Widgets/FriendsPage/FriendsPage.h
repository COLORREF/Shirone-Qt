#pragma once

#include "Widgets/CardControls/CollectionPage.h"

class FriendGrid;
class Pagination;

class FriendsPage final : public CollectionPage
{
    Q_OBJECT
public:
    FriendsPage(const Home::Friends &data, QWidget *footer, QWidget *parent);

private:
    void buildList(QVBoxLayout *body) override;
    int showResults() override;

    const Home::Friends _data;
    FriendGrid *_grid = nullptr;
    Pagination *_pagination = nullptr;
};
