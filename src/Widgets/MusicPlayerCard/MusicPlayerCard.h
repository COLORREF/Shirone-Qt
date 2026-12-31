#ifndef SHIRONE_QT_MUSICPLAYERCARD_H
#define SHIRONE_QT_MUSICPLAYERCARD_H
#include "Widgets/SidebarCards/SidebarCards.h"
#include <QPixmap>
#include <QUrl>
class QLabel;
class CardButton;
class TrackLabel;
class MusicProgress;
class QSlider;

struct MusicTrack
{
    QString title;
    QString artist;
    int durationSeconds = -1; // -1 表示时长未知
    QUrl coverUrl;
};

// 只展示曲目元数据与本地交互状态，不加载音频。
class MusicPlayerCard : public SidebarCard
{
    Q_OBJECT

public:
    explicit MusicPlayerCard(QWidget *parent = nullptr);

    // 整体替换当前曲目；空标题表示播放列表为空，控件进入不可用状态。
    void setTrack(const MusicTrack &track);

    [[nodiscard]] const MusicTrack &track() const
    {
        return _track;
    }

    void setCover(const QPixmap &cover);

    void clearCover();

    void setVolumePercent(int percent);

protected:
    bool event(QEvent *event) override;

private:
    void updateTimeLabel(int position);

    void updateEnabledState();

    void rebuildCover();

    TrackLabel *_titleLabel;
    TrackLabel *_artistLabel;
    QLabel *_timeLabel;
    MusicProgress *_progress;
    QSlider *_volume;
    CardButton *_playButton;
    CardButton *_muteButton;
    QList<CardButton *> _controls;
    MusicTrack _track;
    QUrl _coverUrl;
    QPixmap _coverSource;
    QLabel *_cover;

private slots:
    void onPixmapReady(QObject *requester, const QUrl &url, const QPixmap &image);
};

#endif // SHIRONE_QT_MUSICPLAYERCARD_H
