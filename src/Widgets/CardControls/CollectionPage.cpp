#include "CollectionPage.h"
#include "CollectionSearch.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/CardControls/CardFlow.h"
#include "Widgets/CardControls/PageHeading.h"
#include "Widgets/ShironeCard/ShironeCard.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QLabel>
#include <QPainter>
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

    void clearLayout(QLayout *layout, QWidget *keep = nullptr)
    {
        while (auto *item = layout->takeAt(0))
        {
            if (auto *nested = item->layout())
                clearLayout(nested, keep);
            else if (auto *widget = item->widget(); widget != keep)
                delete widget;
            delete item;
        }
    }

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
        // 隐藏列表在下次提交导航时按最新断点重排。
        if (isHidden())
        {
            _rebuildList = true;
            return;
        }
        const auto pending = _target;
        buildPanel();
        updateResults();
        _target = pending;
    }
}

void CollectionPage::navigate(const QUrl &url)
{
    _target = _section.route.read(url, _collection.tags);
    emit contentRequested();
}

QUrl CollectionPage::location() const
{
    return _section.route.location(_current);
}

void CollectionPage::commitContent()
{
    const bool rebuild = !_panel || _rebuildList || _current.detail != _target.detail;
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
    _rebuildList = false;
    _chips.clear();
    const bool reuse = _search && _current.detail.isEmpty();
    if (reuse)
    {
        // 搜索框和列表各自保留父控件，不打断输入和媒体预览。
        setPanelMargins(_panel->layout(), _metrics);
        clearLayout(_controls, _search);
    }
    else
    {
        delete _panel;
        _search = nullptr;
        _count = _empty = nullptr;
        _controls = _results = nullptr;
        _panel = new QWidget(_card);
        _card->layout()->addWidget(_panel);
        auto *body = new QVBoxLayout(_panel);
        setPanelMargins(body, _metrics);
        body->setSpacing(0);
        if (!_current.detail.isEmpty())
            return buildDetail(body);
        _controls = new QVBoxLayout;
        _results = new QVBoxLayout;
        body->addLayout(_controls);
        body->addLayout(_results);
    }
    buildControls(_controls);
    if (!reuse || !refreshListLayout())
    {
        clearLayout(_results);
        buildList(_results);
    }
}

void CollectionPage::buildControls(QVBoxLayout *body)
{
    const int rem = _metrics.rootFontSize();
    body->addWidget(new PageHeading(_panel, rem, _section.icon, _collection.title, _collection.description));
    body->addSpacing(3 * rem / 2);
    if (!_search)
    {
        _search = new CollectionSearch(_panel);
        _search->setObjectName(QString::fromLatin1(_section.route.key) + "Search");
        _search->setAccessibleName(tr("搜索%1").arg(_collection.title));
        connect(_search, &QLineEdit::textEdited, this,
                [this](const QString &text) { filter({text, _current.selection}); });
    }
    _search->applyScale(rem);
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

    body->addSpacing(rem * 3 / 4);
    auto *row = new QHBoxLayout;
    row->setSpacing(rem * 3 / 4);
    auto *flow = new CardFlow(_panel, rem / 2, rem / 2);
    buildFilters(flow);
    row->addWidget(flow, 1);
    _count = new QLabel(_panel);
    _count->setObjectName(QString::fromLatin1(_section.route.key) + "Count");
    _count->setFont(UiFont::make(rem * 3 / 4));
    row->addWidget(_count);
    if (!_section.route.usesTags() && _metrics.singleImageColumn && !_chips.isEmpty())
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
    _empty->setObjectName(QString::fromLatin1(_section.route.key) + "Empty");
    body->addWidget(_empty);
    auto refresh = [this, line] {
        const auto &colors = Palette::instance();
        line->setStyleSheet("background:" + colors[ColorRole::OutlineVariant].name());
        _count->setStyleSheet("color:" + colors[ColorRole::OnSurfaceVariant].name());
        _empty->setStyleSheet(_count->styleSheet());
    };
    connect(&Palette::instance(), &Palette::appColorChange, line, refresh);
    refresh();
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
        button->setChecked(key == _current.selection);
    const int count = showResults();
    _target = _current;
    _count->setText(_section.countLabel.arg(count));
    _empty->setVisible(!count);
}
