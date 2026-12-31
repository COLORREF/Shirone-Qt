#include "PagedCollectionPage.h"
#include "Widgets/Pagination/Pagination.h"
#include <QVBoxLayout>
#include <utility>

class PagedCollectionPage::Grid final : public QWidget
{
public:
    Grid(PagedCollectionPage *page, QWidget *parent) :
        QWidget(parent),
        _page(page)
    {}

    void display(QList<QWidget *> visible)
    {
        for (auto *card: std::as_const(_visible))
            if (!visible.contains(card))
                card->hide();
        _visible = std::move(visible);
        arrange();
        for (auto *card: std::as_const(_visible))
            card->show();
    }

    void arrange()
    {
        const int cols = _page->columns(width());
        const int gap = _page->gridGap();
        const int w = qMax(1, (width() + gap) / cols - gap);
        int y = 0;
        for (int i = 0; i < _visible.size(); i += cols)
        {
            const int end = qMin(i + cols, int(_visible.size()));
            int height = 0;
            for (int j = i; j < end; ++j)
                height = qMax(height, _visible[j]->heightForWidth(w));
            for (int j = i; j < end; ++j)
                _visible[j]->setGeometry((j - i) * (w + gap), y, w, height);
            y += height + gap;
        }
        setFixedHeight(qMax(0, y - gap));
    }

private:
    void resizeEvent(QResizeEvent *) override
    {
        arrange();
    }

    PagedCollectionPage *_page;
    QList<QWidget *> _visible;
};

PagedCollectionPage::PagedCollectionPage(Section section, const Home::Collection &data, int count, QWidget *footer,
                                         QWidget *parent) :
    CollectionPage(std::move(section), data, !count, footer, parent),
    _cards(count, nullptr)
{}

void PagedCollectionPage::applyLayout(const ResponsiveLayout::Metrics &metrics)
{
    const int before = _grid ? columns(_grid->width()) : 0;
    CollectionPage::applyLayout(metrics);
    if (_grid && before != columns(_grid->width()))
        arrangeCards();
}

void PagedCollectionPage::arrangeCards()
{
    _grid->arrange();
}

void PagedCollectionPage::buildList(QVBoxLayout *body)
{
    _cards.fill(nullptr);
    _grid = new Grid(this, body->parentWidget());
    body->addWidget(_grid);
    _pagination = new Pagination(body->parentWidget());
    _pagination->applyLayout(_metrics);
    body->addWidget(_pagination);
    connect(_pagination, &Pagination::pageRequested, this, [this](int page) {
        filter({_current.query, _current.tag, page});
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
