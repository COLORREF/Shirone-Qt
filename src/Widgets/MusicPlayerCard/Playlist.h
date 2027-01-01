#pragma once

#include "Widgets/ScrollArea/ScrollArea.h"

class MusicPlayer;

class Playlist final : public ScrollArea
{
public:
    Playlist(MusicPlayer *player, QWidget *parent);

protected:
    void showEvent(QShowEvent *event) override;

private:
    void syncSelection();
    MusicPlayer *_player;
};
