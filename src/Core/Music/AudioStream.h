#pragma once

#include <QObject>
#include <QUrl>
#ifdef Q_OS_WASM
#include <emscripten/val.h>
#else
class QMediaPlayer;
class QAudioOutput;
#endif

// 只负责单个音源。位置与时长用毫秒，状态由媒体后端上报。
class AudioStream final : public QObject
{
    Q_OBJECT
public:
    explicit AudioStream(QObject *parent);
    ~AudioStream() override;
    void load(const QUrl &url);
    void play();
    void pause();
    void seek(qint64 position);
    void setVolume(double volume);

signals:
    void playingChanged(bool playing);
    void positionChanged(qint64 position);
    void durationChanged(qint64 duration);
    void ended();
    void failed();

private:
#ifdef Q_OS_WASM
    emscripten::val _audio;
#else
    QMediaPlayer *_player;
    QAudioOutput *_output;
    qint64 _pendingSeek = 0;
#endif
};
