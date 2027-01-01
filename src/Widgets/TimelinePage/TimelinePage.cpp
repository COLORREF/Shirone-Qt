#include "TimelinePage.h"
#include "TimelineCard.h"
#include "Widgets/CardControls/CardGrid.h"
#include <QVBoxLayout>
#include <utility>

TimelinePage::TimelinePage(const Home::Timeline &data, QWidget *footer, QWidget *parent) :
    CollectionPage({Site::Timeline, UiMetrics::IconKind::Timeline, tr("%1 个节点"), tr("暂无数据"),
                    UiMetrics::IconKind::EventBusy, tr("没有符合该分类的节点")},
                   data, data.items.isEmpty(), footer, parent),
    _items(data.items)
{}

void TimelinePage::buildList(QVBoxLayout *body)
{
    _grid = new CardGrid(body->parentWidget(), 0, [](int) { return 1; });
    body->addSpacing(4);
    body->addWidget(_grid);
    QHash<QString, Home::Category> categories;
    for (const auto &category: _collection.categories)
        categories.insert(category.key, category);
    _cards.clear();
    for (const auto &item: _items)
    {
        auto *card = new TimelineCard(item, categories.value(item.category), _metrics.rootFontSize(),
                                      _metrics.narrowArchive, _grid);
        card->hide();
        connect(card, &TimelineCard::linkRequested, this, &CollectionPage::linkRequested);
        _cards.append(card);
    }
}

int TimelinePage::showResults()
{
    QList<QWidget *> matches;
    for (int i = 0; i < _cards.size(); ++i)
        if (_current.selection.isEmpty() || _items[i].category == _current.selection)
            matches.append(_cards[i]);

    // 连线只连接筛选后的相邻节点，末节点不留空白。
    const int count = int(matches.size());
    for (int i = 0; i < count; ++i)
        static_cast<TimelineCard *>(matches.at(i))->setEdges(i == 0, i == count - 1);
    _grid->display(std::move(matches));
    return count;
}
