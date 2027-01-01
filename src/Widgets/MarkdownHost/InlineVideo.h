#pragma once
#include <QWidget>
#include <QPointer>

class QMediaPlayer;
class QVideoSink;
class QAudioOutput;
class QSlider;

namespace Markdown
{
    class MediaButton;
    class VideoCard;
    class MediaOverlay;
} // namespace Markdown

// 直链视频由正文中的普通 QWidget 显示，滚动和裁剪沿用文章视图。
class InlineVideo final : public QWidget
{
public:
    InlineVideo(Markdown::VideoCard *card, const QUrl &source);

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void closeEvent(QCloseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    void togglePlayback();
    void toggleFullscreen();
    void updatePlayback();
    void fitStage();
    QPointer<Markdown::VideoCard> _card;
    Markdown::MediaOverlay *_overlay = nullptr;
    QMediaPlayer *_player;
    QVideoSink *_sink;
    QAudioOutput *_audio;
    Markdown::MediaButton *_play, *_mute, *_expand, *_close;
    QSlider *_seek;
    QRect _clock;
};
