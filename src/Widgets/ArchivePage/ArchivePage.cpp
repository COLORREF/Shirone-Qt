#include "ArchivePage.h"
#include "ArchiveControls.h"
#include "Widgets/UiMotion.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/ShironeCard/ShironeCard.h"
#include <QButtonGroup>
#include <QGridLayout>
#include <QLabel>
#include <QPainter>
#include <QVBoxLayout>
#include <utility>

namespace M = UiMetrics::Archive;
namespace Controls = ArchiveControls;

namespace
{
    constexpr int IndexTitleSize = 28;
    class IndexHeading final : public QWidget
    {
    public:
        IndexHeading(QWidget *parent, const QString &title, bool tags, Controls::Scale scale) :
            QWidget(parent),
            _tags(tags),
            _scale(scale)
        {
            setAccessibleName(title);
            setFixedHeight(scale.rem * 2 + scale.px(M::Dot));
            connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
        }
        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            const int size = _scale.rem * 2;
            SvgIcon::paint(p, _tags ? SvgIcon::Kind::Tag : SvgIcon::Kind::Folder, QRect(0, 0, size, size),
                           Palette::instance()[ColorRole::Primary]);
            p.setPen(Palette::instance()[ColorRole::OnSurface]);
            p.setFont(UiFont::make(_scale.px(IndexTitleSize), QFont::Bold));
            p.drawText(rect().adjusted(size + _scale.px(M::RowGap), 0, 0, size - height()),
                       Qt::AlignLeft | Qt::AlignVCenter, accessibleName());
        }

    private:
        bool _tags;
        Controls::Scale _scale;
    };

    class TagCloud final : public QWidget
    {
    public:
        using QWidget::QWidget;
        void add(QAbstractButton *button, int width)
        {
            _chips.append({button, width});
        }

    protected:
        void resizeEvent(QResizeEvent *) override
        {
            int x = 0, y = 0, bottom = 0;
            for (const auto &[chip, preferred]: std::as_const(_chips))
            {
                const int w = qMin(width(), preferred);
                if (x && x + w > width())
                {
                    y = bottom + M::Inset;
                    x = 0;
                }
                chip->setGeometry(x, y, w, chip->height());
                x += w + M::RowGap;
                bottom = y + chip->height();
            }
            if (bottom != height())
                setFixedHeight(bottom);
        }

    private:
        QList<QPair<QAbstractButton *, int>> _chips;
    };

    // 文章按完整高度排版。折叠时仅收窄父控件的裁剪区域，不参与行高分配。
    class GroupViewport final : public QWidget
    {
    public:
        explicit GroupViewport(QWidget *parent) :
            QWidget(parent),
            _list(new QVBoxLayout(&_content))
        {
            _list->setContentsMargins(0, 0, 0, 0);
            _list->setSpacing(0);
            _list->setSizeConstraints(QLayout::SetDefaultConstraint, QLayout::SetFixedSize);
        }

        void append(QAbstractButton *row)
        {
            _list->addWidget(row);
            row->show();
        }
        int expandedHeight() const
        {
            return _list->sizeHint().height();
        }

    protected:
        void resizeEvent(QResizeEvent *) override
        {
            _content.resize(width(), _content.height());
        }

    private:
        QWidget _content{this};
        QVBoxLayout *_list;
    };

    class SwitchBar final : public QWidget
    {
    public:
        using QWidget::QWidget;
        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            p.setBrush(Palette::instance()[ColorRole::SurfaceContainer]);
            p.drawRoundedRect(rect(), M::Radius, M::Radius);
        }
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
    _tags(data.tags),
    _card(new ShironeCard(this)),
    _footer(footer),
    _body(new QVBoxLayout(_card))
{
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
    if (_rem == metrics.rootFontSize() && _narrow == metrics.narrowArchive)
        return;
    _rem = metrics.rootFontSize();
    _narrow = metrics.narrowArchive;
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
    const Controls::Scale s{_rem, _narrow};
    const int narrowX = isIndex() ? M::RowGap : M::NarrowPadding;
    const int x = s.px(_narrow ? narrowX : M::PanelX);
    const int y = s.px(_narrow ? M::NarrowPadding : M::PanelY);
    _body->setContentsMargins(x, y, x, y);
    if (isIndex())
        buildIndex(_current.view == View::Tags);
    else
        buildTimeline();
}

void ArchivePage::buildSwitch()
{
    auto *bar = new SwitchBar(_card);
    bar->setAccessibleName(tr("归档分组"));
    auto *buttons = new QButtonGroup(bar);
    auto *row = new QHBoxLayout(bar);
    constexpr int gap = M::SwitchGap;
    row->setContentsMargins(gap, gap, gap, gap);
    row->setSpacing(gap);
    const Controls::Scale s{_rem, _narrow};
    bar->setFixedHeight(qRound(M::SwitchRem * _rem) + 2 * gap);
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

void ArchivePage::buildTimeline()
{
    const Controls::Scale s{_rem, _narrow};
    const bool filtered = _current.view != View::All;
    QSet<QString> allowed;
    if (filtered)
    {
        const bool tag = _current.view == View::Tag;
        const auto &entries = tag ? _tags : _categories;
        const auto &groups = tag ? _archive.tags : _archive.categories;
        QString name;
        for (const auto &entry: entries)
            if (entry.id == _current.id)
                name = entry.name;
        for (const auto &group: groups)
            if (group.name == name)
                allowed = QSet<QString>(group.posts.begin(), group.posts.end());
        auto *crumb = Controls::breadcrumb(_card, s, tag ? "#" + name : name, tag);
        connect(crumb, &QAbstractButton::clicked, this,
                [this, tag] { emit navigationRequested(tag ? View::Tags : View::Categories, {}); });
        _body->addWidget(crumb);
    }
    else
        buildSwitch();
    buildGroups(allowed);
}

void ArchivePage::buildGroups(const QSet<QString> &allowed)
{
    _body->addSpacing(M::SectionGap);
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
        if (_grouping == Grouping::Tag)
            group.name.prepend('#');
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
    const Controls::Scale s{_rem, _narrow};
    if (!first)
        _body->addSpacing(s.px(_narrow ? M::SectionGap : M::GroupGap));
    const QString key = QStringLiteral("%1/%2/%3").arg(int(_grouping)).arg(_current.id, group.name);
    const bool open = !_collapsed.value(key, !first);
    auto *header = Controls::header(_card, s, group.name, group.posts.size(), open);
    _body->addWidget(header);
    auto *rows = new GroupViewport(_card);
    _body->addWidget(rows);
    // 折叠组按需创建文章行，切换标签分组时不展开所有重复引用。
    auto populate = [this, rows, s, ids = group.posts] {
        if (rows->expandedHeight())
            return;
        for (const auto &id: ids)
        {
            const auto it = _posts.constFind(id);
            if (it == _posts.cend())
                continue;
            auto *row = Controls::post(rows, s, it.value());
            connect(row, &QAbstractButton::clicked, this, [this, id] { emit postRequested(id); });
            rows->append(row);
        }
    };
    if (open)
        populate();
    rows->setFixedHeight(open ? rows->expandedHeight() : 0);
    rows->setEnabled(open);
    auto *motion = new UiMotion(rows, M::CollapseMs, UiMetrics::Motion::Emphasized);
    connect(motion, &QVariantAnimation::valueChanged, rows, [this, rows](const QVariant &v) {
        rows->setFixedHeight(v.toInt());
        _body->activate();
        layout()->activate();
    });
    connect(header, &QAbstractButton::toggled, rows, [this, key, populate, rows, motion](bool expanded) {
        _collapsed[key] = !expanded;
        rows->setEnabled(expanded);
        populate();
        motion->play(rows->height(), expanded ? rows->expandedHeight() : 0);
    });
}

void ArchivePage::buildIndex(bool tags)
{
    const auto &entries = tags ? _tags : _categories;
    const Controls::Scale s{_rem, _narrow};
    const QString title = tags ? tr("标签") : tr("分类");
    _body->addWidget(new IndexHeading(_card, title, tags, s));
    const auto summary = tr("%1 个%2 · %3 篇文章").arg(entries.size()).arg(title).arg(_posts.size());
    _body->addWidget(caption(_card, summary, s.px(M::Body), QFont::Normal, ColorRole::OnSurfaceVariant));
    _body->addSpacing(s.px(M::GroupGap));
    if (entries.isEmpty())
    {
        showEmpty();
        return;
    }
    if (tags)
    {
        auto *cloud = new TagCloud(_card);
        const QFontMetrics fm(UiFont::make(s.px(M::Body), QFont::Medium));
        for (const auto &entry: entries)
        {
            auto *chip = Controls::indexEntry(cloud, s, entry, true);
            cloud->add(chip, fm.horizontalAdvance(entry.name) + 3 * _rem);
            connect(chip, &QAbstractButton::clicked, this,
                    [this, id = entry.id] { emit navigationRequested(View::Tag, id); });
        }
        _body->addWidget(cloud);
        return;
    }
    auto *directory = new QWidget(_card);
    auto *grid = new QGridLayout(directory);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(M::SectionGap);
    grid->setVerticalSpacing(M::Inset);
    const int columns = _narrow ? 1 : 2;
    int i = 0;
    for (const auto &entry: entries)
    {
        auto *button = Controls::indexEntry(directory, s, entry, false);
        connect(button, &QAbstractButton::clicked, this,
                [this, id = entry.id] { emit navigationRequested(View::Category, id); });
        grid->addWidget(button, i / columns, i % columns);
        ++i;
    }
    for (int c = 0; c < columns; ++c)
        grid->setColumnStretch(c, 1);
    _body->addWidget(directory);
}
