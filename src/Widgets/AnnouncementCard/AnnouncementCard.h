#pragma once
#include "Widgets/SidebarCards/SidebarCards.h"

class AnnouncementCard final : public SidebarCard
{
    Q_OBJECT
public:
    AnnouncementCard(const Home::Announcement &data, QWidget *parent);
signals:
    void dismissRequested(const QString &id);
    void actionRequested(const QUrl &url);

private:
    void dismiss(const QString &id);
};
