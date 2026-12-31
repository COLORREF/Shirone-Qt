#pragma once
#include "Widgets/CardControls/PagedCollectionPage.h"

class FriendsPage final : public PagedCollectionPage
{
    Q_OBJECT
public:
    FriendsPage(const Home::Friends &data, QWidget *footer, QWidget *parent);

private:
    int columns(int width) const override;
    bool matches(int index, const QString &term) const override;
    QWidget *createCard(int index, QWidget *parent) override;
    const QVector<Home::Friend> _items;
};
