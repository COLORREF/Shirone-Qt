#include "ArticleAudio.h"
#include "Core/AppResources/AppResources.h"
#include "Widgets/Markdown/View.h"
#ifdef Q_OS_WASM
#include <emscripten.h>
#include <emscripten/val.h>
using emscripten::EM_VAL;
#elif defined(QT_MULTIMEDIA_LIB)
#include <QAudioOutput>
#include <QMediaPlayer>
#endif

namespace
{
    using View = Markdown::View;
    using State = View::AudioState;

    // 每个正文视图只保留一个播放器，切换语音或离开文章时释放旧资源。
    class ArticleAudio final : public QObject
    {
    public:
        explicit ArticleAudio(View *view) :
            QObject(view),
            _view(view)
        {
            connect(view, &View::audioRequested, this, &ArticleAudio::toggle);
            connect(view, &View::playbackStopped, this, [this] { reset(); });
        }
        ~ArticleAudio() override
        {
            release();
        }

        void reset(State state = State::Paused)
        {
            if (_url.isEmpty())
                return;
            release();
            _view->setAudioState(_url, state);
            _url.clear();
            _playing = false;
        }

    private:
        void toggle(const QString &url);
        void release();
        View *_view;
        QString _url;
        bool _playing = false;
#ifdef Q_OS_WASM
        emscripten::val _audio = emscripten::val::undefined();
#elif defined(QT_MULTIMEDIA_LIB)
        QMediaPlayer *_player = nullptr;
#endif
    };

#ifdef Q_OS_WASM
    // clang-format off
    EM_JS(void, playClip, (EM_VAL handle, uintptr_t owner), {
        const audio = Emval.toValue(handle);
        audio.onended = () => _articleClipFinished(owner, 0);
        audio.onerror = () => _articleClipFinished(owner, 1);
        audio.play().catch(error => {
            if (audio.onerror && error.name !== 'AbortError') audio.onerror();
        });
    });
    // clang-format on
#endif

    void ArticleAudio::release()
    {
#ifdef Q_OS_WASM
        if (!_audio.isUndefined())
        {
            _audio.set("onended", emscripten::val::null());
            _audio.set("onerror", emscripten::val::null());
            _audio.call<void>("pause");
            _audio = emscripten::val::undefined();
        }
#elif defined(QT_MULTIMEDIA_LIB)
        if (_player)
        {
            _player->disconnect(this);
            _player->stop();
            _player->deleteLater();
            _player = nullptr;
        }
#endif
    }

    void ArticleAudio::toggle(const QString &url)
    {
        if (_url != url)
        {
            reset();
            _url = url;
            const auto src = AppResources::instance().resourceUrl(QUrl(url.startsWith('/') ? url.mid(1) : url));
#ifdef Q_OS_WASM
            _audio = emscripten::val::global("Audio").new_(src.toEncoded().toStdString());
#elif defined(QT_MULTIMEDIA_LIB)
            _player = new QMediaPlayer(this);
            _player->setAudioOutput(new QAudioOutput(_player));
            connect(_player, &QMediaPlayer::errorOccurred, this, [this] { reset(State::Error); });
            connect(_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
                if (status == QMediaPlayer::EndOfMedia)
                    reset();
            });
            _player->setSource(src);
#else
            _url.clear();
            return emit _view->linkActivated(url);
#endif
        }
        _playing = !_playing;
        _view->setAudioState(url, _playing ? State::Playing : State::Paused);
#ifdef Q_OS_WASM
        if (_playing)
            playClip(_audio.as_handle(), reinterpret_cast<uintptr_t>(this));
        else
            _audio.call<void>("pause");
#elif defined(QT_MULTIMEDIA_LIB)
        if (_player)
            _playing ? _player->play() : _player->pause();
#endif
    }
} // namespace

#ifdef Q_OS_WASM
extern "C" EMSCRIPTEN_KEEPALIVE void articleClipFinished(uintptr_t owner, int error)
{
    reinterpret_cast<ArticleAudio *>(owner)->reset(error ? State::Error : State::Paused);
}
#endif

void bindArticleAudio(Markdown::View *view)
{
    new ArticleAudio(view);
}
