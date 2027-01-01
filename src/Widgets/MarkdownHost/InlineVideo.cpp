#include "InlineVideo.h"
#include "Widgets/Markdown/MediaControls.h"
#include "Widgets/Markdown/VideoCard.h"
#include <QAudioOutput>
#include <QKeyEvent>
#include <QMediaPlayer>
#include <QMouseEvent>
#include <QPainter>
#include <QSlider>
#include <QVideoFrame>
#include <QVideoSink>
#include <QPaintEvent>
#include <QCloseEvent>

using namespace Markdown;
namespace
{
    using namespace Metrics;
    constexpr int Control = VideoControlSize, Toolbar = Control + Small, SeekSteps = 1000;

    QString timeText(qint64 ms)
    {
        const auto seconds = qMax<qint64>(0, ms / 1000);
        return QStringLiteral("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QChar('0'));
    }

    class SeekBar final : public QSlider
    {
    public:
        SeekBar(const Style &style, QWidget *parent) :
            QSlider(Qt::Horizontal, parent),
            _style(style)
        {
            setRange(0, SeekSteps);
            setAccessibleName(tr("视频进度"));
            setCursor(Qt::PointingHandCursor);
        }

    private:
        void wheelEvent(QWheelEvent *e) override
        {
            e->ignore();
        }
        void mousePressEvent(QMouseEvent *e) override
        {
            if (e->button() != Qt::LeftButton)
                return;
            setSliderDown(true);
            mouseMoveEvent(e);
        }
        void mouseMoveEvent(QMouseEvent *e) override
        {
            if (isSliderDown())
                setSliderPosition(qRound(e->position().x() * maximum() / qMax(1, width())));
        }
        void mouseReleaseEvent(QMouseEvent *) override
        {
            setSliderDown(false);
        }
        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            const int r = hasFocus() ? Small : InlineRadius;
            const int y = height() / 2;
            const int x = r + (width() - 2 * r) * sliderPosition() / maximum();
            p.fillRect(r, y - Bar / 2, width() - 2 * r, Bar, _style.outline);
            p.fillRect(r, y - Bar / 2, x - r, Bar, _style.primary);
            p.setBrush(_style.primary);
            p.drawEllipse(QPoint(x, y), r, r);
        }
        const Style &_style;
    };
} // namespace

InlineVideo::InlineVideo(VideoCard *card, const QUrl &source) :
    QWidget(card),
    _card(card),
    _player(new QMediaPlayer(this)),
    _sink(new QVideoSink(this)),
    _audio(new QAudioOutput(this)),
    _play(new MediaButton(this, card->mediaStyle(), Icon::Play, tr("播放"))),
    _mute(new MediaButton(this, card->mediaStyle(), Icon::Volume, tr("静音"))),
    _expand(new MediaButton(this, card->mediaStyle(), Icon::Fullscreen, tr("全屏"))),
    _close(new MediaButton(this, card->mediaStyle(), Icon::Close, tr("关闭视频"))),
    _seek(new SeekBar(card->mediaStyle(), this))
{
    setObjectName("articleVideo");
    setAttribute(Qt::WA_OpaquePaintEvent);
    setAttribute(Qt::WA_DeleteOnClose);
    setFocusPolicy(Qt::StrongFocus);
    card->installEventFilter(this);
    connect(_play, &QAbstractButton::clicked, this, &InlineVideo::togglePlayback);
    connect(_close, &QAbstractButton::clicked, this, &QWidget::close);
    connect(_expand, &QAbstractButton::clicked, this, &InlineVideo::toggleFullscreen);
    connect(_mute, &QAbstractButton::clicked, this, [this] {
        _audio->setMuted(!_audio->isMuted());
        _mute->setAction(_audio->isMuted() ? Icon::Muted : Icon::Volume,
                         _audio->isMuted() ? tr("取消静音") : tr("静音"));
    });
    connect(_player, &QMediaPlayer::playbackStateChanged, this, &InlineVideo::updatePlayback);
    connect(_player, &QMediaPlayer::errorOccurred, this, &InlineVideo::updatePlayback);
    connect(_player, &QMediaPlayer::durationChanged, this, &InlineVideo::updatePlayback);
    connect(_player, &QMediaPlayer::seekableChanged, this, &InlineVideo::updatePlayback);
    connect(_player, &QMediaPlayer::positionChanged, this, [this](qint64 position) {
        if (!_seek->isSliderDown() && _player->duration() > 0)
            _seek->setValue(int(position * SeekSteps / _player->duration()));
        update(_clock);
    });
    connect(_seek, &QSlider::sliderReleased, this,
            [this] { _player->setPosition(_player->duration() * _seek->sliderPosition() / SeekSteps); });
    connect(_seek, &QSlider::actionTriggered, this, [this](int) {
        if (!_seek->isSliderDown())
            _player->setPosition(_player->duration() * _seek->sliderPosition() / SeekSteps);
    });

    // 消费最新帧，交给 QWidget 合并刷新。滚出视口的帧无需在应用层转换为图像。
    connect(_sink, &QVideoSink::videoFrameChanged, this, [this] { update(0, 0, width(), height() - Toolbar); });
    _player->setAudioOutput(_audio);
    _player->setVideoSink(_sink);
    _player->setSource(source);
    updatePlayback();
    fitStage();
    show();
    // 从封面进入播放后，空格和 Esc 应由播放器处理。
    setFocus();
    _player->play();
}

void InlineVideo::updatePlayback()
{
    if (_player->error() != QMediaPlayer::NoError)
        _play->setAction(Icon::Restart, tr("重试播放"));
    else if (_player->isPlaying())
        _play->setAction(Icon::Pause, tr("暂停"));
    else
        _play->setAction(Icon::Play, tr("播放"));
    _seek->setEnabled(_player->duration() > 0 && _player->isSeekable() && _player->error() == QMediaPlayer::NoError);
    update();
}

void InlineVideo::togglePlayback()
{
    if (_player->isPlaying())
        return _player->pause();
    if (_player->error() != QMediaPlayer::NoError)
    {
        const auto url = _player->source();
        _player->setSource({});
        _player->setSource(url);
    }
    _player->play();
}

void InlineVideo::fitStage()
{
    setGeometry(_overlay ? _overlay->rect() : _card->stageRect());
}

void InlineVideo::toggleFullscreen()
{
    if (_overlay)
    {
        _overlay->close();
        return;
    }
    _card->setFocus();
    _overlay = new MediaOverlay(_card);
    _overlay->installEventFilter(this);
    _overlay->open();
    setParent(_overlay);
    fitStage();
    _expand->setAction(Icon::FullscreenExit, tr("退出全屏"));
    show();
    setFocus();
}

bool InlineVideo::eventFilter(QObject *object, QEvent *event)
{
    if (object == _overlay && event->type() == QEvent::Hide && _card)
    {
        _card->setFocus();
        _overlay->removeEventFilter(this);
        _overlay = nullptr;
        setParent(_card);
        _expand->setAction(Icon::Fullscreen, tr("全屏"));
        fitStage();
        show();
    }
    if ((object == _overlay || object == _card) && event->type() == QEvent::Resize)
        fitStage();
    if (object == _card && event->type() == QEvent::Hide)
        close();
    return false;
}

void InlineVideo::resizeEvent(QResizeEvent *)
{
    using namespace Metrics;
    const int y = height() - Toolbar + Bar;
    _play->setGeometry(Bar, y, Control, Control);
    _mute->setGeometry(width() - Bar - Control * 3, y, Control, Control);
    _expand->setGeometry(width() - Bar - Control * 2, y, Control, Control);
    _close->setGeometry(width() - Bar - Control, y, Control, Control);
    const int clockWidth = width() >= 11 * Control ? 3 * Control : 0;
    _clock = QRect(_mute->x() - clockWidth, y, clockWidth, Control);
    _seek->setGeometry(Control + Small, y, qMax(1, _clock.left() - Control - Gap), Control);
}

void InlineVideo::paintEvent(QPaintEvent *event)
{
    QPainter p(this);
    const auto &style = _card->mediaStyle();
    const QRect stage(0, 0, width(), height() - Toolbar);
    p.setFont(style.font);
    if (event->rect().intersects(stage))
    {
        auto frame = _sink->videoFrame();
        p.fillRect(stage, Qt::black);
        if (_player->error() != QMediaPlayer::NoError || !frame.isValid())
        {
            p.setPen(Qt::white);
            p.drawText(stage, Qt::AlignCenter | Qt::TextWordWrap,
                       _player->error() != QMediaPlayer::NoError ? tr("播放失败，请重试或打开来源")
                                                                 : tr("正在加载视频…"));
        }
#ifdef Q_OS_WASM
        // Qt Widgets 的栅格画布可直接绘制 RGBA 数据，省去上传纹理后再读回。
        else if (frame.pixelFormat() == QVideoFrameFormat::Format_RGBA8888 && frame.map(QVideoFrame::ReadOnly))
        {
            const QImage image(static_cast<const QVideoFrame &>(frame).bits(0), frame.width(), frame.height(),
                               frame.bytesPerLine(0), QImage::Format_RGBA8888);
            QRect target(QPoint(), frame.size().scaled(stage.size(), Qt::KeepAspectRatio));
            target.moveCenter(stage.center());
            p.drawImage(target, image);
            frame.unmap();
        }
#endif
        else
            frame.paint(&p, stage, {});
    }
    p.fillRect(0, stage.height(), width(), Toolbar, style.container);
    p.setPen(style.text);
    p.drawText(_clock, Qt::AlignCenter, timeText(_player->position()) + " / " + timeText(_player->duration()));
}

void InlineVideo::closeEvent(QCloseEvent *event)
{
    if (_card && _card->isVisible() && (hasFocus() || isAncestorOf(focusWidget())))
        _card->setFocus();
    _player->stop();
    if (_overlay)
    {
        _overlay->removeEventFilter(this);
        _overlay->close();
    }
    event->accept();
}

void InlineVideo::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && event->position().y() < height() - Toolbar)
        togglePlayback();
}

void InlineVideo::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Space)
        togglePlayback();
    else if (event->key() == Qt::Key_Escape)
    {
        if (_overlay)
            toggleFullscreen();
        else
            close();
    }
    else
        QWidget::keyPressEvent(event);
}
