#include "PagedCollectionPage.h"
#include "CardGrid.h"
#include "Widgets/Pagination/Pagination.h"
#include <QVBoxLayout>
#include <utility>

PagedCollectionPage::PagedCollectionPage(Section section, const Home::Collection &data, int count, QWidget *footer,
                                         QWidget *parent) :
    CollectionPage(std::move(section), data, !count, footer, parent),
    _cards(count, nullptr)
{}

void PagedCollectionPage::applyLayout(const ResponsiveLayout::Metrics &metrics)
{
    const int before = _grid ? columns(_grid->width()) : 0;
    CollectionPage::applyLayout(metrics);
    if (_grid && !listNeedsRebuild() && before != columns(_grid->width()))
        arrangeCards();
}

void PagedCollectionPage::arrangeCards()
{
    _grid->arrange();
}

void PagedCollectionPage::buildList(QVBoxLayout *body)
{
    _cards.fill(nullptr);
    _grid = new CardGrid(body->parentWidget(), gridGap(), [this](int width) { return columns(width); });
    body->addWidget(_grid);
    _pagination = new Pagination(body->parentWidget());
    _pagination->setAccessibleName(tr("%1分页").arg(_collection.title));
    _pagination->applyLayout(_metrics);
    body->addWidget(_pagination);
    connect(_pagination, &Pagination::pageRequested, this, [this](int page) {
        filter({_current.query, _current.selection, page});
        emit scrollRequested();
    });
}

int PagedCollectionPage::showResults()
{
    const auto term = _current.query.trimmed();
    QList<int> result;
    for (int i = 0; i < _cards.size(); ++i)
        if (matches(i, term))
            result.append(i);
    const int count = int(result.size()), size = _collection.pageSize;
    _pagination->setPage(_current.page, (count + size - 1) / size);
    _current.page = _pagination->currentPage();
    QList<QWidget *> visible;
    for (const int index: result.mid((_current.page - 1) * size, size))
    {
        auto *&card = _cards[index];
        if (!card)
            card = createCard(index, _grid);
        visible.append(card);
    }
    _grid->display(std::move(visible));
    return count;
}
