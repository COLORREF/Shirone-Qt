#pragma once

#include "Core/Home/HomeTypes.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include "Widgets/TransitionStackedWidget/TransitionStackedWidget.h"

class QAbstractButton;
class QLabel;
class QLineEdit;
class QVBoxLayout;
class ShironeCard;

class CollectionPage : public TransitionPage
{
    Q_OBJECT
public:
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

protected:
    struct Section
    {
        QString key;
        UiMetrics::IconKind icon;
        QString countLabel;
        bool paginated;
    };
    CollectionPage(Section section, const Home::Collection &data, bool empty, QWidget *footer, QWidget *parent);

    struct Filter
    {
        QString query, tag;
        int page = 1;
        bool operator==(const Filter &) const = default;
    };
    void filter(Filter state);
    Filter _current;
    ResponsiveLayout::Metrics _metrics;

private:
    virtual void buildList(QVBoxLayout *body) = 0;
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
    const Home::Collection _data;
    const bool _noData;
    Filter _target;
    QWidget *_footer;
    ShironeCard *_card;
    QWidget *_panel = nullptr;
    QLineEdit *_search = nullptr;
    QList<QAbstractButton *> _chips;
    QLabel *_count = nullptr;
    QLabel *_empty = nullptr;
};
