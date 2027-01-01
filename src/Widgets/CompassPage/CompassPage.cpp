#include "CompassPage.h"
#include "CompassTile.h"
#include "Widgets/CardControls/CardFlow.h"
#include "Widgets/CardControls/CardGrid.h"
#include "Widgets/CardControls/PageHeading.h"
#include <QVBoxLayout>
#include <utility>

CompassPage::CompassPage(const Home::Compass &data, QWidget *footer, QWidget *parent) :
    CollectionPage({Site::Compass, UiMetrics::IconKind::Compass, tr("%1 个站点"), tr("暂无数据"),
                    UiMetrics::IconKind::SearchOff, tr("没有符合条件的站点")},
                   data, data.groups.isEmpty(), footer, parent),
    _groups(data.groups)
{}

void CompassPage::buildFilters(CardFlow *flow)
{
    flow->setAccessibleName(tr("按分组筛选站点"));
    if (_groups.size() > 1)
        for (const auto &group: _groups)
            addFilter(flow, group.key, group.name, group.icon);
}

void CompassPage::buildList(QVBoxLayout *body)
{
    _shelves.clear();
    auto *list = new QVBoxLayout;
    list->setSpacing(UiMetrics::Collection::CompassGroupGap);
    body->addLayout(list);
    const int rem = _metrics.rootFontSize();
    const bool narrow = _metrics.narrowArchive;
    const int gap = narrow ? UiMetrics::Collection::CompassNarrowGap : UiMetrics::Collection::CompassGap;
    for (const auto &group: _groups)
    {
        auto *panel = new QWidget(body->parentWidget());
        panel->setAccessibleName(group.name);
        list->addWidget(panel);
        auto *section = new QVBoxLayout(panel);
        section->setContentsMargins(0, 0, 0, 0);
        section->setSpacing(3 * rem / 4);
        section->addWidget(
            new PageHeading(panel, rem, group.icon, group.name, group.blurb, PageHeading::Level::Section));
        auto *grid =
            new CardGrid(panel, gap, [=](int width) { return narrow ? 2 : qMax(1, (width + gap) / (11 * rem + gap)); });
        section->addWidget(grid);
        auto &shelf = _shelves.emplaceBack(Shelf{panel, grid, {}});
        for (const auto &entry: group.entries)
        {
            auto *tile = new CompassTile(entry, rem, grid);
            tile->hide();
            connect(tile, &QAbstractButton::clicked, this, [this, url = entry.url] { emit linkRequested(url); });
            shelf.tiles.append(tile);
        }
    }
}

int CompassPage::showResults()
{
    const auto term = _current.query.trimmed();
    int count = 0;
    for (int i = 0; i < _groups.size(); ++i)
    {
        const auto &shelf = _shelves.at(i);
        const auto &group = _groups[i];
        QList<QWidget *> matches;
        if (_current.selection.isEmpty() || group.key == _current.selection)
        {
            for (int j = 0; j < group.entries.size(); ++j)
            {
                const auto &entry = group.entries[j];
                if (!term.isEmpty() &&
                    !QStringList{entry.label, entry.note, entry.host}.join(' ').contains(term, Qt::CaseInsensitive))
                    continue;
                matches.append(shelf.tiles[j]);
            }
        }
        count += matches.size();
        shelf.panel->setVisible(!matches.isEmpty());
        shelf.grid->display(std::move(matches));
    }
    return count;
}
