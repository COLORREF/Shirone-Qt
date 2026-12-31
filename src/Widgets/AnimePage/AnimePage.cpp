#include "AnimePage.h"
#include "AnimeCard.h"
#include "AnimeStatus.h"
#include "Widgets/ArchivePage/ArchiveControls.h"
#include "Widgets/CardControls/CardFlow.h"
#include <QButtonGroup>
#include <QHBoxLayout>
#include <algorithm>

#ifdef Q_OS_WASM
#include <emscripten.h>
// 与参考页使用相同的独立布局偏好。浏览器禁用存储时仍可在本次会话切换。
// clang-format off
EM_JS(int, readAnimeLayout, (), {
    try { return localStorage.getItem("shirone:anime-layout-mode") === "list"; }
    catch { return 0; }
});
EM_JS(void, saveAnimeLayout, (int list), {
    try { localStorage.setItem("shirone:anime-layout-mode", list ? "list" : "grid"); }
    catch {}
});
// clang-format on
#endif

AnimePage::AnimePage(const Home::Anime &data, QWidget *footer, QWidget *parent) :
    PagedCollectionPage({"anime", UiMetrics::IconKind::Anime, tr("%1 部番剧"), true, "status",
                         tr("当前数据源中暂无番剧条目"), UiMetrics::IconKind::TvOff},
                        data, data.items.size(), footer, parent),
    _items(data.items)
{
#ifdef Q_OS_WASM
    _list = readAnimeLayout();
#endif
}

QWidget *AnimePage::tools(QWidget *parent)
{
    auto *mode = new QWidget(parent);
    mode->setAccessibleName(tr("布局方式"));
    auto *row = new QHBoxLayout(mode);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(2);
    auto *group = new QButtonGroup(mode);
    const ArchiveControls::Scale scale{_metrics.rootFontSize(), _metrics.stacked};
    auto *grid = ArchiveControls::segment(mode, scale, tr("网格布局"), UiMetrics::IconKind::GridView);
    auto *list = ArchiveControls::segment(mode, scale, tr("列表布局"), UiMetrics::IconKind::ViewList);
    grid->setObjectName("animeGridMode");
    list->setObjectName("animeListMode");
    for (auto *button: {grid, list})
    {
        group->addButton(button);
        row->addWidget(button);
    }
    (_list ? list : grid)->setChecked(true);
    connect(list, &QAbstractButton::toggled, this, &AnimePage::setListMode);
    return mode;
}

void AnimePage::buildFilters(CardFlow *flow)
{
    flow->setAccessibleName(tr("按状态筛选番剧"));
    if (_collection.tags.size() < 2)
        return;
    for (const auto &key: _collection.tags)
    {
        const auto status = animeStatus(key);
        addFilter(flow, key, status.label, status.icon);
    }
}

void AnimePage::setListMode(bool list)
{
    _list = list;
#ifdef Q_OS_WASM
    saveAnimeLayout(list);
#endif
    for (auto *card: findChildren<AnimeCard *>())
        card->setListMode(list);
    arrangeCards();
}

int AnimePage::columns(int) const
{
    if (_list)
        return _metrics.wideAnimeList ? 2 : 1;
    return _metrics.narrowArchive ? 2 : _metrics.stacked ? 3 : 4;
}

bool AnimePage::matches(int index, const QString &term) const
{
    const auto &item = _items[index];
    if (!_current.tag.isEmpty() && item.status != _current.tag)
        return false;
    const auto found = [&](const QString &value) { return value.contains(term, Qt::CaseInsensitive); };
    return term.isEmpty() || found(item.title) || found(item.description) || found(item.studio) || found(item.year) ||
           std::any_of(item.genres.cbegin(), item.genres.cend(), found);
}

QWidget *AnimePage::createCard(int index, QWidget *parent)
{
    auto *card = new AnimeCard(_items[index], _metrics.rootFontSize(), parent);
    card->setListMode(_list);
    connect(card, &AnimeCard::linkRequested, this, &CollectionPage::linkRequested);
    return card;
}
