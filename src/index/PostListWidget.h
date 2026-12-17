#pragma once

#include "Widgets/TransitionStackedWidget/TransitionStackedWidget.h"

class PostListWidget final : public TransitionPage
{
    Q_OBJECT
public:
    using TransitionPage::TransitionPage;
    struct Page
    {
        QString categoryId;
        int number = 1;
        bool archive = false;
        bool operator==(const Page &) const = default;
    };

    void setPage(Page target);
    void setPageNumber(int number) { setPage({_current.categoryId, number, _current.archive}); }
    void setItems(const QList<QWidget *> &cards, QWidget *pagination, QWidget *footer);

signals:
    void pageSelected(const QString &categoryId, int number);

private:
    QList<Item> transitionItems() const override;
    bool hasPendingContent() const override { return _target != _current; }
    void commitContent() override;

    Page _current;
    Page _target;
    QList<QWidget *> _cards;
    QWidget *_pagination = nullptr;
    QWidget *_footer = nullptr;
};
