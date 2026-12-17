//
// Created by TX on 2026/6/23.
//

#ifndef SHIRONE_QT_PROFILECARD_H
#define SHIRONE_QT_PROFILECARD_H

#include "Core/Home/HomeTypes.h"
#include <QUrl>
#include <QWidget>

class AvatarButton;
class QVBoxLayout;
class QLabel;

// 构造时从 AppResources 读取个人资料，自行请求头像并更新显示。
class ProfileCard : public QWidget
{
    Q_OBJECT

public:
    explicit ProfileCard(QWidget *parent);
    ProfileCard(const Home::Profile &profile, QWidget *parent);

    void setProfile(const QString &name, const QString &bio);

    void setAvatar(const QPixmap &avatar) const;

    void setCompact(bool compact);

protected:
    void resizeEvent(QResizeEvent *event) override;

    void paintEvent(QPaintEvent *event) override;

private:
    void updateAvatarSize();

    void applyBio();

    QUrl _avatarUrl;
    bool _compact = false;
    QString _bioText;
    QVBoxLayout *_cardLayout;
    AvatarButton *_avatar;
    QLabel *_name;
    QLabel *_bio;
    QWidget *_accent;

signals:
    void linkRequested(const QUrl &url);

private slots:
    void updateColors();

    void onPixmapReady(QObject *requester, const QUrl &url, const QPixmap &image) const;
};

#endif // SHIRONE_QT_PROFILECARD_H
