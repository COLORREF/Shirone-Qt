#include "FriendsPage.h"
#include "FriendCard.h"
#include "Widgets/Pagination/Pagination.h"
#include <QVBoxLayout>
#include <algorithm>
#include <utility>

namespace
{
    bool matches(const Home::Friend &item, const QString &term)
    {
        const auto found = [&](const QString &value) { return value.contains(term, Qt::CaseInsensitive); };
        return term.isEmpty() || found(item.title) || found(item.description) || found(item.host) ||
               std::any_of(item.tags.cbegin(), item.tags.cend(), found);
    }
} // namespace

// 与参考页的 auto-fill 一致，按中栏的实际宽度排版。即使筛选后只剩一张也保留列宽。
class FriendGrid final : public QWidget
{
public:
    FriendGrid(int rem, QWidget *parent) :
        QWidget(parent),
        _rem(rem)
    {}

    void display(const QVector<const Home::Friend *> &items, FriendsPage *page)
    {
        for (auto *card: std::as_const(_cards))
            card->hide();
        _cards.clear();
        for (const auto *item: items)
        {
            auto *&card = _cache[item];
            if (!card)
            {
                card = new FriendCard(*item, _rem, this);
                connect(card, &QAbstractButton::clicked, page, [page, item] { emit page->linkRequested(item->url); });
            }
            _cards.append(card);
            card->show();
        }
        arrange();
    }

protected:
    void resizeEvent(QResizeEvent *) override
    {
        arrange();
    }

private:
    void arrange()
    {
        const int cols = qMax(1, (width() + _rem) / (18 * _rem));
        const int w = (width() + _rem) / cols - _rem;
        int y = 0;
        for (int i = 0; i < _cards.size(); i += cols)
        {
            const int end = qMin(i + cols, int(_cards.size()));
            int height = 0;
            for (int j = i; j < end; ++j)
                height = qMax(height, _cards[j]->heightForWidth(w));
            for (int j = i; j < end; ++j)
                _cards[j]->setGeometry((j - i) * (w + _rem), y, w, height);
            y += height + _rem;
        }
        setFixedHeight(qMax(0, y - _rem));
    }
    const int _rem;
    QHash<const Home::Friend *, FriendCard *> _cache;
    QList<FriendCard *> _cards;
};

FriendsPage::FriendsPage(const Home::Friends &data, QWidget *footer, QWidget *parent) :
    CollectionPage({"friends", UiMetrics::IconKind::Friends, tr("%1 个友链"), true}, data, data.items.isEmpty(), footer,
                   parent),
    _data(data)
{}

void FriendsPage::buildList(QVBoxLayout *body)
{
    _grid = new FriendGrid(_metrics.rootFontSize(), body->parentWidget());
    body->addWidget(_grid);
    _pagination = new Pagination(body->parentWidget());
    _pagination->applyLayout(_metrics);
    body->addWidget(_pagination);
    connect(_pagination, &Pagination::pageRequested, this, [this](int page) {
        filter({_current.query, _current.tag, page});
        emit scrollRequested();
    });
}

int FriendsPage::showResults()
{
    const auto term = _current.query.trimmed();
    QVector<const Home::Friend *> matchesList;
    for (const auto &item: _data.items)
        if ((_current.tag.isEmpty() || item.tags.contains(_current.tag)) && matches(item, term))
            matchesList.append(&item);

    const int count = int(matchesList.size()), size = _data.pageSize;
    _pagination->setPage(_current.page, (count + size - 1) / size);
    _current.page = _pagination->currentPage();
    _grid->display(matchesList.mid((_current.page - 1) * size, size), this);
    return count;
}
