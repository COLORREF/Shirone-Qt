#ifndef SHIRONE_QT_CALENDARCARD_H
#define SHIRONE_QT_CALENDARCARD_H
#include "Core/Home/HomeTypes.h"
#include "Widgets/SidebarCards/SidebarCards.h"
#include <QDate>
#include <QList>
#include <QSet>

class CalendarView;

// 有文日期由部署前的 Python 脚本统计到 calendar.json，页面读取后传入。
// 接收全部静态日历数据，内部切换月份并绘制日期标记，不统计文章。
class CalendarCard : public SidebarCard
{
    Q_OBJECT

public:
    explicit CalendarCard(QWidget *parent = nullptr);

    void setData(const QVector<Home::CalendarDay> &days, const QDate &today);

    void setMonth(const QDate &month);

    void setPostDates(const QSet<QDate> &dates);

    void setDays(const QList<QDate> &days);

    void setToday(const QDate &today);

    [[nodiscard]] QDate month() const;

private:
    CalendarView *_view;
};

#endif // SHIRONE_QT_CALENDARCARD_H
