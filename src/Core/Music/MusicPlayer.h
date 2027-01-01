#pragma once

#include "Core/Home/HomeTypes.h"
#include <QObject>

class AudioStream;

class MusicPlayer final : public QObject
{
    Q_OBJECT
public:
    enum class Mode
    {
        Sequence,
        RepeatOne,
        Shuffle
    };
    enum class State
    {
        Paused,
        Loading,
        Playing,
        Error
    };

    explicit MusicPlayer(const Home::Music &music, QObject *parent = nullptr);
    const QVector<Home::MusicTrack> &tracks() const
    {
        return _tracks;
    }
    int index() const
    {
        return _index;
    }
    Mode mode() const
    {
        return _mode;
    }
    State state() const
    {
        return _state;
    }
    int volume() const
    {
        return _volume;
    }
    int position() const
    {
        return _position;
    }
    int duration() const;

    void toggle();
    void select(int index);
    void next();
    void previous();
    void cycleMode();
    void seek(int seconds);
    void setVolume(int percent);
    void toggleMute();

signals:
    void trackChanged();
    void stateChanged();
    void modeChanged();
    void volumeChanged(int percent);
    void positionChanged(int seconds);
    void durationChanged(int seconds);

private:
    void play();
    void setState(State state);
    void setPosition(int seconds);
    int adjacent(int direction) const;

    QVector<Home::MusicTrack> _tracks;
    int _index = -1;
    int _position = 0;
    int _volume;
    int _audible = UiMetrics::Music::InitialVolume;
    Mode _mode = Mode::Sequence;
    State _state = State::Paused;
    AudioStream *_stream = nullptr;
    int _loaded = -1;
};
