#pragma once

#include "Core/Home/CollectionRoute.h"
#include "Core/Home/HomeTypes.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include "Widgets/TransitionStackedWidget/TransitionStackedWidget.h"

class QAbstractButton;
class QLabel;
class CollectionSearch;
class QVBoxLayout;
class CardFlow;
class ShironeCard;

class CollectionPage : public TransitionPage
{
    Q_OBJECT
public:
    virtual void applyLayout(const ResponsiveLayout::Metrics &metrics);
    void navigate(const QUrl &url);
    QUrl location() const;
    Site::Kind kind() const
    {
        return _section.route.kind;
    }
    ShironeCard *card() const
    {
        return _card;
    }

signals:
    void linkRequested(const QUrl &url);
    void locationChanged();
    void scrollRequested();
    void scrollToPositionRequested(int localY);

protected:
    struct Section
    {
        Site::CollectionRoute route;
        UiMetrics::IconKind icon;
        QString countLabel;
        QString emptyLabel = tr("暂无数据");
        UiMetrics::IconKind emptyIcon = UiMetrics::IconKind::SearchOff;
        QString noResultsLabel;
    };
    CollectionPage(Section section, const Home::Collection &data, bool empty, QWidget *footer, QWidget *parent);

    using Filter = Site::CollectionState;
    bool listNeedsRebuild() const
    {
        return _rebuildList;
    }
    void filter(Filter state);
    void addFilter(CardFlow *flow, const QString &key, const QString &label,
                   UiMetrics::IconKind icon = UiMetrics::IconKind::Count);
    const Home::Collection _collection;
    Filter _current;
    ResponsiveLayout::Metrics _metrics;

private:
    virtual QWidget *tools(QWidget *)
    {
        return nullptr;
    }
    virtual void buildFilters(CardFlow *flow);
    virtual void buildList(QVBoxLayout *body) = 0;
    virtual void buildDetail(QVBoxLayout *) {}
    virtual int showResults() = 0;
    bool hasPendingContent() const override
    {
        return _target != _current;
    }
    void commitContent() override;
    QList<Item> transitionItems() const override;
    void buildPanel();
    void updateResults();

    const Section _section;
    const bool _noData;
    Filter _target;
    QWidget *_footer;
    ShironeCard *_card;
    QWidget *_panel = nullptr;
    bool _rebuildList = false;
    CollectionSearch *_search = nullptr;
    QHash<QString, QAbstractButton *> _chips;
    QLabel *_count = nullptr;
    QLabel *_empty = nullptr;
};
