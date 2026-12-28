#include "ArchivePage.h"
#include "Core/SizeManager/Interaction.h"
#include "ArchiveControls.h"
#include "Widgets/UiMotion.h"
#include "Widgets/CardControls/CardFlow.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/ShironeCard/ShironeCard.h"
#include <QButtonGroup>
#include <QGridLayout>
#include <QLabel>
#include <QPainter>
#include <QResizeEvent>
#include <QVBoxLayout>
#include <algorithm>
#include <utility>

namespace M = UiMetrics::Archive;
namespace Controls = ArchiveControls;
using Icon = SvgIcon::Kind;

namespace
{
    class Heading final : public QWidget
    {
    public:
        Heading(QWidget *parent, Controls::Scale scale, Icon icon, const QString &title, const QString &summary) :
            QWidget(parent),
            s(scale),
            _icon(icon),
            _title(title),
            _summary(summary)
        {
            setAccessibleName(title + " " + summary);
            setFixedHeight(s.px(M::PageTitleHeight) +
                           (summary.isEmpty() ? 0 : s.px(M::SubtitleGap + M::SubtitleHeight)));
        }
        void paintEvent(QPaintEvent *) override
        {
            const auto &colors = Palette::instance();
            QPainter p(this);
            const int icon = s.px(M::PageIcon), line = s.px(M::PageTitleHeight), x = icon + s.px(M::RowGap);
            SvgIcon::paint(p, _icon, QRect(0, (line - icon) / 2, icon, icon), colors[ColorRole::Primary]);
            p.setPen(colors[ColorRole::OnSurface]);
            p.setFont(UiFont::make(s.px(M::PageTitle), QFont::Bold));
            p.drawText(QRect(x, 0, width() - x, line), Qt::AlignVCenter, _title);
            p.setPen(colors[ColorRole::OnSurfaceVariant]);
            p.setFont(UiFont::make(s.px(M::Body)));
            p.drawText(rect().adjusted(0, line + s.px(M::SubtitleGap), 0, 0), Qt::AlignVCenter, _summary);
        }

    private:
        Controls::Scale s;
        Icon _icon;
        QString _title, _summary;
    };

    // 只裁剪正文容器，折叠动画期间不重新测量每篇文章。宽度变化时按展开比例恢复。
    class GroupCard final : public QWidget
    {
    public:
        GroupCard(QWidget *parent, Controls::Scale scale, const QString &title, int count, bool open) :
            QWidget(parent),
            s(scale),
            _header(Controls::header(this, s, title, count, open)),
            _progress(open ? 1 : 0)
        {
            _body.setEnabled(open);
            connect(&_motion, &UiMotion::valueChanged, this, [this](const QVariant &value) {
                _progress = value.toReal();
                reveal();
            });
        }

        QAbstractButton *header() const
        {
            return _header;
        }
        bool populated() const
        {
            return !_rows.isEmpty();
        }
        void append(QAbstractButton *row)
        {
            row->setParent(&_body);
            _rows.append(row);
            row->show();
        }
        void setOpen(bool open)
        {
            _body.setEnabled(open);
            arrange();
            _motion.play(_progress, open ? 1. : 0.);
        }
        void arrange()
        {
            const int w = width() - 2 * M::Outline, pad = s.px(M::Inset);
            _header->setGeometry(M::Outline, M::Outline, w, _header->heightForWidth(w));
            _fullHeight = 0;
            const int rowWidth = w - 2 * pad;
            for (auto *row: _rows)
            {
                _fullHeight += M::Outline;
                row->setGeometry(pad, _fullHeight, rowWidth, row->heightForWidth(rowWidth));
                _fullHeight += row->height();
            }
            reveal();
        }

    protected:
        void resizeEvent(QResizeEvent *event) override
        {
            if (event->size().width() != event->oldSize().width())
                arrange();
        }
        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            const auto line = Palette::instance()[ColorRole::OutlineVariant];
            p.setPen(QPen(line, M::Outline));
            const auto inset = M::Outline / 2.;
            const int r = s.px(M::Radius);
            p.drawRoundedRect(QRectF(rect()).adjusted(inset, inset, -inset, -inset), r, r);
            const int x = M::Outline + s.px(M::GroupInset);
            for (auto *row: _rows)
            {
                const int y = _body.y() + row->y() - M::Outline;
                if (y >= height() - M::Outline)
                    break;
                p.fillRect(x, y, width() - 2 * x, M::Outline, line);
            }
        }

    private:
        void reveal()
        {
            const int top = M::Outline + _header->height();
            const int shown = qRound(_progress * _fullHeight);
            _body.setGeometry(M::Outline, top, width() - 2 * M::Outline, shown);
            setFixedHeight(top + shown + M::Outline);
        }
        Controls::Scale s;
        QAbstractButton *_header;
        QWidget _body{this};
        QList<QAbstractButton *> _rows;
        int _fullHeight = 0;
        qreal _progress;
        UiMotion _motion{this, M::CollapseMs, UiMetrics::Motion::Emphasized};
    };

    class FilterLabel final : public QWidget
    {
    public:
        FilterLabel(QWidget *parent, Controls::Scale scale, const QString &name) :
            QWidget(parent),
            s(scale)
        {
            setAccessibleName(name);
            setToolTip(name);
        }
        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            const auto &colors = Palette::instance();
            SvgIcon::paint(p, Icon::Chevron, QRect(0, (height() - s.rem) / 2, s.rem, s.rem),
                           colors[ColorRole::OnSurfaceVariant]);
            p.setFont(UiFont::make(s.px(M::Title), QFont::Medium));
            p.setPen(colors[ColorRole::Primary]);
            const auto area = rect().adjusted(s.rem + s.px(M::Inset), 0, 0, 0);
            p.drawText(area, Qt::AlignVCenter,
                       p.fontMetrics().elidedText(accessibleName(), Qt::ElideRight, area.width()));
        }

    private:
        Controls::Scale s;
    };

    QLabel *caption(QWidget *parent, const QString &title, int size, QFont::Weight weight, ColorRole role)
    {
        auto *label = new QLabel(title, parent);
        label->setFont(UiFont::make(size, weight));
        label->setTextFormat(Qt::PlainText);
        auto refresh = [label, role] {
            QPalette palette = label->palette();
            palette.setColor(QPalette::WindowText, Palette::instance()[role]);
            label->setPalette(palette);
        };
        refresh();
        QObject::connect(&Palette::instance(), &Palette::appColorChange, label, refresh);
        return label;
    }
} // namespace

ArchivePage::ArchivePage(const Home::HomeData &data, QWidget *footer, QWidget *parent) :
    TransitionPage(parent),
    _archive(data.archive),
    _categories(data.categories),
    _series(data.series),
    _tags(data.tags),
    _card(new ShironeCard(this)),
    _footer(footer),
    _body(new QVBoxLayout(_card))
{
    _card->setBorderVisible(false);
    for (const auto &post: data.posts)
        _posts.insert(post.id, post);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(UiMetrics::Gap);
    outer->addWidget(_card);
    outer->addStretch();
    _body->setSpacing(0);
    _body->setSizeConstraints(QLayout::SetDefaultConstraint, QLayout::SetFixedSize);
}

void ArchivePage::applyLayout(const ResponsiveLayout::Metrics &metrics)
{
    if (_rem == metrics.rootFontSize() && _narrow == metrics.narrowArchive && _stacked == metrics.stackedArchiveRows)
        return;
    _rem = metrics.rootFontSize();
    _narrow = metrics.narrowArchive;
    _stacked = metrics.stackedArchiveRows;
    if (_body->count())
        rebuild();
}

void ArchivePage::navigate(View view, const QString &id)
{
    _target = {view, id};
    emit contentRequested();
}

void ArchivePage::commitContent()
{
    if (_current != _target)
        _grouping = Grouping::Year;
    _current = _target;
    rebuild();
}

QList<TransitionPage::Item> ArchivePage::transitionItems() const
{
    QList<Item> items{{_card, 0}};
    if (_footer->parentWidget() == this)
        items.append({_footer, UiMetrics::PageTransition::FooterDelayMs});
    return items;
}

void ArchivePage::clearBodyAfter(QWidget *anchor)
{
    const int first = anchor ? _body->indexOf(anchor) + 1 : 0;
    while (auto *item = _body->takeAt(first))
    {
        if (auto *widget = item->widget())
        {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }
}

void ArchivePage::rebuild()
{
    clearBodyAfter(nullptr);
    const Controls::Scale s{_rem, _stacked};
    const int narrowX = isIndex() ? M::RowGap : M::NarrowPadding;
    const int x = s.px(_narrow ? narrowX : M::PanelX);
    const int y = s.px(_narrow ? M::NarrowPadding : M::PanelY);
    _body->setContentsMargins(x, y, x, y);
    if (isIndex())
        buildIndex();
    else
        buildTimeline();
}

void ArchivePage::buildSwitch()
{
    auto *bar = new QWidget(_card);
    bar->setAccessibleName(tr("归档分组"));
    auto *buttons = new QButtonGroup(bar);
    auto *row = new QHBoxLayout(bar);
    constexpr int gap = M::SwitchGap;
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(gap);
    const Controls::Scale s{_rem, _stacked};
    bar->setFixedHeight(Interaction::target(s.px(M::SwitchHeight)));
    int index = 0;
    for (const auto &name: {tr("按年份"), tr("按分类"), tr("按标签")})
    {
        auto *button = Controls::segment(bar, s, name);
        buttons->addButton(button, index);
        button->setChecked(index++ == int(_grouping));
        row->addWidget(button, 1);
    }
    connect(buttons, &QButtonGroup::idClicked, bar, [this, bar](int id) {
        if (id == int(_grouping))
            return;
        _grouping = Grouping(id);
        // 保留当前焦点按钮，避免滚动区在焦点转移时自动定位到其他控件。
        clearBodyAfter(bar);
        buildGroups({});
    });
    connect(&Palette::instance(), &Palette::appColorChange, bar, QOverload<>::of(&QWidget::update));
    _body->addWidget(bar);
}

void ArchivePage::addHeading(Icon icon, const QString &title, const QString &summary)
{
    const Controls::Scale s{_rem, _stacked};
    _body->addWidget(new Heading(_card, s, icon, title, summary));
    _body->addSpacing(s.px(summary.isEmpty() ? M::TextGap : M::HeaderGap));
}

void ArchivePage::addFilter(View index, const QString &label, const QString &value, int count)
{
    const Controls::Scale s{_rem, _stacked};
    auto *filter = new QWidget(_card);
    auto *row = new QHBoxLayout(filter);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    auto *crumb = Controls::breadcrumb(filter, s, label);
    connect(crumb, &QAbstractButton::clicked, this, [this, index] { emit navigationRequested(index, {}); });
    row->addWidget(crumb);
    row->addWidget(new FilterLabel(filter, s, value), 1);
    row->addSpacing(s.px(M::Inset));
    row->addWidget(
        caption(filter, tr("%1 篇文章").arg(count), s.px(M::Body), QFont::Normal, ColorRole::OnSurfaceVariant));
    _body->addWidget(filter);
}

void ArchivePage::buildTimeline()
{
    if (_current.view == View::All)
    {
        addHeading(Icon::Archive, tr("归档"), tr("%1 篇文章").arg(_posts.size()));
        buildSwitch();
        buildGroups({});
        return;
    }
    const bool series = _current.view == View::Series;
    const bool tag = _current.view == View::Tag;
    const auto &entries = series ? _series : tag ? _tags : _categories;
    QString name;
    for (const auto &entry: entries)
        if (entry.id == _current.id)
            name = entry.name;
    QSet<QString> allowed;
    if (series)
    {
        for (const auto &post: std::as_const(_posts))
            if (post.seriesId == _current.id)
                allowed.insert(post.id);
    }
    else
    {
        const auto &groups = tag ? _archive.tags : _archive.categories;
        for (const auto &group: groups)
            if (group.name == name)
                allowed = QSet<QString>(group.posts.begin(), group.posts.end());
    }
    addHeading(Icon::Archive, tr("归档"), {});
    addFilter(series ? View::SeriesIndex
              : tag  ? View::Tags
                     : View::Categories,
              series ? tr("系列")
              : tag  ? tr("标签")
                     : tr("分类"),
              tag ? "#" + name : name, allowed.size());
    buildGroups(allowed);
}

void ArchivePage::buildGroups(const QSet<QString> &allowed)
{
    const Controls::Scale s{_rem, _stacked};
    _body->addSpacing(s.px(_current.view == View::All ? M::SectionGap : M::Inset));
    const auto &groups = _grouping == Grouping::Year       ? _archive.years
                         : _grouping == Grouping::Category ? _archive.categories
                                                           : _archive.tags;
    bool first = true;
    for (auto group: groups)
    {
        if (_current.view != View::All)
            group.posts.removeIf([&](const QString &id) { return !allowed.contains(id); });
        if (group.posts.isEmpty())
            continue;
        addGroup(group, first);
        first = false;
    }
    if (first)
        showEmpty();
}

void ArchivePage::showEmpty()
{
    auto *empty = caption(_card, tr("暂无数据"), _rem, QFont::Normal, ColorRole::OnSurfaceVariant);
    empty->setAlignment(Qt::AlignCenter);
    empty->setMinimumHeight(qRound(M::EmptyRem * _rem));
    _body->addWidget(empty);
}

void ArchivePage::addGroup(const Home::ArchiveGroup &group, bool first)
{
    const Controls::Scale s{_rem, _stacked};
    if (!first)
        _body->addSpacing(s.px(M::SectionGap));
    const QString key =
        QStringLiteral("%1/%2/%3/%4").arg(int(_current.view)).arg(int(_grouping)).arg(_current.id, group.name);
    const bool open = !_collapsed.value(key, !first);
    const auto title = _grouping == Grouping::Tag ? "#" + group.name : group.name;
    auto *card = new GroupCard(_card, s, title, group.posts.size(), open);
    _body->addWidget(card);
    // 关闭的组延迟到首次展开时再创建文章行。
    const auto populate = [this, card, s, group, by = _grouping] {
        if (card->populated())
            return;
        for (const auto &id: group.posts)
        {
            const auto it = _posts.constFind(id);
            if (it == _posts.cend())
                continue;
            auto *row = Controls::post(card, s, it.value(), by, group.name);
            connect(row, &QAbstractButton::clicked, this, [this, id] { emit postRequested(id); });
            card->append(row);
        }
    };
    if (open)
        populate();
    card->arrange();
    connect(card->header(), &QAbstractButton::toggled, card, [this, card, key, populate](bool expanded) {
        _collapsed[key] = !expanded;
        if (expanded)
            populate();
        card->setOpen(expanded);
    });
}

void ArchivePage::buildIndex()
{
    const bool tags = _current.view == View::Tags;
    const bool series = _current.view == View::SeriesIndex;
    const auto &entries = tags ? _tags : series ? _series : _categories;
    const Controls::Scale s{_rem, _stacked};
    const QString title = tags ? tr("标签") : series ? tr("系列") : tr("分类");
    const auto icon = tags ? Icon::Tag : series ? Icon::Stories : Icon::Folder;
    const auto count = std::count_if(_posts.cbegin(), _posts.cend(), [series, tags](const Home::PostSummary &post) {
        if (series)
            return !post.seriesId.isEmpty();
        return !tags || !post.tags.isEmpty();
    });
    const auto summary = tr("%1 个%2 · %3 篇文章").arg(entries.size()).arg(title).arg(count);
    addHeading(icon, title, summary);
    if (entries.isEmpty())
        return showEmpty();
    if (tags)
    {
        auto *cloud = new TagCloud(entries, TagCloud::Style::Index, _rem, _card);
        connect(cloud, &TagCloud::tagRequested, this,
                [this](const QString &id) { emit navigationRequested(View::Tag, id); });
        _body->addWidget(cloud);
        return;
    }
    auto *directory = new QWidget(_card);
    auto *grid = new QGridLayout(directory);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(s.px(M::SectionGap));
    grid->setVerticalSpacing(s.px(M::Inset));
    const int columns = _narrow ? 1 : 2;
    int i = 0;
    for (const auto &entry: entries)
    {
        auto *button = Controls::indexEntry(directory, s, entry, icon);
        connect(button, &QAbstractButton::clicked, this, [this, id = entry.id, series] {
            emit navigationRequested(series ? View::Series : View::Category, id);
        });
        grid->addWidget(button, i / columns, i % columns);
        ++i;
    }
    for (int c = 0; c < columns; ++c)
        grid->setColumnStretch(c, 1);
    _body->addWidget(directory);
}
