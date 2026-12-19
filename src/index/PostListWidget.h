#pragma once

#include "Widgets/TransitionStackedWidget/TransitionStackedWidget.h"

class PostListWidget final : public TransitionPage
{
    Q_OBJECT
public:
    using TransitionPage::TransitionPage;
    void setPageNumber(int number);
    void setItems(const QList<QWidget *> &cards, QWidget *pagination, QWidget *footer);

signals:
    void pageSelected(int number);

private:
    QList<Item> transitionItems() const override;
    bool hasPendingContent() const override { return _target != _current; }
    void commitContent() override;

    int _current = 1;
    int _target = 1;
    QList<QWidget *> _cards;
    QWidget *_pagination = nullptr;
    QWidget *_footer = nullptr;
};
