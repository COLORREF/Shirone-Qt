#pragma once

#include "Widgets/CardControls/CollectionPage.h"

class CardGrid;

// 四个栏目在编译时选择条目与卡片类型，共享分类过滤、网格和控件生命周期。
template <typename Entry> class ShowcasePage final : public CollectionPage
{
public:
    ShowcasePage(const Home::Catalog<Entry> &data, QWidget *footer, QWidget *parent = nullptr);

private:
    static Section section();
    void buildList(QVBoxLayout *body) override;
    int showResults() override;

    const QVector<Entry> _items;
    CardGrid *_grid = nullptr;
    QList<QWidget *> _cards;
};
