#ifndef SHIRONE_QT_ANNOUNCEMENTCARD_H
#define SHIRONE_QT_ANNOUNCEMENTCARD_H
#include "Widgets/SidebarCards/SidebarCards.h"

class QLabel;
class CardButton;

struct AnnouncementData
{
    QString id;
    QString title;
    QString text;
    QString actionLabel;
    QString actionUrl;
    bool closable = true;
    bool enabled = false;

    [[nodiscard]] bool hasAction() const
    {
        return !actionLabel.isEmpty() && !actionUrl.isEmpty();
    }
};

// 公告只展示后端文案；关闭为会话内行为，不写回后端。
class AnnouncementCard : public SidebarCard
{
    Q_OBJECT

public:
    explicit AnnouncementCard(QWidget *parent = nullptr);

    void setAnnouncement(const AnnouncementData &data);

    [[nodiscard]] QString announcementId() const
    {
        return _id;
    }

signals:
    void dismissRequested(const QString &announcementId);

    void actionRequested(const QString &url);

private:
    void applyVisibility();

    void applyAction();

    QLabel *_text;
    CardButton *_actionButton;
    CardButton *_closeButton;
    QString _id;
    QString _dismissedId;
    bool _enabled = false;
};

#endif // SHIRONE_QT_ANNOUNCEMENTCARD_H
