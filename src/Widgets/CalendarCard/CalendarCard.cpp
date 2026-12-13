#include "Core/Defs.h"
#include "Core/UiFont.h"
#include "CalendarCard.h"
#include <array>
#include "Widgets/SvgIcon/SvgIcon.h"
#include "Core/Paltette/Palette.h"
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

namespace Metrics = UiMetrics::Calendar;

namespace
{
    class MonthArrowButton : public QPushButton
    {
    public:
        MonthArrowButton(bool previous, QWidget *parent) :
            QPushButton(parent),
            _previous(previous)
        {}

    protected:
        void paintEvent(QPaintEvent *event) override
        {
            QPushButton::paintEvent(event);
            QPainter painter(this);
            painter.translate(width() / 2.0, height() / 2.0);
            SvgIcon::paint(painter, _previous ? SvgIcon::Kind::ChevronLeft : SvgIcon::Kind::Chevron,
                           QRectF(-Metrics::ArrowHalf, -Metrics::ArrowHalf, Metrics::ArrowSize, Metrics::ArrowSize),
                           Palette::instance()[ColorRole::OnSurfaceVariant]);
        }

    private:
        bool _previous;
    };
} // namespace

// 只负责本地月份网格与日期高亮；月份数据由 CalendarCard 注入。
class CalendarView : public QWidget
{
public:
    explicit CalendarView(QWidget *parent) :
        QWidget(parent),
        _today(QDate::currentDate())
    {
        _month = QDate(_today.year(), _today.month(), 1);
        setFont(UiFont::make(Metrics::TitleFont));
        _layout = new QVBoxLayout(this);
        _layout->setContentsMargins(0, 0, 0, 0);
        _layout->setSpacing(Metrics::LayoutGap);
        auto *bar = new QHBoxLayout;
        bar->setSpacing(Metrics::BarGap);
        auto *previous = new MonthArrowButton(true, this);
        auto *next = new MonthArrowButton(false, this);
        _title = new QPushButton(this);
        const std::array<QPushButton *, 3> buttons = {previous, _title, next};
        for (QPushButton *button: buttons)
        {
            button->setCursor(Qt::PointingHandCursor);
            button->setFixedHeight(Metrics::ButtonSize);
            bar->addWidget(button, button == _title ? 1 : 0);
        }
        previous->setFixedWidth(Metrics::ButtonSize);
        next->setFixedWidth(Metrics::ButtonSize);
        previous->setAccessibleName(QStringLiteral("上个月"));
        next->setAccessibleName(QStringLiteral("下个月"));
        _title->setToolTip(QStringLiteral("回到本月"));
        _layout->addLayout(bar);
        _grid = new QGridLayout;
        _grid->setSpacing(Metrics::GridGap);
        for (int column = 0; column < Metrics::Columns; ++column)
            _grid->setColumnStretch(column, 1);
        _layout->addLayout(_grid);
        connect(previous, &QPushButton::clicked, this, [this] { goToMonth(_month.addMonths(-1)); });
        connect(next, &QPushButton::clicked, this, [this] { goToMonth(_month.addMonths(1)); });
        connect(_title, &QPushButton::clicked, this, [this] { goToMonth(_today); });
        connect(&Palette::instance(), &Palette::appColorChange, this, &CalendarView::updateColors);
        rebuild();
    }

    void setMonth(const QDate &month)
    {
        const QDate normalized(month.year(), month.month(), 1);
        if (!normalized.isValid() || normalized == _month)
            return;
        _month = normalized;
        rebuild();
    }

    void setPostDates(const QSet<QDate> &dates)
    {
        if (dates == _dates)
            return;
        _dates = dates;
        rebuild();
    }

    void setToday(const QDate &today)
    {
        if (!today.isValid() || today == _today)
            return;
        _today = today;
        rebuild();
    }

    [[nodiscard]] QDate month() const
    {
        return _month;
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        updateCellSizes();
    }

private:
    void goToMonth(const QDate &month)
    {
        const QDate normalized(month.year(), month.month(), 1);
        if (!normalized.isValid())
            return;
        _month = normalized;
        rebuild();
    }

    void updateCellSizes()
    {
        const int side = qMax(1, (width() - Metrics::GridSpacing) / Metrics::Columns);
        for (auto *day: _days)
            day->setFixedHeight(side);
    }

    void rebuild()
    {
        while (const auto *item = _grid->takeAt(0))
        {
            delete item->widget();
            delete item;
        }
        _days.clear();
        _title->setText(QStringLiteral("%1年%2月").arg(_month.year()).arg(_month.month()));
        const QStringList weekdays = {"周一", "周二", "周三", "周四", "周五", "周六", "周日"};
        for (int column = 0; column < Metrics::Columns; ++column)
        {
            auto *label = new QLabel(weekdays[column], this);
            label->setFont(UiFont::make(Metrics::WeekdayFont));
            label->setAlignment(Qt::AlignCenter);
            label->setObjectName("weekday");
            label->setFixedHeight(Metrics::WeekdayHeight);
            _grid->addWidget(label, 0, column);
        }
        const int leading = _month.dayOfWeek() - 1;
        for (int number = 1; number <= _month.daysInMonth(); ++number)
        {
            const QDate date = _month.addDays(number - 1);
            auto *day = new QPushButton(QString::number(number), this);
            day->setFont(UiFont::make(Metrics::DayFont));
            day->setObjectName("day");
            day->setProperty("today", date == _today);
            day->setProperty("hasPosts", _dates.contains(date));
            day->setEnabled(_dates.contains(date));
            day->setCheckable(true);
            day->setAutoExclusive(true);
            day->setMinimumWidth(0);
            day->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            day->setToolTip(date.toString("yyyy-MM-dd"));
            day->setCursor(_dates.contains(date) ? Qt::PointingHandCursor : Qt::ArrowCursor);
            const int index = leading + number - 1;
            _grid->addWidget(day, 1 + index / Metrics::Columns, index % Metrics::Columns);
            _days.append(day);
        }
        updateCellSizes();
        updateColors();
        updateGeometry();
    }

    void updateColors()
    {
        auto &colors = Palette::instance();
        const auto css = [&colors](ColorRole role) { return colors[role].name(); };
        QColor tint = colors[ColorRole::Primary];
        tint.setAlphaF(Metrics::ActiveTint);
        QColor hover = colors[ColorRole::Primary];
        hover.setAlphaF(Metrics::HoverTint);
        const auto rgba = [](QColor color) {
            return QString("rgba(%1,%2,%3,%4)")
                .arg(color.red())
                .arg(color.green())
                .arg(color.blue())
                .arg(color.alpha());
        };
        QColor disabledText = colors[ColorRole::OnSurfaceVariant];
        disabledText.setAlphaF(Metrics::DisabledText);
        const auto primary = css(ColorRole::Primary);
        const auto onSurface = css(ColorRole::OnSurface);
        const auto muted = css(ColorRole::OnSurfaceVariant);
        const auto buttons =
            QStringLiteral(
                "QPushButton {border:0; border-radius:%1px; background:transparent; color:%2; font:%3 %4px %5;}"
                "QPushButton:hover {background:%6;} QPushButton:pressed {background:%7;}"
                "QPushButton:focus {border:%8px solid %9;}")
                .arg(Metrics::Radius)
                .arg(onSurface)
                .arg(Metrics::TitleWeight)
                .arg(Metrics::TitleFont)
                .arg(UiMetrics::Font::CalendarFamilies, css(ColorRole::BtnPlainBgHover),
                     css(ColorRole::BtnPlainBgActive))
                .arg(Metrics::FocusWidth)
                .arg(primary);
        const auto days = QStringLiteral("QLabel#weekday {color:%1; font:%2px %3;}"
                                         "QPushButton#day {color:%1; font-size:%4px; font-weight:%5;}"
                                         "QPushButton#day[hasPosts=true] {background:%6; color:%7; font-weight:%8;}"
                                         "QPushButton#day[hasPosts=true]:hover {background:%9;}")
                              .arg(muted)
                              .arg(Metrics::WeekdayFont)
                              .arg(UiMetrics::Font::CalendarFamilies)
                              .arg(Metrics::DayFont)
                              .arg(Metrics::DayWeight)
                              .arg(rgba(tint), onSurface)
                              .arg(Metrics::HasPostsWeight)
                              .arg(rgba(hover));
        const auto states = QStringLiteral("QPushButton#day[today=true] {background:%1; color:%2; font-weight:%3;}"
                                           "QPushButton#day[today=true]:hover {background:%1;}"
                                           "QPushButton#day:checked {border:%4px solid %5;}"
                                           "QPushButton#day:disabled {color:%6;}")
                                .arg(primary, css(ColorRole::OnPrimary))
                                .arg(Metrics::TodayWeight)
                                .arg(Metrics::FocusWidth)
                                .arg(css(ColorRole::Outline), rgba(disabledText));
        setStyleSheet(buttons + days + states);
    }

    QSet<QDate> _dates;
    QDate _month;
    QDate _today;
    QVBoxLayout *_layout;
    QGridLayout *_grid;
    QPushButton *_title;
    QList<QPushButton *> _days;
};

CalendarCard::CalendarCard(QWidget *parent) :
    SidebarCard(QStringLiteral("日历"), parent),
    _view(new CalendarView(this))
{
    contentLayout->setSpacing(Metrics::CardGap);
    contentLayout->addWidget(_view);
}

void CalendarCard::setData(const QVector<Home::CalendarDay> &days, const QDate &today)
{
    QSet<QDate> dates;
    for (const auto &day: days)
        if (day.date.isValid())
            dates.insert(day.date);
    _view->setPostDates(dates);
    _view->setToday(today);
    _view->setMonth(today);
}

void CalendarCard::setMonth(const QDate &month)
{
    _view->setMonth(month);
}

void CalendarCard::setPostDates(const QSet<QDate> &dates)
{
    _view->setPostDates(dates);
}

void CalendarCard::setDays(const QList<QDate> &days)
{
    QSet<QDate> dates;
    for (const auto &day: days)
        dates.insert(day);
    _view->setPostDates(dates);
}

void CalendarCard::setToday(const QDate &today)
{
    _view->setToday(today);
}

QDate CalendarCard::month() const
{
    return _view->month();
}
