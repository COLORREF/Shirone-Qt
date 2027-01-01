#include "FriendsPage.h"
#include "FriendCard.h"
#include "Core/Home/CollectionFilter.h"

FriendsPage::FriendsPage(const Home::Friends &data, QWidget *footer, QWidget *parent) :
    PagedCollectionPage({Site::Friends, UiMetrics::IconKind::Friends, tr("%1 个友链")}, data, data.items.size(),
                        footer, parent),
    _items(data.items)
{}

int FriendsPage::columns(int width) const
{
    // 与参考页的 auto-fill 一致，筛选后只剩一张时仍保留列宽。
    const int rem = _metrics.rootFontSize();
    return qMax(1, (width + rem) / (18 * rem));
}

bool FriendsPage::matches(int index, const QString &term) const
{
    const auto &item = _items[index];
    return (_current.selection.isEmpty() || item.tags.contains(_current.selection)) &&
           Home::matchesField(term, {item.title, item.description, item.host}, item.tags);
}

QWidget *FriendsPage::createCard(int index, QWidget *parent)
{
    auto *card = new FriendCard(_items[index], _metrics.rootFontSize(), parent);
    connect(card, &QAbstractButton::clicked, this, [this, index] { emit linkRequested(_items[index].url); });
    return card;
}
