#include "CalendarCard.h"
#include "Core/SizeManager/Interaction.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/CardControls/CardButton.h"
#include "Widgets/RoundedRect.h"
#include "Widgets/ScrollArea/ScrollArea.h"
#include <QGraphicsOpacityEffect>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QScrollBar>
#include <QVBoxLayout>
#include <array>
#include <numeric>

namespace M = UiMetrics::Calendar;
using Icon = SvgIcon::Kind;
namespace
{
    QDate startOfMonth(QDate date)
    {
        return {date.year(), date.month(), 1};
    }

    class Cell : public QAbstractButton
    {
    public:
        Cell(const QString &label, QWidget *parent) :
            QAbstractButton(parent)
        {
            setText(label);
            setAccessibleName(label);
            setFocusPolicy(Qt::TabFocus);
            setAttribute(Qt::WA_Hover);
            setCursor(Qt::PointingHandCursor);
            setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            setFixedHeight(Interaction::target(M::ButtonSize));
            setFont(UiFont::make(M::DayFont, QFont::Medium));
            connect(&colors, &Palette::appColorChange, this, qOverload<>(&QWidget::update));
        }

    protected:
        void keyPressEvent(QKeyEvent *e) override
        {
            if (e->key() == Qt::Key_Enter || e->key() == Qt::Key_Return)
                return click();
            QAbstractButton::keyPressEvent(e);
        }
        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            draw(p);
            if (isEnabled() && (isDown() || underMouse() || hasFocus()))
            {
                auto tint = colors[ColorRole::Primary];
                tint.setAlphaF(isDown() ? UiMetrics::Button::PressedOpacity : UiMetrics::Button::HoverOpacity);
                const auto path = shape();
                p.fillPath(path, tint);
                if (hasFocus())
                {
                    p.setClipPath(path);
                    p.setPen(QPen(colors[ColorRole::Primary], M::FocusWidth * 2));
                    p.setBrush(Qt::NoBrush);
                    p.drawPath(path);
                }
            }
        }
        virtual QPainterPath shape() const
        {
            QPainterPath path;
            path.addRoundedRect(rect(), height() / 2., height() / 2.);
            return path;
        }
        virtual void draw(QPainter &p)
        {
            if (isChecked())
                p.fillPath(shape(), colors[ColorRole::Primary]);
            p.setPen(colors[isChecked() ? ColorRole::OnPrimary : ColorRole::OnSurfaceVariant]);
            p.drawText(rect(), Qt::AlignCenter, text());
        }
        Palette &colors = Palette::instance();
    };

    class Day final : public Cell
    {
    public:
        Day(QDate date, bool today, int count, QWidget *parent) :
            Cell(QString::number(date.day()), parent),
            _today(today)
        {
            setAccessibleName(tr("%1，%2 篇文章").arg(date.toString(Qt::ISODate)).arg(count));
            setEnabled(count > 0);
            setCheckable(true);
            setFont(UiFont::make(M::DayFont, today ? QFont::Bold : count ? QFont::DemiBold : QFont::Normal));
        }
        void resizeEvent(QResizeEvent *) override
        {
            if (height() != width())
                setFixedHeight(width());
        }
        void draw(QPainter &p) override
        {
            QRect box(0, 0, qMin(width(), height()), qMin(width(), height()));
            box.moveCenter(rect().center());
            if (isChecked())
                p.setBrush(colors[ColorRole::Primary]);
            if (_today)
                p.setPen(QPen(colors[ColorRole::Primary], M::TodayStroke));
            if (isChecked() || _today)
                p.drawEllipse(box.adjusted(0, 0, -M::TodayStroke, -M::TodayStroke));
            p.setPen(colors[isChecked()   ? ColorRole::OnPrimary
                            : _today      ? ColorRole::Primary
                            : isEnabled() ? ColorRole::OnSurface
                                          : ColorRole::OnSurfaceVariant]);
            p.drawText(rect(), Qt::AlignCenter, text());
            if (isEnabled())
            {
                p.setPen(Qt::NoPen);
                p.setBrush(colors[isChecked() ? ColorRole::OnPrimary : ColorRole::Primary]);
                p.drawEllipse(QRect((width() - M::DayMarker) / 2,
                                    box.bottom() - qRound(box.height() * M::MarkerOffset) - M::DayMarker + 1,
                                    M::DayMarker, M::DayMarker));
            }
        }

    private:
        bool _today;
    };

    class Month final : public Cell
    {
    public:
        Month(int number, int count, int peak, QWidget *parent) :
            Cell(tr("%1月").arg(number), parent),
            _count(QString::number(count)),
            _heat(M::HeatBase + qRound(M::HeatRange * qreal(count) / peak))
        {
            setFixedHeight(Interaction::target(M::MonthHeight));
            setEnabled(count > 0);
            setAccessibleName(tr("%1，%2 篇文章").arg(text(), _count));
        }
        QPainterPath shape() const override
        {
            QPainterPath path;
            path.addRoundedRect(rect(), M::MonthRadius, M::MonthRadius);
            return path;
        }
        void draw(QPainter &p) override
        {
            const auto path = shape();
            p.fillPath(path, colors[isEnabled() ? ColorRole::SurfaceContainer : ColorRole::SurfaceContainerLow]);
            if (!isEnabled())
            {
                p.setPen(colors[ColorRole::OnSurfaceVariant]);
                p.drawText(rect(), Qt::AlignCenter, text());
                return;
            }
            auto tint = colors[ColorRole::Primary];
            tint.setAlphaF(_heat / 100.);
            p.fillPath(path, tint);
            const auto countFont = UiFont::make(M::WeekdayFont, QFont::Medium);
            const int badge =
                qMax(M::CountHeight, QFontMetrics(countFont, this).horizontalAdvance(_count) + 2 * M::GridGap);
            const int w = qMin(width() - badge - M::GridGap, fontMetrics().horizontalAdvance(text()));
            const int left = (width() - w - M::GridGap - badge) / 2;
            p.setPen(colors[ColorRole::OnSurface]);
            p.drawText(QRect(left, 0, w, height()), Qt::AlignCenter, text());
            QRect box(left + w + M::GridGap, (height() - M::CountHeight) / 2, badge, M::CountHeight);
            p.setPen(Qt::NoPen);
            p.setBrush(colors[ColorRole::CardBg]);
            p.drawRoundedRect(box, M::CountRadius, M::CountRadius);
            p.setFont(countFont);
            p.setPen(colors[ColorRole::Primary]);
            p.drawText(box, Qt::AlignCenter, _count);
        }

    private:
        QString _count;
        int _heat;
    };

    class PostLink final : public Cell
    {
    public:
        PostLink(const QString &title, QDate date, bool first, bool last, QWidget *parent) :
            Cell(title, parent),
            _date(date.toString("MM-dd")),
            _top(first ? M::ListRadius : M::InnerRadius),
            _bottom(last ? M::ListRadius : M::InnerRadius)
        {
            setToolTip(title);
            setFixedHeight(Interaction::target(M::PostHeight));
        }
        QPainterPath shape() const override
        {
            return UiShape::corners(rect(), _top, _top, _bottom, _bottom);
        }
        void draw(QPainter &p) override
        {
            p.fillPath(shape(), colors[ColorRole::SurfaceContainer]);
            const auto f = UiFont::make(M::WeekdayFont);
            const int w = QFontMetrics(f, this).horizontalAdvance(_date);
            const int space = width() - w - M::LayoutGap - 2 * M::ListInset;
            p.setPen(colors[ColorRole::OnSurface]);
            p.drawText(QRect(M::ListInset, 0, space, height()), Qt::AlignVCenter,
                       fontMetrics().elidedText(text(), Qt::ElideRight, space));
            p.setFont(f);
            p.setPen(colors[ColorRole::OnSurfaceVariant]);
            p.drawText(rect().adjusted(0, 0, -M::ListInset, 0), Qt::AlignRight | Qt::AlignVCenter, _date);
        }

    private:
        QString _date;
        int _top, _bottom;
    };

    ScrollArea *scrollList(QWidget *parent)
    {
        auto *area = new ScrollArea(parent);
        area->setFrameShape(QFrame::NoFrame);
        area->setWidgetResizable(true);
        area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        area->setWidget(new QWidget);
        area->widget()->setAutoFillBackground(false);
        return area;
    }

    QLabel *caption(const QString &text, int size, QWidget *parent)
    {
        auto *label = new QLabel(text, parent);
        label->setAlignment(Qt::AlignCenter);
        label->setFont(UiFont::make(size, QFont::Medium));
        const auto refresh = [label] {
            auto pal = label->palette();
            pal.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurfaceVariant]);
            label->setPalette(pal);
        };
        QObject::connect(&Palette::instance(), &Palette::appColorChange, label, refresh);
        refresh();
        return label;
    }
} // namespace

CalendarCard::CalendarCard(const Home::HomeData &data, QWidget *parent) :
    SidebarCard(tr("日历"), parent),
    _today(data.today),
    _toggle(new CardButton(Icon::GridView, tr("年度发文概览"), CardButton::Style::Plain,
                           Interaction::target(M::ButtonSize), this))
{
    for (const auto &day: data.calendarDays)
        _months[startOfMonth(day.date)] += day.count;
    for (const auto &post: data.posts)
        _posts[post.publishedAt.date()].append({post.id, post.title});
    addHeaderAction(_toggle);
    _toggle->setVisible(!_months.isEmpty());
    _toggle->setCheckable(true);
    connect(_toggle, &QAbstractButton::clicked, this, [this](bool open) {
        if (open)
        {
            auto it = _months.lowerBound(QDate(_month.year(), 1, 1));
            showOverview(it != _months.end() && it.key().year() == _month.year() ? _month.year()
                                                                                 : _months.lastKey().year());
        }
        else
            showMonth(_month);
    });
    connect(&_collapse, &UiMotion::valueChanged, this,
            [this](const QVariant &v) { _list->setFixedHeight(qRound(v.toReal())); });
    connect(&_collapse, &UiMotion::finished, this, [this] { _list->setVisible(_selected.isValid()); });
    showMonth(startOfMonth(_today));
}

void CalendarCard::replaceView(QWidget *view)
{
    if (_view)
    {
        _view->hide();
        contentLayout->removeWidget(_view);
        _view->deleteLater();
    }
    _view = view;
    contentLayout->addWidget(view);
    view->show();
    if (!isVisible() || DisplaySettings::instance().options().reduceMotion)
        return;
    auto *fade = new QGraphicsOpacityEffect(view);
    view->setGraphicsEffect(fade);
    auto *motion = new UiMotion(view, M::RevealMs, UiMetrics::Motion::Decelerate);
    connect(motion, &UiMotion::valueChanged, view, [fade](const QVariant &v) { fade->setOpacity(v.toReal()); });
    connect(motion, &UiMotion::finished, view, [view] { view->setGraphicsEffect(nullptr); });
    motion->play(0, 1);
}

void CalendarCard::showMonth(const QDate &month)
{
    _collapse.stop();
    _month = month;
    _selected = {};
    _toggle->setChecked(false);
    _toggle->setIconKind(Icon::GridView);
    _toggle->setAccessibleName(tr("年度发文概览"));
    _toggle->setToolTip(_toggle->accessibleName());
    auto *view = new QWidget(this);
    auto *layout = new QVBoxLayout(view);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(M::LayoutGap);
    auto *bar = new QHBoxLayout;
    const auto nav = [&](bool previous, QDate target) {
        auto *button = new CardButton(previous ? Icon::ChevronLeft : Icon::Chevron,
                                      previous ? tr("上个有文章的月份") : tr("下个有文章的月份"),
                                      CardButton::Style::Plain, Interaction::target(M::ButtonSize), view);
        button->setEnabled(target.isValid());
        if (!target.isValid())
            button->setCursor(Qt::ArrowCursor);
        bar->addWidget(button);
        connect(button, &QAbstractButton::clicked, this, [this, target] { showMonth(target); });
    };
    const auto left = _months.lowerBound(month), right = _months.upperBound(month);
    nav(true, _months.isEmpty() ? month.addMonths(-1) : left == _months.cbegin() ? QDate() : std::prev(left).key());
    auto *title = new Cell(month.toString("yyyy年M月"), view);
    title->setFont(UiFont::make(M::TitleFont, QFont::Medium));
    title->setEnabled(month != startOfMonth(_today));
    if (title->isEnabled())
        title->setToolTip(tr("回到本月"));
    else
        title->setCursor(Qt::ArrowCursor);
    connect(title, &QAbstractButton::clicked, this, [this] { showMonth(startOfMonth(_today)); });
    bar->addWidget(title, 1);
    nav(false, _months.isEmpty() ? month.addMonths(1) : right == _months.cend() ? QDate() : right.key());
    layout->addLayout(bar);
    auto *grid = new QGridLayout;
    grid->setSpacing(M::GridGap);
    const QStringList weekdays = {"周一", "周二", "周三", "周四", "周五", "周六", "周日"};
    for (int i = 0; i < M::Columns; ++i)
    {
        auto *label = caption(weekdays[i], M::WeekdayFont, view);
        label->setFixedHeight(M::WeekdayHeight);
        grid->addWidget(label, 0, i);
        grid->setColumnStretch(i, 1);
    }
    for (int i = 0; i < month.daysInMonth(); ++i)
    {
        const auto date = month.addDays(i);
        const int index = month.dayOfWeek() - 1 + i;
        auto *day = new Day(date, date == _today, _posts.value(date).size(), view);
        grid->addWidget(day, 1 + index / M::Columns, index % M::Columns);
        connect(day, &QAbstractButton::clicked, this, [this, date, view, day](bool open) {
            for (auto *button: view->findChildren<QAbstractButton *>())
                if (button != day && button->isCheckable())
                    button->setChecked(false);
            selectDate(open ? date : QDate());
        });
    }
    layout->addLayout(grid);
    _list = scrollList(view);
    _list->hide();
    _list->setFixedHeight(0);
    layout->addWidget(_list);
    replaceView(view);
}

void CalendarCard::selectDate(QDate date)
{
    _selected = date;
    _list->setEnabled(date.isValid());
    if (!date.isValid())
    {
        _collapse.play(_list->height(), 0);
        return;
    }
    auto *body = new QWidget;
    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, M::GridGap, 0, 0);
    layout->setSpacing(M::ListGap);
    const auto entries = _posts.value(date);
    for (int i = 0; i < entries.size(); ++i)
    {
        auto *row = new PostLink(entries[i].title, date, i == 0, i == entries.size() - 1, body);
        connect(row, &QAbstractButton::clicked, this, [this, id = entries[i].id] { emit postRequested(id); });
        layout->addWidget(row);
    }
    _list->setWidget(body);
    body->setAutoFillBackground(false);
    _list->verticalScrollBar()->setValue(0);
    _list->show();
    _collapse.play(_list->height(), qMin(M::ListMaxHeight, layout->sizeHint().height()));
}

void CalendarCard::showOverview(int year)
{
    _collapse.stop();
    _toggle->setIconKind(Icon::Close);
    _toggle->setAccessibleName(tr("关闭年度概览"));
    _toggle->setToolTip(_toggle->accessibleName());
    std::array<int, 12> counts{};
    QList<int> years;
    for (auto it = _months.cbegin(); it != _months.cend(); ++it)
    {
        const auto date = it.key();
        if (years.isEmpty() || years.last() != date.year())
            years.append(date.year());
        if (date.year() == year)
            counts[date.month() - 1] = it.value();
    }
    auto *view = new QWidget(this);
    auto *layout = new QVBoxLayout(view);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(M::LayoutGap);
    auto *summary = new QHBoxLayout;
    summary->addStretch();
    summary->addWidget(caption(QString::number(year), M::TitleFont, view));
    summary->addWidget(
        caption(tr("%1 篇文章").arg(std::accumulate(counts.begin(), counts.end(), 0)), M::WeekdayFont, view));
    summary->addStretch();
    layout->addLayout(summary);
    auto *area = scrollList(view);
    auto *options = new QGridLayout(area->widget());
    options->setSpacing(M::GridGap);
    options->setContentsMargins(0, 0, 0, 0);
    for (int i = 0; i < M::YearColumns; ++i)
        options->setColumnStretch(i, 1);
    Cell *selected = nullptr;
    for (int i = 0; i < years.size(); ++i)
    {
        const auto y = years[years.size() - 1 - i];
        auto *button = new Cell(QString::number(y), area->widget());
        button->setCheckable(true);
        if (y == year)
        {
            button->setChecked(true);
            selected = button;
        }
        connect(button, &QAbstractButton::clicked, this, [this, y] { showOverview(y); });
        options->addWidget(button, i / M::YearColumns, i % M::YearColumns);
    }
    area->setFixedHeight(qMin(M::YearsMaxHeight, options->sizeHint().height()));
    layout->addWidget(area);
    auto *grid = new QGridLayout;
    grid->setSpacing(M::GridGap);
    const auto peak = *std::max_element(counts.begin(), counts.end());
    for (int i = 0; i < int(counts.size()); ++i)
    {
        auto *cell = new Month(i + 1, counts[i], peak, view);
        connect(cell, &QAbstractButton::clicked, this, [this, year, i] { showMonth(QDate(year, i + 1, 1)); });
        grid->addWidget(cell, i / M::MonthColumns, i % M::MonthColumns);
    }
    layout->addLayout(grid);
    replaceView(view);
    area->ensureWidgetVisible(selected);
}
