#pragma once

#include "Core/Home/HomeTypes.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include "Widgets/TransitionStackedWidget/TransitionStackedWidget.h"

class QAbstractButton;
class QLabel;
class QLineEdit;
class FriendGrid;
class Pagination;
class ShironeCard;

class FriendsPage final : public TransitionPage
{
    Q_OBJECT
public:
    FriendsPage(const Home::Friends &data, QWidget *footer, QWidget *parent);
    void applyLayout(const ResponsiveLayout::Metrics &metrics);
    void navigate(const QUrl &url);
    QUrl location() const;
    ShironeCard *card() const
    {
        return _card;
    }

signals:
    void linkRequested(const QUrl &url);
    void locationChanged();
    void scrollRequested();

private:
    struct Filter
    {
        QString query, tag;
        int page = 1;
        bool operator==(const Filter &) const = default;
    };
    bool hasPendingContent() const override
    {
        return _target != _current;
    }
    void commitContent() override;
    QList<Item> transitionItems() const override;
    void buildPanel();
    void filter(Filter state);
    void updateResults();

    const Home::Friends _data;
    Filter _current, _target;
    ResponsiveLayout::Metrics _metrics;
    QWidget *_footer;
    ShironeCard *_card;
    QWidget *_panel = nullptr;
    QLineEdit *_search = nullptr;
    QList<QAbstractButton *> _chips;
    QLabel *_count = nullptr;
    QLabel *_empty = nullptr;
    FriendGrid *_grid = nullptr;
    Pagination *_pagination = nullptr;
};
