#ifndef SHIRONE_QT_SIDEBARCARDS_H
#define SHIRONE_QT_SIDEBARCARDS_H
#include "Widgets/ShironeCard/ShironeCard.h"
#include <QList>
#include "Core/Defs.h"

class QVBoxLayout;

// TODO（下一阶段）：完善卡片的抽象封装。
// - SidebarCard 统一标题、指示线、内容区和可选底部区的布局与样式接口。
// - 提取带计数列表供分类和系列复用，标签列表及索引按钮作为独立内容组件。
// - 增加 SidebarCardBuilder，提供分类、系列、标签等具体卡片的创建函数。
// - 允许派生 builder 添加创建函数、覆盖外壳或内容创建的虚函数。
// - 卡片接管内容 QWidget 的所有权；主题和尺寸继续沿用 Palette、UiMetrics。
// - 页面迁移为通过 builder 创建卡片，并验证迁移前后的视觉及断点布局一致。
// WidgetLayout 对应的侧栏容器：标题、强调线和内容间距。
class SidebarCard : public ShironeCard
{
public:
    explicit SidebarCard(const QString &title, QWidget *parent = nullptr);

    void setTitle(const QString &title);

protected:
    void paintEvent(QPaintEvent *event) override;

    // 清空内容区控件（保留布局本身），供派生类整体重建内容。
    void clearContent();

    QVBoxLayout *contentLayout;

private:
    QString _title;
};

// 分类/系列项：id 为生成脚本提供的稳定标识，name 用于显示，count 为徽标计数。
struct CategoryItem
{
    QString id;
    QString name;
    int count = 0;

    bool operator==(const CategoryItem &other) const
    {
        return id == other.id && name == other.name && count == other.count;
    }
};

// 标签项：id 为生成脚本提供的稳定标识，name 用于显示；点击上报 id，不按名称反查。
struct TagItem
{
    QString id;
    QString name;

    bool operator==(const TagItem &other) const;
};

// 名称 + 数量列表，分类与系列共用；内容按 setItems 整体重建。
class CategoriesCard : public SidebarCard
{
    Q_OBJECT

public:
    explicit CategoriesCard(const QList<CategoryItem> &items, QWidget *parent = nullptr);

    void setItems(const QList<CategoryItem> &items, int limit = UiMetrics::Sidebar::CategoryLimit);

    [[nodiscard]] const QList<CategoryItem> &items() const
    {
        return _items;
    }

signals:
    void itemActivated(const QString &itemId);

    void viewAllRequested();

protected:
    CategoriesCard(const QString &title, const QList<CategoryItem> &items, const QString &footerText, QWidget *parent);

    void rebuild();

    bool _hideWhenEmpty = false;

private:
    QString _footerText;
    int _limit = UiMetrics::Sidebar::CategoryLimit;
    QList<CategoryItem> _items;
};

// 标签 chip 列表：按配置限制展示数量，超出时显示“查看全部标签”。
class TagsCard : public SidebarCard
{
    Q_OBJECT

public:
    explicit TagsCard(const QList<TagItem> &tags, QWidget *parent = nullptr);

    void setTags(const QList<TagItem> &tags, int limit = UiMetrics::Sidebar::TagLimit);

    [[nodiscard]] QList<TagItem> tags() const;

signals:
    void tagActivated(const QString &tagId);

    void viewAllRequested();

private:
    void rebuild();

    int _limit = UiMetrics::Sidebar::TagLimit;
    QList<TagItem> _tags;
};

#endif // SHIRONE_QT_SIDEBARCARDS_H
