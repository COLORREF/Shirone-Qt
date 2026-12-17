#ifndef SHIRONE_QT_CATEGORYBAR_H
#define SHIRONE_QT_CATEGORYBAR_H
#include "Widgets/ShironeCard/ShironeCard.h"
#include "Widgets/SidebarCards/SidebarCards.h"

#include <QList>

class QAbstractButton;
class QButtonGroup;
class QHBoxLayout;
class QWidget;

// 首页/归档固定在左侧，分类项横向滚动；点击发出交互意图，由页面决定数据。
class CategoryBar : public ShironeCard
{
    Q_OBJECT

public:
    explicit CategoryBar(QWidget *parent = nullptr);

    // 批量替换分类项，保留当前选中项（若仍存在）。
    void setCategories(const QList<CategoryItem> &categories);

    // 以编程方式同步选中项；空 id 表示“首页/全部”，不会发出信号。
    void setSelectedCategory(const QString &categoryId);
    void setArchiveSelected();

    [[nodiscard]] QString selectedCategoryId() const
    {
        return _selectedId;
    }

signals:
    void categorySelected(const QString &categoryId);

    void homeRequested();

    void archiveRequested();

private:
    void clearCategoryPills();

    QButtonGroup *_group;
    QWidget *_list;
    QHBoxLayout *_itemsLayout;
    QAbstractButton *_homeButton;
    QAbstractButton *_archiveButton;
    QList<QAbstractButton *> _categoryPills;
    QString _selectedId;
};

#endif // SHIRONE_QT_CATEGORYBAR_H
