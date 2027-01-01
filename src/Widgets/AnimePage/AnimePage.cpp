#include "AnimePage.h"
#include "AnimeCard.h"
#include "AnimeStatus.h"
#include "Widgets/CardControls/SegmentedControl.h"
#include "Widgets/CardControls/CardFlow.h"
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
    PagedCollectionPage({Site::Anime, UiMetrics::IconKind::Anime, tr("%1 部番剧"),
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
    using Icon = UiMetrics::IconKind;
    auto *mode = new SegmentedControl(tr("布局方式"), _metrics.rootFontSize(),
                                      {{tr("网格布局"), Icon::GridView, "animeGridMode"},
                                       {tr("列表布局"), Icon::ViewList, "animeListMode"}},
                                      _list ? 1 : 0, parent);
    connect(mode, &SegmentedControl::currentChanged, this, [this](int index) { setListMode(index == 1); });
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
    if (!_current.selection.isEmpty() && item.status != _current.selection)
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
