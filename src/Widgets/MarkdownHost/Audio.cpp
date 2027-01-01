#include "MarkdownHost.h"
#include "Widgets/Markdown/View.h"
#include <QAudioOutput>
#include <QMediaPlayer>

namespace
{
    using View = Markdown::View;
    using State = View::AudioState;

    // 同一篇正文只保留一个语音播放器，状态随实际播放事件更新。
    class AudioPlayer final : public QObject
    {
    public:
        explicit AudioPlayer(View *view) :
            QObject(view),
            _view(view)
        {
            connect(view, &View::audioRequested, this, &AudioPlayer::toggle);
            connect(view, &View::playbackStopped, this, [this] { reset(); });
        }

    private:
        void reset(State state = State::Paused)
        {
            if (!_player)
                return;
            _player->disconnect(this);
            _player->stop();
            _player->deleteLater();
            _player = nullptr;
            _view->setAudioState(_url, state);
            _url.clear();
        }

        void toggle(const QString &url)
        {
            if (_player && _url == url)
            {
                _player->isPlaying() ? _player->pause() : _player->play();
                return;
            }

            reset();
            _url = url;
            _player = new QMediaPlayer(this);
            _player->setAudioOutput(new QAudioOutput(_player));
            connect(_player, &QMediaPlayer::playingChanged, this,
                    [this](bool playing) { _view->setAudioState(_url, playing ? State::Playing : State::Paused); });
            connect(_player, &QMediaPlayer::errorOccurred, this, [this] { reset(State::Error); });
            connect(_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
                if (status == QMediaPlayer::EndOfMedia)
                    reset();
            });
            _player->setSource(MarkdownHost::mediaUrl(url));
            if (_player)
                _player->play();
        }

        View *_view;
        QMediaPlayer *_player = nullptr;
        QString _url;
    };
} // namespace

void MarkdownHost::bindAudio(Markdown::View *view)
{
    new AudioPlayer(view);
}
