#include "CollectionPage.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/CardControls/CardFlow.h"
#include "Widgets/CardControls/PageHeading.h"
#include "Widgets/ShironeCard/ShironeCard.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <utility>

namespace
{
    void setPanelMargins(QLayout *body, const ResponsiveLayout::Metrics &metrics)
    {
        const int rem = metrics.rootFontSize();
        const int x = metrics.narrowArchive ? rem * 3 / 4 : 2 * rem;
        const int y = metrics.narrowArchive ? rem : rem * 3 / 2;
        body->setContentsMargins(x, y, x, y);
    }

    class SearchField final : public QLineEdit
    {
    public:
        SearchField(int rem, QWidget *parent) :
            QLineEdit(parent),
            _rem(rem)
        {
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
        EmptyState(const QString &text, int rem, SvgIcon::Kind icon, QWidget *parent) :
            QLabel(text, parent),
            _icon(icon)
        {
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
            SvgIcon::paint(painter, _icon, QRect((width() - size) / 2, height() / 2 - size, size, size),
                           Palette::instance()[ColorRole::OnSurfaceVariant]);
        }

    private:
        SvgIcon::Kind _icon;
    };
} // namespace

CollectionPage::CollectionPage(Section section, const Home::Collection &data, bool empty, QWidget *footer,
                               QWidget *parent) :
    TransitionPage(parent),
    _collection(data),
    _section(std::move(section)),
    _noData(empty),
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

void CollectionPage::applyLayout(const ResponsiveLayout::Metrics &metrics)
{
    const bool changed = _metrics.rootFontSize() != metrics.rootFontSize() ||
                         _metrics.narrowArchive != metrics.narrowArchive ||
                         _metrics.singleImageColumn != metrics.singleImageColumn;
    _metrics = metrics;
    if (changed && _panel)
    {
        if (!_current.detail.isEmpty())
            return setPanelMargins(_panel->layout(), metrics);
        const auto pending = _target;
        buildPanel();
        updateResults();
        _target = pending;
    }
}

void CollectionPage::navigate(const QUrl &url)
{
    const QUrlQuery query(url);
    auto read = [&](const QString &key) { return query.queryItemValue(key, QUrl::FullyDecoded); };
    auto tag = read(_section.filterKey);
    if (_section.filterKey == "tag" && !_collection.tags.contains(tag))
        tag.clear();
    _target = {read("q"), tag, _section.paginated ? qMax(1, read("page").toInt()) : 1};
    if (!_section.detailKey.isEmpty())
        _target.detail = read(_section.detailKey);
    emit contentRequested();
}

QUrl CollectionPage::location() const
{
    QUrl url("/" + _section.key + "/");
    QUrlQuery query;
    auto add = [&](const QString &key, const QString &value) {
        if (!value.isEmpty())
            query.addQueryItem(key, QString::fromLatin1(QUrl::toPercentEncoding(value)));
    };
    add("q", _current.query);
    add(_section.filterKey, _current.tag);
    add(_section.detailKey, _current.detail);
    if (_section.paginated && _current.page > 1)
        add("page", QString::number(_current.page));
    url.setQuery(query);
    return url;
}

void CollectionPage::commitContent()
{
    const bool rebuild = !_panel || _current.detail != _target.detail;
    _current = _target;
    if (rebuild)
        buildPanel();
    updateResults();
}

QList<TransitionPage::Item> CollectionPage::transitionItems() const
{
    // 详情可能包含很长的照片墙，避免转场按全部照片的总高度创建离屏贴图。
    QList<Item> items;
    if (_current.detail.isEmpty())
        items.append({_card, 0});
    if (_footer->parentWidget() == this)
        items.append({_footer, UiMetrics::PageTransition::FooterDelayMs});
    return items;
}

void CollectionPage::addFilter(CardFlow *flow, const QString &key, const QString &label, UiMetrics::IconKind icon)
{
    auto *chip = flow->addFilter(label, _metrics.rootFontSize(), icon);
    _chips.insert(key, chip);
    connect(chip, &QAbstractButton::clicked, this,
            [this, key](bool checked) { filter({_current.query, checked ? key : QString()}); });
}

void CollectionPage::buildFilters(CardFlow *flow)
{
    flow->setAccessibleName(tr("按标签筛选%1").arg(_collection.title));
    for (const auto &tag: _collection.tags)
        addFilter(flow, tag, tag);
}

void CollectionPage::buildPanel()
{
    delete _panel;
    _chips.clear();
    _panel = new QWidget(_card);
    _card->layout()->addWidget(_panel);
    const int rem = _metrics.rootFontSize();
    auto *body = new QVBoxLayout(_panel);
    setPanelMargins(body, _metrics);
    body->setSpacing(0);
    // 详情和列表共用同一张页面卡片，返回时从地址恢复搜索和筛选。
    if (!_current.detail.isEmpty())
        return buildDetail(body);
    body->addWidget(new PageHeading(_panel, rem, _section.icon, _collection.title, _collection.description));
    body->addSpacing(3 * rem / 2);
    _search = new SearchField(rem, _panel);
    _search->setObjectName(_section.key + "Search");
    _search->setAccessibleName(tr("搜索%1").arg(_collection.title));
    if (auto *extra = _noData ? nullptr : tools(_panel))
    {
        auto *top = new QHBoxLayout;
        top->setSpacing(rem * 3 / 4);
        top->addWidget(_search, 1);
        top->addWidget(extra);
        top->addStretch(0);
        body->addLayout(top);
    }
    else
        body->addWidget(_search);
    connect(_search, &QLineEdit::textEdited, this, [this](const QString &text) { filter({text, _current.tag}); });

    body->addSpacing(rem * 3 / 4);
    auto *row = new QHBoxLayout;
    row->setSpacing(rem * 3 / 4);
    auto *flow = new CardFlow(_panel, rem / 2, rem / 2);
    buildFilters(flow);
    row->addWidget(flow, 1);
    _count = new QLabel(_panel);
    _count->setObjectName(_section.key + "Count");
    _count->setFont(UiFont::make(rem * 3 / 4));
    row->addWidget(_count);
    if (_section.filterKey != "tag" && _metrics.singleImageColumn && !_chips.isEmpty())
    {
        row->setDirection(QBoxLayout::TopToBottom);
        _count->setAlignment(Qt::AlignRight);
    }
    body->addLayout(row);
    body->addSpacing(rem * 5 / 4);
    auto *line = new QWidget(_panel);
    line->setFixedHeight(1);
    body->addWidget(line);
    body->addSpacing(rem * 5 / 4);
    const auto noResults =
        _section.noResultsLabel.isEmpty() ? tr("没有符合条件的%1").arg(_collection.title) : _section.noResultsLabel;
    _empty = new EmptyState(_noData ? _section.emptyLabel : noResults, rem,
                            _noData ? _section.emptyIcon : SvgIcon::Kind::SearchOff, _panel);
    _empty->setObjectName(_section.key + "Empty");
    body->addWidget(_empty);
    auto refresh = [this, line] {
        const auto &colors = Palette::instance();
        line->setStyleSheet("background:" + colors[ColorRole::OutlineVariant].name());
        _count->setStyleSheet("color:" + colors[ColorRole::OnSurfaceVariant].name());
        _empty->setStyleSheet(_count->styleSheet());
    };
    connect(&Palette::instance(), &Palette::appColorChange, _panel, refresh);
    refresh();
    buildList(body);
    if (_noData)
        for (auto *widget: QList<QWidget *>{_search, flow, _count, line})
            widget->hide();
}

void CollectionPage::filter(Filter state)
{
    _current = std::move(state);
    updateResults();
    emit locationChanged();
}

void CollectionPage::updateResults()
{
    if (!_current.detail.isEmpty())
        return;
    if (_search->text() != _current.query)
        _search->setText(_current.query);
    for (const auto &[key, button]: std::as_const(_chips).asKeyValueRange())
        button->setChecked(key == _current.tag);
    const int count = showResults();
    _target = _current;
    _count->setText(_section.countLabel.arg(count));
    _empty->setVisible(!count);
}
