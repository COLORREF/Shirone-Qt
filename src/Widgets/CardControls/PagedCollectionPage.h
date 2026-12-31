#pragma once
#include "CollectionPage.h"

class CardGrid;
class Pagination;

// 网格按行对齐卡片高度。子页面只提供筛选规则、列数和卡片构造方法。
class PagedCollectionPage : public CollectionPage
{
public:
    void applyLayout(const ResponsiveLayout::Metrics &metrics) override;

protected:
    PagedCollectionPage(Section section, const Home::Collection &data, int count, QWidget *footer, QWidget *parent);
    void arrangeCards();

private:
    virtual int columns(int width) const = 0;
    virtual int gridGap() const
    {
        return _metrics.rootFontSize();
    }
    virtual bool matches(int index, const QString &term) const = 0;
    virtual QWidget *createCard(int index, QWidget *parent) = 0;
    void buildList(QVBoxLayout *body) override;
    int showResults() override;

    QVector<QWidget *> _cards;
    CardGrid *_grid = nullptr;
    Pagination *_pagination = nullptr;
};
