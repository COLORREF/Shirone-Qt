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
        EmptyState(const QString &text, int rem, QWidget *parent) :
            QLabel(text, parent)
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
            SvgIcon::paint(painter, SvgIcon::Kind::SearchOff,
                           QRect((width() - size) / 2, height() / 2 - size, size, size),
                           Palette::instance()[ColorRole::OnSurfaceVariant]);
        }
    };
} // namespace

CollectionPage::CollectionPage(Section section, const Home::Collection &data, bool empty, QWidget *footer,
                               QWidget *parent) :
    TransitionPage(parent),
    _section(std::move(section)),
    _data(data),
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
        buildPanel();
        updateResults();
    }
}

void CollectionPage::navigate(const QUrl &url)
{
    const QUrlQuery query(url);
    auto read = [&](const QString &key) { return query.queryItemValue(key, QUrl::FullyDecoded); };
    const auto tag = read("tag");
    _target = {read("q"), _data.tags.contains(tag) ? tag : QString(),
               _section.paginated ? qMax(1, read("page").toInt()) : 1};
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
    add("tag", _current.tag);
    if (_section.paginated && _current.page > 1)
        add("page", QString::number(_current.page));
    url.setQuery(query);
    return url;
}

void CollectionPage::commitContent()
{
    if (!_panel)
        buildPanel();
    _current = _target;
    updateResults();
}

QList<TransitionPage::Item> CollectionPage::transitionItems() const
{
    QList<Item> items{{_card, 0}};
    if (_footer->parentWidget() == this)
        items.append({_footer, UiMetrics::PageTransition::FooterDelayMs});
    return items;
}

void CollectionPage::buildPanel()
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
    body->addWidget(new PageHeading(_panel, rem, _section.icon, _data.title, _data.description));
    body->addSpacing(3 * rem / 2);
    _search = new SearchField(rem, _panel);
    _search->setObjectName(_section.key + "Search");
    _search->setAccessibleName(tr("搜索%1").arg(_data.title));
    body->addWidget(_search);
    connect(_search, &QLineEdit::textEdited, this, [this](const QString &text) { filter({text, _current.tag}); });

    body->addSpacing(rem * 3 / 4);
    auto *row = new QHBoxLayout;
    row->setSpacing(rem * 3 / 4);
    auto *flow = new CardFlow(_panel, rem / 2, rem / 2);
    flow->setAccessibleName(tr("按标签筛选%1").arg(_data.title));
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
    _empty = new EmptyState(_noData ? tr("暂无数据") : tr("没有符合条件的%1").arg(_data.title), rem, _panel);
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
    if (_search->text() != _current.query)
        _search->setText(_current.query);
    for (auto *button: std::as_const(_chips))
        button->setChecked(button->text() == _current.tag);
    const int count = showResults();
    _target = _current;
    _count->setText(_section.countLabel.arg(count));
    _empty->setVisible(!count);
}
