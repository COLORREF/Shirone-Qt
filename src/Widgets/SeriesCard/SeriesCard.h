#ifndef SHIRONE_QT_SERIESCARD_H
#define SHIRONE_QT_SERIESCARD_H
#include "Widgets/SidebarCards/SidebarCards.h"

// 系列与分类共用「名称 + 数量徽标」列表样式；无系列时整卡隐藏。
class SeriesCard : public CategoriesCard
{
public:
    explicit SeriesCard(const QList<CategoryItem> &items, QWidget *parent = nullptr);
};

#endif // SHIRONE_QT_SERIESCARD_H
