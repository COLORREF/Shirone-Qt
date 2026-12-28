#pragma once
#include "Widgets/SidebarCards/SidebarCards.h"
#include "Widgets/UiMotion.h"
#include <QMap>

class CardButton;
class ScrollArea;

class CalendarCard final : public SidebarCard
{
    Q_OBJECT
public:
    explicit CalendarCard(const Home::HomeData &data, QWidget *parent = nullptr);
signals:
    void postRequested(const QString &id);

private:
    struct Entry
    {
        QString id, title;
    };
    void showMonth(const QDate &month);
    void showOverview(int year);
    void selectDate(QDate date);
    void replaceView(QWidget *view);
    QMap<QDate, int> _months;
    QHash<QDate, QList<Entry>> _posts;
    QDate _today, _month, _selected;
    CardButton *_toggle;
    QWidget *_view = nullptr;
    ScrollArea *_list = nullptr;
    UiMotion _collapse{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Emphasized};
};
