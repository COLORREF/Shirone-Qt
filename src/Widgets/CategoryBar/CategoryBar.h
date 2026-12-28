#pragma once
#include "Widgets/ShironeCard/ShironeCard.h"
#include "Core/Home/HomeTypes.h"

class QScrollArea;
class QHBoxLayout;

class CategoryBar : public ShironeCard
{
    Q_OBJECT
public:
    enum class Highlight
    {
        Filter,
        Article
    };

    explicit CategoryBar(QWidget *parent = nullptr);
    void setRootFontSize(int rem);
    void setCategories(const QList<Home::TaxonomyItem> &categories);
    // 导航决定选中态。文章所属分类只做提示，空 id 清除高亮。
    void setSelectedCategory(const QString &categoryId, Highlight highlight = Highlight::Filter);

signals:
    void categorySelected(const QString &categoryId);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    class Segment;
    void sizeSegments();
    void revealSelection();

    QScrollArea *_scroll;
    QHBoxLayout *_items;
    QList<Segment *> _segments;
    Segment *_active = nullptr;
    Highlight _highlight = Highlight::Filter;
    int _rem = 0;
};
