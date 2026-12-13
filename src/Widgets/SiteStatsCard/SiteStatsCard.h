#ifndef SHIRONE_QT_SITESTATSCARD_H
#define SHIRONE_QT_SITESTATSCARD_H
#include "Widgets/SidebarCards/SidebarCards.h"
#include "Widgets/SvgIcon/SvgIcon.h"

struct SiteStatsItem
{
    using Icon = SvgIcon::Kind;
    QString label;
    QString value;
    Icon icon = Icon::Article;

    bool operator==(const SiteStatsItem &other) const
    {
        return label == other.label && value == other.value && icon == other.icon;
    }
};

// 只展示调用方传入的统计值，不计算或请求站点数据。
class SiteStatsCard : public SidebarCard
{
public:
    explicit SiteStatsCard(const QList<SiteStatsItem> &items, QWidget *parent = nullptr);

    // 整体替换统计行；空列表时保留卡片外壳与标题。
    void setItems(const QList<SiteStatsItem> &items);

    [[nodiscard]] const QList<SiteStatsItem> &items() const
    {
        return _items;
    }

private:
    void rebuild();

    QList<SiteStatsItem> _items;
};

#endif // SHIRONE_QT_SITESTATSCARD_H
