#include "AudioStream.h"

#ifndef Q_OS_WASM
#include <QAudioOutput>
#include <QMediaPlayer>

AudioStream::AudioStream(QObject *parent) :
    QObject(parent),
    _player(new QMediaPlayer(this)),
    _output(new QAudioOutput(this))
{
    _player->setAudioOutput(_output);
    connect(_player, &QMediaPlayer::positionChanged, this, &AudioStream::positionChanged);
    connect(_player, &QMediaPlayer::durationChanged, this, &AudioStream::durationChanged);
    connect(_player, &QMediaPlayer::playingChanged, this, &AudioStream::playingChanged);
    connect(_player, &QMediaPlayer::errorOccurred, this, &AudioStream::failed);
    connect(_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        // seekableChanged 可能在 LoadingMedia 阶段触发，Qt 此时会忽略 setPosition。
        if (status == QMediaPlayer::LoadedMedia && _pendingSeek)
            seek(_pendingSeek);
        else if (status == QMediaPlayer::EndOfMedia)
            emit ended();
    });
}

AudioStream::~AudioStream() = default;

void AudioStream::load(const QUrl &url)
{
    _pendingSeek = 0;
    if (_player->mediaStatus() == QMediaPlayer::InvalidMedia)
        _player->setSource({});
    _player->setSource(url);
}

void AudioStream::play()
{
    _player->play();
}

void AudioStream::pause()
{
    _player->pause();
}

void AudioStream::seek(qint64 position)
{
    if (_player->mediaStatus() == QMediaPlayer::LoadingMedia)
    {
        _pendingSeek = position;
        return;
    }
    _pendingSeek = 0;
    _player->setPosition(position);
}

void AudioStream::setVolume(double volume)
{
    _output->setVolume(float(volume));
}

#else
#include <emscripten.h>
using emscripten::EM_VAL;
using emscripten::val;

// Qt 6.12 的 WASM 纯音频后端不支持定位。保留同一个浏览器播放器，让换曲延续用户的播放授权。
extern "C" EMSCRIPTEN_KEEPALIVE void musicPlaying(AudioStream *stream, bool playing)
{
    emit stream->playingChanged(playing);
}

extern "C" EMSCRIPTEN_KEEPALIVE void musicTime(AudioStream *stream, double seconds)
{
    emit stream->positionChanged(qRound64(seconds * 1000));
}

extern "C" EMSCRIPTEN_KEEPALIVE void musicDuration(AudioStream *stream, double seconds)
{
    emit stream->durationChanged(qRound64(seconds * 1000));
}

extern "C" EMSCRIPTEN_KEEPALIVE void musicEnded(AudioStream *stream)
{
    emit stream->ended();
}

extern "C" EMSCRIPTEN_KEEPALIVE void musicFailed(AudioStream *stream)
{
    emit stream->failed();
}

// clang-format off
EM_JS(void, bindMusic, (EM_VAL handle, AudioStream *stream), {
    const audio = Emval.toValue(handle);
    audio.id = 'sidebarMusic';
    audio.onplaying = () => _musicPlaying(stream, 1);
    audio.onpause = () => _musicPlaying(stream, 0);
    audio.ontimeupdate = () => _musicTime(stream, audio.currentTime);
    audio.ondurationchange = () => {
        if (Number.isFinite(audio.duration)) _musicDuration(stream, audio.duration);
    };
    audio.onended = () => _musicEnded(stream);
    audio.onerror = () => _musicFailed(stream);
    document.body.appendChild(audio);
});

EM_JS(void, playMusic, (EM_VAL handle), {
    const audio = Emval.toValue(handle);
    audio.play().catch(error => {
        if (error.name !== 'AbortError' && audio.onerror && !audio.error) audio.onerror();
    });
});

EM_JS(void, releaseMusic, (EM_VAL handle), {
    const audio = Emval.toValue(handle);
    audio.onplaying = audio.onpause = audio.ontimeupdate = audio.ondurationchange = audio.onended = audio.onerror = null;
    audio.pause();
    audio.removeAttribute('src');
    audio.load();
    audio.remove();
});
// clang-format on

AudioStream::AudioStream(QObject *parent) :
    QObject(parent),
    _audio(val::global("Audio").new_())
{
    bindMusic(_audio.as_handle(), this);
}

AudioStream::~AudioStream()
{
    releaseMusic(_audio.as_handle());
}

void AudioStream::load(const QUrl &url)
{
    _audio.set("src", url.toEncoded().toStdString());
}

void AudioStream::play()
{
    playMusic(_audio.as_handle());
}

void AudioStream::pause()
{
    _audio.call<void>("pause");
}

void AudioStream::seek(qint64 position)
{
    _audio.set("currentTime", position / 1000.);
}

void AudioStream::setVolume(double volume)
{
    _audio.set("volume", volume);
}
#endif
