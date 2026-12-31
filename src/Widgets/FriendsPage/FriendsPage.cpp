#include "FriendsPage.h"
#include "FriendCard.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/CardControls/CardFlow.h"
#include "Widgets/CardControls/PageHeading.h"
#include "Widgets/Pagination/Pagination.h"
#include "Widgets/ShironeCard/ShironeCard.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <algorithm>
#include <utility>

namespace
{
    class SearchField final : public QLineEdit
    {
    public:
        SearchField(int rem, QWidget *parent) :
            QLineEdit(parent),
            _rem(rem)
        {
            setObjectName("friendsSearch");
            setAccessibleName(tr("搜索友链"));
            setPlaceholderText(tr("搜索"));
            setClearButtonEnabled(true);
            setFont(UiFont::make(rem));
            setMaximumWidth(32 * rem);
            setFixedHeight(3 * rem);
            setTextMargins(3 * rem, 0, rem / 2, 0);
            auto refresh = [this] {
                const auto &colors = Palette::instance();
                setStyleSheet(QStringLiteral("QLineEdit {color:%1;background:transparent;border:1px solid %2;"
                                             "border-radius:%3px;} QLineEdit:focus {border:2px solid %4;}")
                                  .arg(colors[ColorRole::OnSurface].name(), colors[ColorRole::Outline].name())
                                  .arg(_rem / 2)
                                  .arg(colors[ColorRole::Primary].name()));
            };
            connect(&Palette::instance(), &Palette::appColorChange, this, refresh);
            refresh();
        }

    protected:
        void paintEvent(QPaintEvent *event) override
        {
            QLineEdit::paintEvent(event);
            QPainter painter(this);
            const int side = 3 * _rem / 2, inset = (height() - side) / 2;
            SvgIcon::paint(painter, SvgIcon::Kind::SearchRounded, QRect(inset, inset, side, side),
                           Palette::instance()[hasFocus() ? ColorRole::Primary : ColorRole::OnSurfaceVariant]);
        }

    private:
        int _rem;
    };

    class EmptyState final : public QLabel
    {
    public:
        EmptyState(const QString &text, int rem, QWidget *parent) :
            QLabel(text, parent)
        {
            setObjectName("friendsEmpty");
            setAlignment(Qt::AlignCenter);
            setContentsMargins(0, 4 * rem, 0, 0);
            setMinimumHeight(qRound(UiMetrics::Archive::EmptyRem * rem));
            setFont(UiFont::make(rem));
        }

    protected:
        void paintEvent(QPaintEvent *event) override
        {
            QLabel::paintEvent(event);
            QPainter painter(this);
            const int size = 5 * font().pixelSize() / 2;
            SvgIcon::paint(painter, SvgIcon::Kind::SearchOff,
                           QRect((width() - size) / 2, height() / 2 - size, size, size),
                           Palette::instance()[ColorRole::OnSurfaceVariant]);
        }
    };

    bool matches(const Home::Friend &item, const QString &term)
    {
        const auto found = [&](const QString &value) { return value.contains(term, Qt::CaseInsensitive); };
        return term.isEmpty() || found(item.title) || found(item.description) || found(item.host) ||
               std::any_of(item.tags.cbegin(), item.tags.cend(), found);
    }
} // namespace

// 与参考页的 auto-fill 一致，按中栏的实际宽度排版。即使筛选后只剩一张也保留列宽。
class FriendGrid final : public QWidget
{
public:
    FriendGrid(int rem, QWidget *parent) :
        QWidget(parent),
        _rem(rem)
    {}

    void display(const QVector<const Home::Friend *> &items, FriendsPage *page)
    {
        for (auto *card: std::as_const(_cards))
            card->hide();
        _cards.clear();
        for (const auto *item: items)
        {
            auto *&card = _cache[item];
            if (!card)
            {
                card = new FriendCard(*item, _rem, this);
                connect(card, &QAbstractButton::clicked, page, [page, item] { emit page->linkRequested(item->url); });
            }
            _cards.append(card);
            card->show();
        }
        arrange();
    }

protected:
    void resizeEvent(QResizeEvent *) override
    {
        arrange();
    }

private:
    void arrange()
    {
        const int cols = qMax(1, (width() + _rem) / (18 * _rem));
        const int w = (width() + _rem) / cols - _rem;
        int y = 0;
        for (int i = 0; i < _cards.size(); i += cols)
        {
            const int end = qMin(i + cols, int(_cards.size()));
            int height = 0;
            for (int j = i; j < end; ++j)
                height = qMax(height, _cards[j]->heightForWidth(w));
            for (int j = i; j < end; ++j)
                _cards[j]->setGeometry((j - i) * (w + _rem), y, w, height);
            y += height + _rem;
        }
        setFixedHeight(qMax(0, y - _rem));
    }
    const int _rem;
    QHash<const Home::Friend *, FriendCard *> _cache;
    QList<FriendCard *> _cards;
};

FriendsPage::FriendsPage(const Home::Friends &data, QWidget *footer, QWidget *parent) :
    TransitionPage(parent),
    _data(data),
    _footer(footer),
    _card(new ShironeCard(this))
{
    _card->setBorderVisible(false);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(UiMetrics::Gap);
    outer->addWidget(_card);
    outer->addStretch();
    auto *body = new QVBoxLayout(_card);
    body->setContentsMargins(0, 0, 0, 0);
    body->setSizeConstraints(QLayout::SetDefaultConstraint, QLayout::SetFixedSize);
}

void FriendsPage::applyLayout(const ResponsiveLayout::Metrics &metrics)
{
    const bool changed =
        _metrics.rootFontSize() != metrics.rootFontSize() || _metrics.narrowArchive != metrics.narrowArchive;
    _metrics = metrics;
    if (changed && _panel)
    {
        buildPanel();
        updateResults();
    }
}

void FriendsPage::navigate(const QUrl &url)
{
    const QUrlQuery query(url);
    auto read = [&](const QString &key) { return query.queryItemValue(key, QUrl::FullyDecoded); };
    const auto tag = read("tag");
    _target = {read("q"), _data.tags.contains(tag) ? tag : QString(), qMax(1, read("page").toInt())};
    emit contentRequested();
}

QUrl FriendsPage::location() const
{
    QUrl url("/friends/");
    QUrlQuery query;
    auto add = [&](const QString &key, const QString &value) {
        if (!value.isEmpty())
            query.addQueryItem(key, QString::fromLatin1(QUrl::toPercentEncoding(value)));
    };
    add("q", _current.query);
    add("tag", _current.tag);
    if (_current.page > 1)
        add("page", QString::number(_current.page));
    url.setQuery(query);
    return url;
}

void FriendsPage::commitContent()
{
    if (!_panel)
        buildPanel();
    _current = _target;
    updateResults();
}

QList<TransitionPage::Item> FriendsPage::transitionItems() const
{
    QList<Item> items{{_card, 0}};
    if (_footer->parentWidget() == this)
        items.append({_footer, UiMetrics::PageTransition::FooterDelayMs});
    return items;
}

void FriendsPage::buildPanel()
{
    delete _panel;
    _chips.clear();
    _panel = new QWidget(_card);
    _card->layout()->addWidget(_panel);
    const int rem = _metrics.rootFontSize();
    const int x = _metrics.narrowArchive ? rem * 3 / 4 : 2 * rem;
    const int y = _metrics.narrowArchive ? rem : rem * 3 / 2;
    auto *body = new QVBoxLayout(_panel);
    body->setContentsMargins(x, y, x, y);
    body->setSpacing(0);
    body->addWidget(new PageHeading(_panel, rem, SvgIcon::Kind::Friends, _data.title, _data.description));
    body->addSpacing(3 * rem / 2);
    _search = new SearchField(rem, _panel);
    body->addWidget(_search);
    connect(_search, &QLineEdit::textEdited, this, [this](const QString &text) { filter({text, _current.tag}); });

    body->addSpacing(rem * 3 / 4);
    auto *row = new QHBoxLayout;
    row->setSpacing(rem * 3 / 4);
    auto *flow = new CardFlow(_panel, rem / 2, rem / 2);
    flow->setAccessibleName(tr("按标签筛选友链"));
    for (const auto &tag: _data.tags)
    {
        auto *chip = flow->addFilter(tag, rem);
        _chips.append(chip);
        connect(chip, &QAbstractButton::clicked, this,
                [this, tag](bool checked) { filter({_current.query, checked ? tag : QString()}); });
    }
    row->addWidget(flow, 1);
    _count = new QLabel(_panel);
    _count->setFont(UiFont::make(rem * 3 / 4));
    row->addWidget(_count);
    body->addLayout(row);
    body->addSpacing(rem * 5 / 4);
    auto *line = new QWidget(_panel);
    line->setFixedHeight(1);
    body->addWidget(line);
    body->addSpacing(rem * 5 / 4);
    _empty = new EmptyState(_data.items.isEmpty() ? tr("暂无数据") : tr("没有符合条件的友链"), rem, _panel);
    body->addWidget(_empty);
    auto refresh = [this, line] {
        const auto &colors = Palette::instance();
        line->setStyleSheet("background:" + colors[ColorRole::OutlineVariant].name());
        _count->setStyleSheet("color:" + colors[ColorRole::OnSurfaceVariant].name());
        _empty->setStyleSheet(_count->styleSheet());
    };
    connect(&Palette::instance(), &Palette::appColorChange, _panel, refresh);
    refresh();
    _grid = new FriendGrid(rem, _panel);
    body->addWidget(_grid);
    _pagination = new Pagination(_panel);
    _pagination->applyLayout(_metrics);
    body->addWidget(_pagination);
    connect(_pagination, &Pagination::pageRequested, this, [this](int page) {
        filter({_current.query, _current.tag, page});
        emit scrollRequested();
    });
    if (_data.items.isEmpty())
        for (auto *widget: QList<QWidget *>{_search, flow, _count, line})
            widget->hide();
}

void FriendsPage::filter(Filter state)
{
    _current = std::move(state);
    updateResults();
    emit locationChanged();
}

void FriendsPage::updateResults()
{
    if (_search->text() != _current.query)
        _search->setText(_current.query);
    for (auto *button: std::as_const(_chips))
        button->setChecked(button->text() == _current.tag);
    const auto term = _current.query.trimmed();
    QVector<const Home::Friend *> matchesList;
    for (const auto &item: _data.items)
        if ((_current.tag.isEmpty() || item.tags.contains(_current.tag)) && matches(item, term))
            matchesList.append(&item);

    const int count = int(matchesList.size()), size = _data.pageSize;
    _pagination->setPage(_current.page, (count + size - 1) / size);
    _current.page = _pagination->currentPage();
    _target = _current;
    _count->setText(tr("%1 个友链").arg(count));
    _empty->setVisible(!count);
    _grid->display(matchesList.mid((_current.page - 1) * size, size), this);
}
