#pragma once
#include "Widgets/SidebarCards/SidebarCards.h"
#include <QImage>

class ViewportImage;
class CardButton;
class TrackLabel;
class MusicProgress;
class MusicPlayer;
class QSlider;

class MusicPlayerCard final : public SidebarCard
{
    Q_OBJECT

public:
    explicit MusicPlayerCard(const Home::Music &music, QWidget *parent = nullptr);

protected:
    bool event(QEvent *event) override;

private:
    void updateTrack();
    void updatePlayback();
    void updateDuration();
    void updateTimeLabel(int position);
    void rebuildCover();

    MusicPlayer *_player;
    TrackLabel *_titleLabel;
    TrackLabel *_artistLabel;
    QLabel *_timeLabel;
    MusicProgress *_progress;
    CardButton *_playButton;
    ViewportImage *_coverRequest;
    QImage _coverSource;
    QLabel *_cover;
};
