#include "SeriesCard.h"

SeriesCard::SeriesCard(const QList<CategoryItem> &items, QWidget *parent) :
    CategoriesCard(QStringLiteral("系列"), items, QStringLiteral("查看全部系列"), parent)
{
    _hideWhenEmpty = true;
    rebuild();
}
