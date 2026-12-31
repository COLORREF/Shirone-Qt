#include "FriendsPage.h"
#include "FriendCard.h"
#include <algorithm>

FriendsPage::FriendsPage(const Home::Friends &data, QWidget *footer, QWidget *parent) :
    PagedCollectionPage({"friends", UiMetrics::IconKind::Friends, tr("%1 个友链"), true}, data, data.items.size(),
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
    const auto found = [&](const QString &value) { return value.contains(term, Qt::CaseInsensitive); };
    return (_current.tag.isEmpty() || item.tags.contains(_current.tag)) &&
           (term.isEmpty() || found(item.title) || found(item.description) || found(item.host) ||
            std::any_of(item.tags.cbegin(), item.tags.cend(), found));
}

QWidget *FriendsPage::createCard(int index, QWidget *parent)
{
    auto *card = new FriendCard(_items[index], _metrics.rootFontSize(), parent);
    connect(card, &QAbstractButton::clicked, this, [this, index] { emit linkRequested(_items[index].url); });
    return card;
}
