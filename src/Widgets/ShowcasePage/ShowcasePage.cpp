#include "ShowcasePage.h"
#include "ShowcaseCard.h"
#include "Core/Home/CollectionFilter.h"
#include "Widgets/CardControls/CardGrid.h"
#include "Widgets/SkillsPage/SkillCard.h"
#include <QVBoxLayout>
#include <type_traits>
#include <utility>

namespace
{
    using Icon = UiMetrics::IconKind;

    bool matches(const Home::Project &item, QStringView term)
    {
        return Home::matchesField(term, {item.title, item.summary, item.category, item.phase, item.year},
                                  item.technologies);
    }

    bool matches(const Home::Device &item, QStringView term)
    {
        return Home::matchesField(term, {item.name, item.brand, item.specs, item.description, item.year}, {});
    }

    bool matches(const Home::Game &item, QStringView term)
    {
        return Home::matchesField(term, {item.name, item.developer, item.platform, item.year, item.description}, item.tags);
    }
} // namespace

template <> auto ShowcasePage<Home::Project>::section() -> Section
{
    return {Site::Projects, Icon::Projects, tr("%1 个项目"), tr("暂无数据"), Icon::Projects, tr("没有符合该分类的项目")};
}

template <> auto ShowcasePage<Home::Device>::section() -> Section
{
    return {Site::Devices, Icon::Devices, tr("%1 款设备"), tr("暂无数据"), Icon::Devices,
            tr("没有找到匹配的设备"), tr("按名称、品牌或规格搜索...")};
}

template <> auto ShowcasePage<Home::Game>::section() -> Section
{
    return {Site::Games, Icon::Games, tr("%1 款游戏"), tr("暂无数据"), Icon::Games,
            tr("没有找到匹配的游戏"), tr("按名称、开发商或类型搜索...")};
}

template <> auto ShowcasePage<Home::Skill>::section() -> Section
{
    return {Site::Skills, Icon::Skills, tr("%1 项技能"), tr("暂无数据"), Icon::Skills};
}

template <typename Entry>
ShowcasePage<Entry>::ShowcasePage(const Home::Catalog<Entry> &data, QWidget *footer, QWidget *parent) :
    CollectionPage(section(), data, data.items.isEmpty(), footer, parent),
    _items(data.items)
{}

template <typename Entry> void ShowcasePage<Entry>::buildList(QVBoxLayout *body)
{
    constexpr bool skills = std::is_same_v<Entry, Home::Skill>;
    constexpr bool masonry = std::is_same_v<Entry, Home::Project> || std::is_same_v<Entry, Home::Device>;
    const int rem = _metrics.rootFontSize();
    const int gap = masonry && _metrics.compact ? 12 : 16;
    const bool single = !skills && _metrics.compact;
    const auto mode = skills ? CardGrid::Layout::AutoFit
                             : masonry && !single ? CardGrid::Layout::Masonry : CardGrid::Layout::Rows;
    _grid = new CardGrid(body->parentWidget(), gap, [=](int width) {
        const int minimum = (skills ? 16 : 18) * rem;
        return single ? 1 : qMax(1, (width + gap) / (minimum + gap));
    }, mode);
    body->addWidget(_grid);
    _cards.clear();
    for (const auto &item: _items)
    {
        using Card = std::conditional_t<skills, SkillCard, ShowcaseCard>;
        auto *card = new Card(item, rem, _grid);
        card->hide();
        if constexpr (!skills)
        {
            connect(card, &ShowcaseCard::linkRequested, this, &CollectionPage::linkRequested);
            connect(card, &ShowcaseCard::layoutChanged, _grid, &CardGrid::arrange);
        }
        _cards.append(card);
    }
}

template <typename Entry> int ShowcasePage<Entry>::showResults()
{
    const auto term = _current.query.trimmed();
    QList<QWidget *> visible;
    for (int i = 0; i < _items.size(); ++i)
    {
        const auto &item = _items[i];
        if (!_current.selection.isEmpty() && _current.selection != item.category)
            continue;
        if constexpr (!std::is_same_v<Entry, Home::Skill>)
            if (!matches(item, term))
                continue;
        visible.append(_cards[i]);
    }
    const int count = int(visible.size());
    _grid->display(std::move(visible));
    return count;
}

template class ShowcasePage<Home::Project>;
template class ShowcasePage<Home::Device>;
template class ShowcasePage<Home::Game>;
template class ShowcasePage<Home::Skill>;
