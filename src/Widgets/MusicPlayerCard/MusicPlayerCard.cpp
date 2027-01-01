#include "Core/Defs.h"
#include "MusicPlayerCard.h"
#include "Widgets/ViewportImage.h"
#include "Core/Music/MusicPlayer.h"
#include "Playlist.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "ImageProcessing/ImageScaler.h"
#include "Widgets/CardControls/CardButton.h"
#include "Widgets/CardControls/WavyProgress.h"
#include "Widgets/UiMotion.h"
#include <QEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSlider>
#include <QStyle>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace Metrics = UiMetrics::Music;

namespace
{
    QString timeText(int seconds)
    {
        if (seconds < 0)
            return QStringLiteral("--:--");
        return QString("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QChar('0'));
    }
} // namespace

// 单行省略标签，setText 由卡片数据驱动。
class TrackLabel : public QWidget
{
public:
    TrackLabel(const QString &text, int pixels, int lineHeight, QFont::Weight weight, ColorRole role, QWidget *parent) :
        QWidget(parent),
        _text(text),
        _role(role)
    {
        setFont(UiFont::make(pixels, weight));
        setFixedHeight(lineHeight);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setText(text);
        connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
    }

    void setText(const QString &text)
    {
        _text = text;
        setAccessibleName(text);
        setToolTip(text);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::TextAntialiasing);
        painter.setFont(font());
        painter.setPen(Palette::instance()[_role]);
        painter.drawText(rect(), Qt::AlignVCenter, fontMetrics().elidedText(_text, Qt::ElideRight, width()));
    }

private:
    QString _text;
    ColorRole _role;
};

class VolumeSlider final : public QSlider
{
public:
    explicit VolumeSlider(QWidget *parent) :
        QSlider(Qt::Horizontal, parent)
    {
        setFixedSize(Metrics::VolumeWidth, Metrics::SliderHeight);
        setCursor(Qt::PointingHandCursor);
        connect(&Palette::instance(), &Palette::appColorChange, this, &VolumeSlider::updateColors);
        updateColors();
    }

private:
    void updateColors()
    {
        const auto &colors = Palette::instance();
        const int handle = Metrics::VolumeHandle;
        setStyleSheet(QString("QSlider::groove:horizontal {height:%7px; border-radius:%8px; background:%1;}"
                              "QSlider::sub-page:horizontal {background:%2; border-radius:%8px;}"
                              "QSlider::handle:horizontal {width:%3px; height:%3px; margin:-%4px 0; "
                              "border-radius:%5px; background:%2; border:%9px solid %6;}"
                              "QSlider::handle:horizontal:hover {border:%9px solid %2;}"
                              "QSlider:focus {border:%9px solid %2; border-radius:%10px;}")
                          .arg(colors[ColorRole::SurfaceContainerHighest].name(), colors[ColorRole::Primary].name())
                          .arg(handle)
                          .arg((handle - Metrics::GrooveHeight) / 2)
                          .arg(handle / 2)
                          .arg(colors[ColorRole::SurfaceContainerLowest].name())
                          .arg(Metrics::GrooveHeight)
                          .arg(Metrics::GrooveHeight / 2)
                          .arg(Metrics::SliderBorder)
                          .arg(Metrics::SliderFocusRadius));
    }
};

class MusicProgress final : public QSlider
{
public:
    explicit MusicProgress(QWidget *parent) :
        QSlider(Qt::Horizontal, parent)
    {
        setFixedHeight(Metrics::SliderHeight);
        setCursor(Qt::PointingHandCursor);
        connect(&Palette::instance(), &Palette::appColorChange, this, qOverload<>(&QWidget::update));
        connect(&_amplitude, &UiMotion::valueChanged, this, qOverload<>(&QWidget::update));
    }

    void setPlaying(bool playing)
    {
        const qreal from = _amplitude.currentValue().toReal();
        QEasingCurve easing(QEasingCurve::BezierSpline);
        if (playing)
            easing.addCubicBezierSegment({.2, 0}, {0, 1}, {1, 1});
        else
            easing.addCubicBezierSegment({.3, 0}, {.8, .15}, {1, 1});
        _amplitude.setEasingCurve(easing);
        _amplitude.play(from, playing ? 1. : 0.);
    }

private:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal ratio = maximum() ? qreal(sliderPosition()) / maximum() : 0;
        _wave.paint(p, rect(), ratio, _amplitude.currentValue().toReal(), Metrics::ProgressHandle);
        if (hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange))
        {
            p.setBrush(Qt::NoBrush);
            p.setPen(Palette::instance()[ColorRole::Primary]);
            p.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), Metrics::SliderFocusRadius,
                              Metrics::SliderFocusRadius);
        }
    }

    void seek(int x)
    {
        const int span = width() - Metrics::ProgressHandle - 1;
        setSliderPosition(QStyle::sliderValueFromPosition(0, maximum(), x - Metrics::ProgressHandle / 2, span));
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton)
            return event->ignore();
        setSliderDown(true);
        seek(event->pos().x());
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (isSliderDown())
            seek(event->pos().x());
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && isSliderDown())
        {
            seek(event->pos().x());
            setSliderDown(false);
        }
    }

    WavyProgress _wave{this};
    UiMotion _amplitude{this, 500, UiMetrics::Motion::Emphasized};
};

MusicPlayerCard::MusicPlayerCard(const Home::Music &music, QWidget *parent) :
    SidebarCard(QStringLiteral("音乐播放器"), parent),
    _player(new MusicPlayer(music, this)),
    _cover(new QLabel(this))
{
    contentLayout->setSpacing(Metrics::Gap);
    auto *trackRow = new QHBoxLayout;
    trackRow->setSpacing(Metrics::TrackGap);
    _cover->setFixedSize(Metrics::CoverSize, Metrics::CoverSize);
    _cover->setAccessibleName(QStringLiteral("音乐封面"));
    _cover->setObjectName(QStringLiteral("musicCover"));
    trackRow->addWidget(_cover, 0, Qt::AlignVCenter);
    auto *details = new QVBoxLayout;
    details->setSpacing(Metrics::DetailGap);
    _titleLabel = new TrackLabel(QString(), Metrics::TitleFont, Metrics::TitleHeight, Metrics::TitleWeight,
                                 ColorRole::OnSurface, this);
    _artistLabel = new TrackLabel(QString(), Metrics::ArtistFont, Metrics::ArtistHeight, Metrics::ArtistWeight,
                                  ColorRole::OnSurfaceVariant, this);
    details->addWidget(_titleLabel);
    details->addWidget(_artistLabel);
    auto *submeta = new QHBoxLayout;
    submeta->setSpacing(Metrics::MetadataGap);
    _timeLabel = new QLabel(this);
    _timeLabel->setFont(UiFont::make(Metrics::TimeFont));
    submeta->addWidget(_timeLabel);
    submeta->addStretch();
    auto *mute = new CardButton(SvgIcon::Kind::Volume, QStringLiteral("静音"), CardButton::Style::Plain,
                                Metrics::MuteSize, this);
    auto *volume = new VolumeSlider(this);
    volume->setRange(0, Metrics::MaxVolume);

    volume->setAccessibleName(QStringLiteral("音量"));
    submeta->addWidget(mute);
    submeta->addWidget(volume);
    details->addLayout(submeta);
    trackRow->addLayout(details, 1);
    contentLayout->addLayout(trackRow);
    _progress = new MusicProgress(this);
    _progress->setAccessibleName(QStringLiteral("播放进度"));
    contentLayout->addWidget(_progress);
    auto *controls = new QHBoxLayout;
    controls->setContentsMargins(Metrics::ControlsInset, 0, Metrics::ControlsInset, 0);
    controls->setSpacing(0);
    auto *mode = new CardButton(SvgIcon::Kind::Repeat, QStringLiteral("播放模式"), CardButton::Style::Plain,
                                Metrics::SecondaryButtonSize, this);
    auto *previous = new CardButton(SvgIcon::Kind::Previous, QStringLiteral("上一首"), CardButton::Style::Plain,
                                    Metrics::SkipSize, this);
    _playButton =
        new CardButton(SvgIcon::Kind::Play, QStringLiteral("播放"), CardButton::Style::Filled, Metrics::PlaySize, this);
    auto *next = new CardButton(SvgIcon::Kind::Next, QStringLiteral("下一首"), CardButton::Style::Plain,
                                Metrics::SkipSize, this);
    auto *playlist = new CardButton(SvgIcon::Kind::Playlist, QStringLiteral("播放列表"), CardButton::Style::Plain,
                                    Metrics::SecondaryButtonSize, this);
    const QList<CardButton *> buttons = {mode, previous, _playButton, next, playlist};
    for (int index = 0; index < buttons.size(); ++index)
    {
        if (index)
            controls->addStretch();
        controls->addWidget(buttons[index]);
    }
    contentLayout->addLayout(controls);
    const bool available = _player->index() >= 0;
    for (auto *button: buttons)
        button->setEnabled(available);
    volume->setEnabled(available);
    mute->setEnabled(available);

    _playButton->setCheckable(true);
    connect(_playButton, &QAbstractButton::clicked, _player, &MusicPlayer::toggle);
    connect(previous, &QAbstractButton::clicked, _player, &MusicPlayer::previous);
    connect(next, &QAbstractButton::clicked, _player, &MusicPlayer::next);
    connect(mode, &QAbstractButton::clicked, _player, &MusicPlayer::cycleMode);
    const auto updateMode = [this, mode] {
        using Mode = MusicPlayer::Mode;
        using Icon = SvgIcon::Kind;
        const auto value = _player->mode();
        mode->setIconKind(value == Mode::Sequence    ? Icon::Repeat
                          : value == Mode::RepeatOne ? Icon::RepeatOne
                                                     : Icon::Shuffle);
        const QString label = value == Mode::Sequence    ? tr("顺序播放")
                              : value == Mode::RepeatOne ? tr("单曲循环")
                                                         : tr("随机播放");
        mode->setAccessibleName(label);
        mode->setToolTip(label);
    };
    connect(_player, &MusicPlayer::modeChanged, this, updateMode);
    updateMode();

    auto *list = new Playlist(_player, this);
    list->hide();
    contentLayout->addWidget(list);
    playlist->setCheckable(true);
    connect(playlist, &QAbstractButton::toggled, list, &QWidget::setVisible);

    // 拖动只预览目标时间，松手才定位，播放回调不能反向触发 seek。
    _progress->setTracking(false);
    connect(_progress, &QSlider::sliderMoved, this, &MusicPlayerCard::updateTimeLabel);
    connect(_progress, &QSlider::valueChanged, _player, &MusicPlayer::seek);
    connect(_player, &MusicPlayer::positionChanged, this, [this](int value) {
        if (_progress->isSliderDown())
            return;
        const QSignalBlocker block(_progress);
        _progress->setValue(value);
        updateTimeLabel(value);
    });
    connect(_player, &MusicPlayer::stateChanged, this, &MusicPlayerCard::updatePlayback);
    connect(_player, &MusicPlayer::durationChanged, this, &MusicPlayerCard::updateDuration);
    connect(_player, &MusicPlayer::trackChanged, this, &MusicPlayerCard::updateTrack);

    connect(mute, &QAbstractButton::clicked, _player, &MusicPlayer::toggleMute);
    connect(volume, &QSlider::valueChanged, _player, &MusicPlayer::setVolume);
    const auto updateVolume = [mute, volume](int value) {
        volume->setValue(value);
        mute->setIconKind(value ? SvgIcon::Kind::Volume : SvgIcon::Kind::Muted);
        mute->setAccessibleName(value ? tr("静音") : tr("取消静音"));
        mute->setToolTip(mute->accessibleName());
    };
    connect(_player, &MusicPlayer::volumeChanged, this, updateVolume);
    updateVolume(_player->volume());
    const auto recolor = [this] {
        QPalette palette = _timeLabel->palette();
        palette.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurfaceVariant]);
        _timeLabel->setPalette(palette);
        rebuildCover();
    };
    connect(&Palette::instance(), &Palette::appColorChange, this, recolor);
    recolor();
    _coverRequest = new ViewportImage(
        _cover,
        [this](const QImage &image, const QByteArray &) {
            _coverSource = image;
            rebuildCover();
        },
        [this] {
            _coverSource = {};
            rebuildCover();
        });
    updateTrack();
}

void MusicPlayerCard::updateTrack()
{
    if (_player->index() < 0)
    {
        _titleLabel->setText(tr("暂无可播放曲目"));
        _artistLabel->setText({});
    }
    else
    {
        const auto &track = _player->tracks().at(_player->index());
        _titleLabel->setText(track.title);
        _artistLabel->setText(track.artist);
        _coverRequest->setSource(QUrl(track.coverUrl));
    }
    updateDuration();
    updatePlayback();
}

void MusicPlayerCard::updatePlayback()
{
    using State = MusicPlayer::State;
    const auto state = _player->state();
    const bool active = state == State::Playing || state == State::Loading;
    _playButton->setChecked(active);
    _playButton->setIconKind(active ? SvgIcon::Kind::Pause : SvgIcon::Kind::Play);
    _playButton->setAccessibleName(active ? tr("暂停") : tr("播放"));
    _playButton->setToolTip(state == State::Error ? tr("播放失败，点击重试") : _playButton->accessibleName());
    _progress->setPlaying(state == State::Playing);
    updateTimeLabel(_player->position());
}

void MusicPlayerCard::updateDuration()
{
    const QSignalBlocker block(_progress);
    _progress->setRange(0, qMax(0, _player->duration()));
    _progress->setValue(_player->position());
    _progress->setEnabled(_player->duration() > 0);
    updateTimeLabel(_player->position());
}

bool MusicPlayerCard::event(QEvent *event)
{
    const bool handled = SidebarCard::event(event);
    if (event->type() == QEvent::DevicePixelRatioChange)
        rebuildCover();
    return handled;
}

void MusicPlayerCard::updateTimeLabel(int position)
{
    _timeLabel->setText(_player->state() == MusicPlayer::State::Error
                            ? tr("播放失败")
                            : timeText(position) + " / " + timeText(_player->duration()));
}

void MusicPlayerCard::rebuildCover()
{
    const qreal dpr = devicePixelRatioF();
    QPixmap result(QSize(qRound(Metrics::CoverSize * dpr), qRound(Metrics::CoverSize * dpr)));
    result.setDevicePixelRatio(dpr);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    clip.addEllipse(QRectF(Metrics::CoverInset, Metrics::CoverInset, Metrics::ArtworkSize, Metrics::ArtworkSize));
    painter.setClipPath(clip);
    painter.fillRect(QRectF(0, 0, Metrics::CoverSize, Metrics::CoverSize),
                     Palette::instance()[ColorRole::SecondaryContainer]);
    if (!_coverSource.isNull())
    {
        const QImage image = ImageScaler::scale(_coverSource, QSize(Metrics::ArtworkSize, Metrics::ArtworkSize), dpr);
        painter.drawImage(QRectF(Metrics::CoverInset, Metrics::CoverInset, Metrics::ArtworkSize, Metrics::ArtworkSize),
                          image);
    }
    painter.setClipping(false);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(Palette::instance()[ColorRole::OutlineVariant], Metrics::CoverBorder));
    painter.drawEllipse(QRectF(Metrics::BorderInset, Metrics::BorderInset, Metrics::BorderSize, Metrics::BorderSize));
    painter.end();
    _cover->setPixmap(result);
}
