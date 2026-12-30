#include "ArticleEnd.h"
#include "EndStyle.h"
#include "Widgets/UiMotion.h"
#include <QResizeEvent>
#include <QTextLayout>

namespace ArticleEnd
{
    Section::Section(QWidget *parent) :
        QWidget(parent)
    {
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    }

    void Section::applyLayout(const ResponsiveLayout::Metrics &metrics)
    {
        _metrics = metrics;
        setFixedHeight(arrange());
        update();
    }

    void Section::resizeEvent(QResizeEvent *event)
    {
        if (event->size().width() != event->oldSize().width())
            applyLayout(_metrics);
    }

    namespace
    {
        // M3 间距令牌使用固定逻辑像素，字体和文章容器的外边距使用 rem。
        constexpr int Inset = 24, Padding = 20, Gap = 8, LaneGap = 20, LaneInset = 12, IconSize = 20;

        class Label final : public QAbstractButton
        {
        public:
            Label(QWidget *parent, const QString &title, qreal size, const QUrl &href = {}, bool bold = false) :
                QAbstractButton(parent),
                _size(size),
                _bold(bold)
            {
                setText(title);
                setAccessibleName(title);
                if (href.isEmpty())
                {
                    setFocusPolicy(Qt::NoFocus);
                    setAttribute(Qt::WA_TransparentForMouseEvents);
                }
                else
                {
                    setFocusPolicy(Qt::StrongFocus);
                    setCursor(Qt::PointingHandCursor);
                    setToolTip(href.toDisplayString());
                    connect(this, &QAbstractButton::clicked, this,
                            [this, href] { emit section() -> linkRequested(href); });
                }
            }
            int desiredWidth(Style s) const
            {
                return s.labelWidth(text(), _size, _bold);
            }

            int place(Style s, int x, int y, int available, int lineHeight)
            {
                const int w = qBound(1, desiredWidth(s) + 1, qMax(1, available));
                _layout.setFont(s.font(_size, _bold));
                _layout.setText(text());
                QTextOption option;
                option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
                _layout.setTextOption(option);
                _layout.beginLayout();
                int h = 0;
                for (auto line = _layout.createLine(); line.isValid(); line = _layout.createLine())
                {
                    line.setLineWidth(w);
                    line.setPosition({0, h + (lineHeight - line.height()) / 2});
                    h += lineHeight;
                }
                _layout.endLayout();
                setGeometry(x, y, w, h);
                update();
                return h;
            }

        private:
            Section *section() const
            {
                return static_cast<Section *>(parentWidget());
            }
            void paintEvent(QPaintEvent *) override
            {
                QPainter p(this);
                const bool link = !toolTip().isEmpty();
                p.setPen(color(link ? Role::Primary : Role::OnSurface));
                _layout.draw(&p, {});
                if (link && (hasFocus() || underMouse()))
                    for (int i = 0; i < _layout.lineCount(); ++i)
                    {
                        const auto r = _layout.lineAt(i).naturalTextRect();
                        p.drawLine(r.bottomLeft(), r.bottomRight());
                    }
            }
            qreal _size;
            bool _bold;
            QTextLayout _layout;
        };

        class LicenseCard final : public Section
        {
            struct Item
            {
                QString name;
                Label *value;
            };
            Label *_title, *_url;
            QList<Item> _items;

        public:
            LicenseCard(QWidget *parent, const Context &c, const Home::License &license) :
                Section(parent)
            {
                _title = new Label(this, c.post.title, 1, {}, true);
                _url = new Label(this, c.url.toDisplayString(), .75, c.url);
                _items = {{tr("作者"), new Label(this, license.author.isEmpty() ? c.author : license.author, .875,
                                                 QUrl(license.authorUrl))},
                          {tr("发布于"), new Label(this, c.post.publishedAt.date().toString(Qt::ISODate), .875)},
                          {tr("许可协议"), new Label(this, license.name, .875, QUrl(license.url))}};
                if (!license.source.isEmpty())
                    _items.append({tr("转载自"), new Label(this, license.source, .875, QUrl(license.source))});
            }

            int arrange() override
            {
                const Style s{_metrics.rootFontSize()};
                const int w = qMax(1, width() - 2 * Inset);
                int y = Padding;
                y += _title->place(s, Inset, y, w, s.px(1.5));
                const int link = _url->place(s, Inset, y + 4 + (s.rem - UiMetrics::Viewport::CompactRem), w, s.rem);
                y += qMax(s.px(1.5), 4 + link) + LaneInset;
                int x = 0, row = 0;
                for (const auto &item: std::as_const(_items))
                {
                    const int col = qMin(w, qMax(s.labelWidth(item.name, .75), item.value->desiredWidth(s) + 1));
                    if (x && x + col > w)
                    {
                        y += row + Inset;
                        x = row = 0;
                    }
                    const int h = item.value->place(s, Inset + x, y + s.rem + 4, col, s.px(1.25));
                    row = qMax(row, h + s.rem + 4);
                    x += col + Inset;
                }
                return y + row + Padding;
            }

            void paintEvent(QPaintEvent *) override
            {
                const Style s{_metrics.rootFontSize()};
                QPainter p(this);
                p.setRenderHint(QPainter::Antialiasing);
                rounded(p, rect(), 12, color(Role::SurfaceContainerLow));
                const int size = s.px(15);
                auto tint = color(Role::OutlineVariant);
                tint.setAlphaF(.25);
                SvgIcon::paint(p, Icon::CreativeCommons,
                               QRect(width() - Inset - size, (height() - size) / 2, size, size), tint);
                for (const auto &item: std::as_const(_items))
                    s.text(p, {item.value->x(), item.value->y() - s.rem - 4, width() - item.value->x() - Inset, s.rem},
                           item.name, Role::OnSurfaceVariant, .75);
            }
        };

        class PostButton final : public QAbstractButton
        {
        public:
            enum Kind
            {
                Related,
                Random,
                Previous,
                Next
            };
            PostButton(Section *parent, const Home::PostSummary &post, Kind kind) :
                QAbstractButton(parent),
                _kind(kind),
                _date(post.publishedAt.date().toString(Qt::ISODate)),
                _category(post.category.name)
            {
                setText(post.title);
                setAccessibleName(post.title);
                setToolTip(post.title);
                setCursor(Qt::PointingHandCursor);
                setFocusPolicy(Qt::StrongFocus);
                connect(this, &QAbstractButton::clicked, parent, [parent, id = post.id] {
                    QUrl url;
                    url.setPath("/posts/" + id + "/");
                    emit parent->linkRequested(url);
                });
                connect(&_hover, &UiMotion::valueChanged, this, [this](const QVariant &value) {
                    _progress = value.toReal();
                    update();
                });
            }

            void place(Style s, const QRect &bounds)
            {
                _style = s;
                setGeometry(bounds);
                update();
            }

        private:
            void enterEvent(QEnterEvent *) override
            {
                _hover.play(_progress, 1);
            }
            void leaveEvent(QEvent *) override
            {
                _hover.play(_progress, 0);
            }
            void paintEvent(QPaintEvent *) override
            {
                QPainter p(this);
                p.setRenderHint(QPainter::Antialiasing);
                const auto s = _style;
                const auto accent = _kind == Random ? Role::Tertiary : Role::Primary;
                const bool nav = _kind == Previous || _kind == Next;
                const int radius = nav ? 16 : 8;
                if (nav)
                    rounded(p, rect(), radius, color(Role::CardBg));
                auto layer = color(accent);
                layer.setAlphaF(isDown() ? .14 : .08 * _progress);
                rounded(p, rect(), radius, layer);
                focusRing(p, this, radius);
                const bool active = underMouse() || hasFocus();
                if (nav)
                {
                    const bool left = _kind == Previous;
                    const int side = 2 * s.rem;
                    const int x = left ? s.rem : width() - 3 * s.rem;
                    const int delta = qRound(_progress * s.rem * .25) * (left ? -1 : 1);
                    SvgIcon::paint(p, left ? Icon::ChevronLeft : Icon::Chevron,
                                   QRect(x + delta, (height() - side) / 2, side, side), color(accent));
                    s.text(p, rect().adjusted(left ? 4 * s.rem : s.rem, 0, left ? -s.rem : -4 * s.rem, 0), text(),
                           active ? accent : Role::OnSurfaceVariant, 1, true, left ? Qt::AlignLeft : Qt::AlignRight);
                    return;
                }
                const int x = LaneInset + 4 + LaneInset;
                const int w = width() - x - LaneInset * 2 - IconSize;
                rounded(p, QRect(LaneInset, height() / 2 - 8, 4, 16), 2, color(accent));
                s.text(p, {x, Gap, w, s.px(1.5)}, text(), active ? accent : Role::OnSurface, 1, true);
                const int y = Gap + s.px(1.5) + 4;
                const int dateWidth = s.labelWidth(_date, .75) + Gap;
                s.text(p, {x, y, w, s.rem}, _date, Role::OnSurfaceVariant, .75);
                if (_category != tr("未分类") && w > dateWidth)
                    s.text(p, {x + dateWidth, y, w - dateWidth, s.rem}, _category, Role::OnSurfaceVariant, .75);
                SvgIcon::paint(p, Icon::Chevron,
                               QRect(width() - LaneInset - IconSize + qRound(4 * _progress), (height() - IconSize) / 2,
                                     IconSize, IconSize),
                               color(active ? accent : Role::OnSurfaceVariant));
            }

            Kind _kind;
            QString _date, _category;
            Style _style{UiMetrics::Viewport::NormalRem};
            UiMotion _hover{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Decelerate};
            qreal _progress = 0;
        };

        class Discovery final : public Section
        {
            struct Lane
            {
                QList<PostButton *> entries;
                QRect heading;
                bool random;
            };
            QList<Lane> _lanes;
            QRect _separator;

        public:
            Discovery(QWidget *parent, const Home::ReadingLinks &links, const Posts &posts) :
                Section(parent)
            {
                for (bool random: {false, true})
                {
                    Lane lane{{}, {}, random};
                    const auto &ids = random ? links.random : links.related;
                    for (const auto &id: ids)
                        if (posts.contains(id))
                            lane.entries.append(
                                new PostButton(this, posts[id], random ? PostButton::Random : PostButton::Related));
                    if (!lane.entries.isEmpty())
                        _lanes.append(lane);
                }
            }

            int arrange() override
            {
                if (_lanes.isEmpty())
                    return 0;
                const Style s{_metrics.rootFontSize()};
                const bool split = !_metrics.compact && _lanes.size() == 2;
                const int start = Gap + s.px(2.25) + 16;
                int bottom = start;
                for (int i = 0; i < _lanes.size(); ++i)
                {
                    auto &lane = _lanes[i];
                    const int x = split && i ? (width() + LaneGap) / 2 + 17 : 0;
                    const int w = split && !i ? (width() - LaneGap) / 2 : width() - x;
                    int y = !split && i ? bottom + LaneGap : start;
                    lane.heading = {x + LaneInset, y, w - 2 * LaneInset, s.px(1.5)};
                    y += s.px(2.5) + 2 * Gap;
                    const int h = qMax(56, s.px(2.5) + 20);
                    for (auto *button: std::as_const(lane.entries))
                    {
                        button->place(s, {x, y, w, h});
                        y += h + 4;
                    }
                    bottom = qMax(bottom, y - 4);
                }
                _separator = split ? QRect((width() + LaneGap) / 2, start, 1, bottom - start) : QRect();
                return bottom;
            }

            void paintEvent(QPaintEvent *) override
            {
                const Style s{_metrics.rootFontSize()};
                QPainter p(this);
                const auto title = tr("继续阅读");
                const int line = s.labelWidth(title, 1.75, true) + 16;
                s.text(p, {0, Gap, width(), s.px(2.25)}, title, Role::OnSurface, 1.75, true);
                p.fillRect(line, Gap + s.px(1.125), width() - line, 1, color(Role::OutlineVariant));
                p.fillRect(_separator, color(Role::OutlineVariant));
                for (const auto &lane: _lanes)
                {
                    const auto r = lane.heading;
                    const auto accent = lane.random ? Role::Tertiary : Role::Primary;
                    SvgIcon::paint(p, lane.random ? Icon::ExploreOutline : Icon::Hub,
                                   QRect(r.x(), r.y() + (r.height() - IconSize) / 2, IconSize, IconSize),
                                   color(accent));
                    s.text(p, r.adjusted(IconSize + Gap, 0, 0, 0), lane.random ? tr("换条路线") : tr("沿着主题读"),
                           accent, 1, true);
                    s.text(p, {r.x(), r.y() + r.height() + Gap, r.width(), s.rem},
                           lane.random ? tr("从其他文章中稳定抽取") : tr("基于共同的标签与分类"),
                           Role::OnSurfaceVariant, .75);
                }
            }
        };
        class Details final : public Section
        {
        public:
            Details(QWidget *parent, const Context &c, const Posts &posts) :
                Section(parent)
            {
                const auto &license = c.post.license.value_or(c.options.license);
                if (license.enabled)
                    _parts.append(new LicenseCard(this, c, license));
                if (c.options.share)
                    _parts.append(sharing(this, c));
                _parts.append(new Discovery(this, c.post.reading, posts));
                for (auto *section: std::as_const(_parts))
                    connect(section, &Section::linkRequested, this, &Section::linkRequested);
            }

            int arrange() override
            {
                int y = 0;
                for (auto *section: std::as_const(_parts))
                {
                    section->resize(width(), section->height());
                    section->applyLayout(_metrics);
                    if (!section->height())
                        continue;
                    y += section == _parts.last() ? Inset : qRound(1.5 * _metrics.rootFontSize());
                    section->move(0, y);
                    y += section->height();
                }
                return y;
            }

        private:
            QList<Section *> _parts;
        };

        class Navigation final : public Section
        {
            PostButton *_prev = nullptr, *_next = nullptr;
            QDate _date;
            int _minimumDays;
            int _noticeHeight = 0;
            QTextLayout _notice;

        public:
            Navigation(QWidget *parent, const Context &c, const Posts &posts) :
                Section(parent),
                _date((c.post.updatedAt.isValid() ? c.post.updatedAt : c.post.publishedAt).date()),
                _minimumDays(c.options.minimumAgeDays)
            {
                const auto &links = c.post.reading;
                if (posts.contains(links.previous))
                    _prev = new PostButton(this, posts[links.previous], PostButton::Previous);
                if (posts.contains(links.next))
                    _next = new PostButton(this, posts[links.next], PostButton::Next);
            }

            int arrange() override
            {
                const Style s{_metrics.rootFontSize()};
                const int days = _date.daysTo(QDateTime::currentDateTimeUtc().date());
                _noticeHeight = 0;
                if (_minimumDays >= 0 && days >= _minimumDays && _date.isValid())
                {
                    const bool small = _metrics.singleImageColumn;
                    const int inset = small ? s.rem : s.px(1.5), top = small ? s.rem : s.px(1.25);
                    const int lineHeight = s.px(small ? 1.25 : 1.5);
                    const auto date = _date.toString(Qt::ISODate);
                    const auto count = QString::number(days);
                    const auto label = tr("最后更新于 %1，距今已过 %2 天").arg(date, count);
                    setAccessibleName(label + tr("，部分内容可能已过时"));
                    _notice.setText(label);
                    _notice.setFont(s.font(small ? .875 : 1));
                    QTextCharFormat highlight;
                    highlight.setForeground(color(Role::OnSurface));
                    _notice.setFormats({{int(label.indexOf(date)), int(date.size()), highlight},
                                        {int(label.lastIndexOf(count)), int(count.size()), highlight}});
                    _notice.beginLayout();
                    int y = top;
                    for (auto line = _notice.createLine(); line.isValid(); line = _notice.createLine())
                    {
                        line.setLineWidth(qMax(1, width() - 2 * inset - 3 * s.rem));
                        line.setPosition({qreal(inset + 3 * s.rem), y + (lineHeight - line.height()) / 2});
                        y += lineHeight;
                    }
                    _notice.endLayout();
                    _noticeHeight = y + 2 + s.rem + top;
                }
                if (!_prev && !_next)
                    return _noticeHeight;
                const int gap = s.rem;
                const int y = _noticeHeight ? _noticeHeight + gap : 0;
                const int h = s.px(3.75);
                const int w = _metrics.compact ? width() : (width() - (_prev && _next ? gap : 0)) / 2;
                const int nextY = _metrics.compact && _prev && _next ? y + h + gap : y;
                if (_prev)
                    _prev->place(s, {0, y, w, h});
                if (_next)
                    _next->place(s, {width() - w, nextY, w, h});
                return nextY + h;
            }

            void paintEvent(QPaintEvent *) override
            {
                if (!_noticeHeight)
                    return;
                QPainter p(this);
                p.setRenderHint(QPainter::Antialiasing);
                const Style s{_metrics.rootFontSize()};
                const auto inset = _metrics.singleImageColumn ? s.rem : s.px(1.5);
                const auto top = _metrics.singleImageColumn ? s.rem : s.px(1.25);
                rounded(p, QRect(0, 0, width(), _noticeHeight), 16, color(Role::CardBg));
                const int side = s.px(2.25), icon = s.px(1.25);
                rounded(p, QRect(inset, (_noticeHeight - side) / 2, side, side), 12, color(Role::BtnRegularBg));
                SvgIcon::paint(p, Icon::History,
                               QRect(inset + (side - icon) / 2, (_noticeHeight - icon) / 2, icon, icon),
                               color(Role::Primary));
                p.setPen(color(Role::OnSurfaceVariant));
                _notice.draw(&p, {});
                s.text(p, {inset + 3 * s.rem, _noticeHeight - top - s.rem, width() - 2 * inset - 3 * s.rem, s.rem},
                       tr("部分内容可能已过时"), Role::OnSurfaceVariant, .75);
            }
        };
    } // namespace

    Section *details(QWidget *parent, const Context &context, const Posts &posts)
    {
        return new Details(parent, context, posts);
    }

    Section *navigation(QWidget *parent, const Context &context, const Posts &posts)
    {
        return new Navigation(parent, context, posts);
    }
} // namespace ArticleEnd
