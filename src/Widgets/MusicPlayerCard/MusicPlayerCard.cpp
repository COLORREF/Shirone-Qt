#include "MusicPlayerCard.h"
#include "Core/AppResources/AppResources.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "ImageProcessing/ImageScaler.h"
#include "Widgets/CardControls/CardButton.h"
#include <QEvent>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QSlider>
#include <QVBoxLayout>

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
    TrackLabel(const QString &text, int pixels, QFont::Weight weight, ColorRole role, QWidget *parent) :
        QWidget(parent),
        _text(text),
        _role(role)
    {
        setFont(UiFont::make(pixels, weight));
        setFixedHeight(pixels == 14 ? 20 : 18);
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

class MusicSlider : public QSlider
{
public:
    MusicSlider(bool volume, QWidget *parent) :
        QSlider(Qt::Horizontal, parent),
        _volume(volume)
    {
        setFixedHeight(20);
        setMinimumWidth(0);
        if (volume)
            setFixedWidth(52);
        setCursor(Qt::PointingHandCursor);
        connect(&Palette::instance(), &Palette::appColorChange, this, &MusicSlider::updateColors);
        updateColors();
    }

private:
    void updateColors()
    {
        const auto &colors = Palette::instance();
        const int handle = _volume ? 8 : 12;
        setStyleSheet(QString("QSlider::groove:horizontal {height:4px; border-radius:2px; background:%1;}"
                              "QSlider::sub-page:horizontal {background:%2; border-radius:2px;}"
                              "QSlider::handle:horizontal {width:%3px; height:%3px; margin:-%4px 0; "
                              "border-radius:%5px; background:%2; border:1px solid %6;}"
                              "QSlider::handle:horizontal:hover {border:1px solid %2;}"
                              "QSlider:focus {border:1px solid %2; border-radius:8px;}")
                          .arg(colors[ColorRole::SurfaceContainerHighest].name(), colors[ColorRole::Primary].name())
                          .arg(handle)
                          .arg((handle - 4) / 2)
                          .arg(handle / 2)
                          .arg(colors[ColorRole::SurfaceContainerLowest].name()));
    }

    bool _volume;
};

MusicPlayerCard::MusicPlayerCard(QWidget *parent) :
    SidebarCard(QStringLiteral("音乐播放器"), parent),
    _cover(new QLabel(this))
{
    contentLayout->setSpacing(12);
    auto *trackRow = new QHBoxLayout;
    trackRow->setSpacing(12);
    _cover->setFixedSize(52, 52);
    _cover->setAccessibleName(QStringLiteral("音乐封面"));
    _cover->setObjectName(QStringLiteral("musicCover"));
    trackRow->addWidget(_cover, 0, Qt::AlignVCenter);
    auto *details = new QVBoxLayout;
    details->setSpacing(2);
    _titleLabel = new TrackLabel(QString(), 14, QFont::Medium, ColorRole::OnSurface, this);
    _artistLabel = new TrackLabel(QString(), 12, QFont::Normal, ColorRole::OnSurfaceVariant, this);
    details->addWidget(_titleLabel);
    details->addWidget(_artistLabel);
    auto *submeta = new QHBoxLayout;
    submeta->setSpacing(4);
    _timeLabel = new QLabel(this);
    _timeLabel->setFont(UiFont::make(12));
    submeta->addWidget(_timeLabel);
    submeta->addStretch();
    _muteButton = new CardButton(SvgIcon::Kind::Volume, QStringLiteral("静音"), CardButton::Style::Plain, 20, this);
    _volume = new MusicSlider(true, this);
    _volume->setRange(0, 100);
    _volume->setValue(70);
    _volume->setAccessibleName(QStringLiteral("音量"));
    submeta->addWidget(_muteButton);
    submeta->addWidget(_volume);
    details->addLayout(submeta);
    trackRow->addLayout(details, 1);
    contentLayout->addLayout(trackRow);
    _progress = new MusicSlider(false, this);
    _progress->setAccessibleName(QStringLiteral("播放进度"));
    contentLayout->addWidget(_progress);
    auto *controls = new QHBoxLayout;
    controls->setContentsMargins(4, 0, 4, 0);
    controls->setSpacing(0);
    auto *mode = new CardButton(SvgIcon::Kind::Repeat, QStringLiteral("播放模式"), CardButton::Style::Plain, 32, this);
    auto *previous =
        new CardButton(SvgIcon::Kind::Previous, QStringLiteral("上一首"), CardButton::Style::Plain, 40, this);
    _playButton = new CardButton(SvgIcon::Kind::Play, QStringLiteral("播放"), CardButton::Style::Filled, 56, this);
    auto *next = new CardButton(SvgIcon::Kind::Next, QStringLiteral("下一首"), CardButton::Style::Plain, 40, this);
    auto *playlist =
        new CardButton(SvgIcon::Kind::Playlist, QStringLiteral("播放列表"), CardButton::Style::Plain, 32, this);
    const QList<CardButton *> buttons = {mode, previous, _playButton, next, playlist};
    for (int index = 0; index < buttons.size(); ++index)
    {
        if (index)
            controls->addStretch();
        controls->addWidget(buttons[index]);
    }
    _controls = buttons;
    contentLayout->addLayout(controls);
    _playButton->setCheckable(true);
    mode->setCheckable(true);
    // TODO: 仅预览播放/暂停、音量和进度状态，正式媒体播放由后续模块接入。
    connect(_playButton, &QAbstractButton::toggled, this, [this](bool checked) {
        _playButton->setIconKind(checked ? SvgIcon::Kind::Pause : SvgIcon::Kind::Play);
        _playButton->setAccessibleName(checked ? QStringLiteral("暂停") : QStringLiteral("播放"));
        _playButton->setToolTip(_playButton->accessibleName());
    });
    connect(_progress, &QSlider::valueChanged, this, [this](int value) { updateTimeLabel(value); });
    connect(_muteButton, &QAbstractButton::clicked, this, [this] { _volume->setValue(_volume->value() ? 0 : 70); });
    connect(_volume, &QSlider::valueChanged, this, [this](int value) {
        _muteButton->setIconKind(value ? SvgIcon::Kind::Volume : SvgIcon::Kind::Muted);
        _muteButton->setAccessibleName(value ? QStringLiteral("静音") : QStringLiteral("取消静音"));
        _muteButton->setToolTip(_muteButton->accessibleName());
    });
    const auto recolor = [this] {
        QPalette palette = _timeLabel->palette();
        palette.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurfaceVariant]);
        _timeLabel->setPalette(palette);
        rebuildCover();
    };
    connect(&Palette::instance(), &Palette::appColorChange, this, recolor);
    recolor();
    const auto &resources = AppResources::instance();
    connect(&resources, &AppResources::pixmapReady, this, &MusicPlayerCard::onPixmapReady);
    const auto &music = resources.home().music;
    const Home::MusicTrack *selected = nullptr;
    if (music.enabled)
    {
        for (const auto &track: music.tracks)
            if (track.id == music.defaultTrackId)
            {
                selected = &track;
                break;
            }
        if (!selected && !music.tracks.isEmpty())
            selected = &music.tracks.first();
    }
    if (selected)
        setTrack({selected->title, selected->artist, selected->durationSeconds, QUrl(selected->coverUrl)});
    else
        setTrack(MusicTrack{});
    setVolumePercent(qBound(0, qRound(music.defaultVolume * 100.0), 100));
    if (!music.enabled)
        hide();
}

void MusicPlayerCard::setTrack(const MusicTrack &track)
{
    _track = track;
    const bool empty = track.title.trimmed().isEmpty();
    _titleLabel->setText(empty ? QStringLiteral("暂无曲目") : track.title);
    _artistLabel->setText(empty ? QString() : track.artist);
    _progress->blockSignals(true);
    _progress->setRange(0, qMax(0, track.durationSeconds));
    _progress->setValue(0);
    _progress->blockSignals(false);
    updateTimeLabel(0);
    // 换曲后回到未播放状态，避免上一首的播放外观残留
    _playButton->setChecked(false);
    updateEnabledState();
    const auto url = empty || track.coverUrl.isEmpty() ? QUrl() : AppResources::instance().resourceUrl(track.coverUrl);
    if (url != _coverUrl)
    {
        _coverUrl = url;
        clearCover();
        if (!url.isEmpty())
            AppResources::instance().requestImage(url, this);
    }
    if (empty)
        clearCover();
}

void MusicPlayerCard::setCover(const QPixmap &cover)
{
    _coverSource = cover;
    rebuildCover();
}

void MusicPlayerCard::clearCover()
{
    _coverSource = QPixmap();
    rebuildCover();
}

void MusicPlayerCard::setVolumePercent(int percent)
{
    _volume->setValue(qBound(0, percent, 100));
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
    const int duration = _track.durationSeconds;
    const QString positionText = duration > 0 ? timeText(qBound(0, position, duration)) : QStringLiteral("0:00");
    _timeLabel->setText(positionText + " / " + timeText(duration));
}

void MusicPlayerCard::updateEnabledState()
{
    const bool empty = _track.title.trimmed().isEmpty();
    for (auto *button: _controls)
        button->setEnabled(!empty);
    _progress->setEnabled(!empty && _track.durationSeconds > 0);
    _muteButton->setEnabled(!empty);
    _volume->setEnabled(!empty);
}

void MusicPlayerCard::rebuildCover()
{
    const qreal dpr = devicePixelRatioF();
    QPixmap result(QSize(qRound(52 * dpr), qRound(52 * dpr)));
    result.setDevicePixelRatio(dpr);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    clip.addEllipse(QRectF(2, 2, 48, 48));
    painter.setClipPath(clip);
    painter.fillRect(QRectF(0, 0, 52, 52), Palette::instance()[ColorRole::SecondaryContainer]);
    if (!_coverSource.isNull())
    {
        const QImage image = ImageScaler::scale(_coverSource.toImage(), QSize(48, 48), dpr);
        painter.drawImage(QRectF(2, 2, 48, 48), image);
    }
    painter.setClipping(false);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(Palette::instance()[ColorRole::OutlineVariant], 1));
    painter.drawEllipse(QRectF(0.5, 0.5, 51, 51));
    painter.end();
    _cover->setPixmap(result);
}

void MusicPlayerCard::onPixmapReady(QObject *requester, const QUrl &url, const QPixmap &image)
{
    if (requester == this && url == _coverUrl)
    {
        // TODO: 空图时在图片区域中央显示重新加载图标，仅左键单击后重新请求，不自动重试。
        setCover(image);
    }
}
