#include "MusicPlayer.h"
#include "AudioStream.h"
#include "Core/AppResources/AppResources.h"
#include <QRandomGenerator>

MusicPlayer::MusicPlayer(const Home::Music &music, QObject *parent) :
    QObject(parent),
    _tracks(music.tracks),
    _volume(qRound(music.defaultVolume * UiMetrics::Music::MaxVolume))
{
    _tracks.removeIf([](const auto &track) { return track.audioUrl.isEmpty(); });
    for (int i = 0; i < _tracks.size(); ++i)
        if (i == 0 || _tracks[i].id == music.defaultTrackId)
            _index = i;
    if (music.defaultMode == "repeat-one")
        _mode = Mode::RepeatOne;
    else if (music.defaultMode == "shuffle")
        _mode = Mode::Shuffle;
}

int MusicPlayer::duration() const
{
    return _index < 0 ? -1 : _tracks[_index].durationSeconds;
}

void MusicPlayer::setState(State state)
{
    if (_state != state)
    {
        _state = state;
        emit stateChanged();
    }
}

void MusicPlayer::setPosition(int seconds)
{
    if (_position != seconds)
    {
        _position = seconds;
        emit positionChanged(seconds);
    }
}

void MusicPlayer::play()
{
    // 第一次用户操作才打开音频设备、请求音源。切歌时复用同一个播放器。
    if (!_stream)
    {
        _stream = new AudioStream(this);
        _stream->setVolume(double(_volume) / UiMetrics::Music::MaxVolume);
        connect(_stream, &AudioStream::positionChanged, this, [this](qint64 ms) { setPosition(int(ms / 1000)); });
        connect(_stream, &AudioStream::durationChanged, this, [this](qint64 ms) {
            if (ms <= 0)
                return;
            const int seconds = qMax(1, qRound(ms / 1000.));
            _tracks[_index].durationSeconds = seconds;
            emit durationChanged(seconds);
        });
        connect(_stream, &AudioStream::playingChanged, this, [this](bool playing) {
            if (playing || _state == State::Playing)
                setState(playing ? State::Playing : State::Paused);
        });
        connect(_stream, &AudioStream::failed, this, [this] {
            _loaded = -1;
            setState(State::Error);
        });
        connect(_stream, &AudioStream::ended, this,
                [this] { select(_mode == Mode::RepeatOne ? _index : adjacent(1)); });
    }
    setState(State::Loading);
    if (_loaded != _index)
    {
        _loaded = _index;
        const int start = _position;
        _stream->load(AppResources::instance().resourceUrl(QUrl(_tracks[_index].audioUrl)));
        if (start)
            _stream->seek(start * 1000LL);
    }
    _stream->play();
}

void MusicPlayer::toggle()
{
    if (_index < 0)
        return;
    if (_state == State::Playing || _state == State::Loading)
    {
        _stream->pause();
        setState(State::Paused);
    }
    else
        play();
}

void MusicPlayer::select(int index)
{
    if (index < 0 || index >= _tracks.size())
        return;
    if (index == _loaded)
    {
        seek(0);
        if (_state == State::Playing)
            return;
    }
    _index = index;
    setPosition(0);
    emit trackChanged();
    play();
}

int MusicPlayer::adjacent(int direction) const
{
    const int count = _tracks.size();
    if (count < 2)
        return _index;
    if (_mode == Mode::Shuffle)
        direction = QRandomGenerator::global()->bounded(1, count);
    return (_index + direction + count) % count;
}

void MusicPlayer::next()
{
    select(adjacent(1));
}

void MusicPlayer::previous()
{
    if (_position > 3)
        seek(0);
    else
        select(adjacent(-1));
}

void MusicPlayer::cycleMode()
{
    _mode = _mode == Mode::Sequence ? Mode::RepeatOne : _mode == Mode::RepeatOne ? Mode::Shuffle : Mode::Sequence;
    emit modeChanged();
}

void MusicPlayer::seek(int seconds)
{
    setPosition(seconds);
    if (_loaded >= 0 && _loaded == _index)
        _stream->seek(seconds * 1000LL);
}

void MusicPlayer::setVolume(int percent)
{
    if (percent == _volume)
        return;
    if (_volume)
        _audible = _volume;
    _volume = percent;
    if (_stream)
        _stream->setVolume(double(percent) / UiMetrics::Music::MaxVolume);
    emit volumeChanged(percent);
}

void MusicPlayer::toggleMute()
{
    setVolume(_volume ? 0 : _audible);
}
