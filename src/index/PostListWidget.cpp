#include "PostListWidget.h"
#include "Core/Defs.h"
#include <utility>

void PostListWidget::setPage(Page target)
{
    _target = std::move(target);
    emit contentRequested();
}

void PostListWidget::commitContent()
{
    if (!hasPendingContent())
        return;
    _current = _target;
    emit pageSelected(_current.categoryId, _current.number);
}

void PostListWidget::setItems(const QList<QWidget *> &cards, QWidget *pagination, QWidget *footer)
{
    _cards = cards;
    _pagination = pagination;
    _footer = footer;
}

QList<TransitionPage::Item> PostListWidget::transitionItems() const
{
    using namespace UiMetrics::PageTransition;
    QList<Item> items;
    int delay = 0;
    for (auto *card: _cards)
    {
        items.append({card, delay});
        delay += StaggerMs;
    }
    if (_pagination && !_pagination->isHidden())
        items.append({_pagination, delay});
    if (_footer && _footer->parentWidget() == this)
        items.append({_footer, FooterDelayMs});
    return items;
}
