#pragma once

#include "ArchiveControls.h"
#include <QSet>
#include "Core/SizeManager/ResponsiveLayout.h"
#include "Widgets/TransitionStackedWidget/TransitionStackedWidget.h"

class ShironeCard;
class QVBoxLayout;

class ArchivePage final : public TransitionPage
{
    Q_OBJECT
public:
    enum class View
    {
        All,
        Categories,
        Tags,
        SeriesIndex,
        Series,
        Category,
        Tag
    };
    ArchivePage(const Home::HomeData &data, QWidget *footer, QWidget *parent);
    void navigate(View view, const QString &id = {});
    void applyLayout(const ResponsiveLayout::Metrics &metrics);
    bool isIndex() const
    {
        return _current.view == View::Categories || _current.view == View::Tags || _current.view == View::SeriesIndex;
    }
    ShironeCard *card() const
    {
        return _card;
    }

signals:
    void navigationRequested(View view, const QString &id);
    void postRequested(const QString &id);

private:
    using Grouping = ArchiveControls::Grouping;
    struct Location
    {
        View view = View::All;
        QString id;
        bool operator==(const Location &) const = default;
    };
    bool hasPendingContent() const override
    {
        return _target != _current;
    }
    void commitContent() override;
    QList<Item> transitionItems() const override;
    void rebuild();
    void clearBodyAfter(QWidget *anchor);
    void buildGroups(const QSet<QString> &allowed);
    void buildIndex();
    void addHeading(UiMetrics::IconKind icon, const QString &title, const QString &summary);
    void addFilter(View index, const QString &label, const QString &value, int count);
    void buildTimeline();
    void showEmpty();
    void buildSwitch();
    void addGroup(const Home::ArchiveGroup &group, bool first);

    Home::Archive _archive;
    QHash<QString, Home::PostSummary> _posts;
    QVector<Home::TaxonomyItem> _categories, _series, _tags;
    QHash<QString, bool> _collapsed;
    Location _current, _target;
    Grouping _grouping = Grouping::Year;
    ShironeCard *_card;
    QWidget *_footer;
    QVBoxLayout *_body;
    int _rem = UiMetrics::Viewport::NormalRem;
    bool _narrow = false;
    bool _stacked = false;
};
