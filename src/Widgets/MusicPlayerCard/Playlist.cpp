#include "Playlist.h"
#include "Core/Music/MusicPlayer.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QAbstractButton>
#include <QPainter>
#include <QVBoxLayout>

namespace M = UiMetrics::Music;

namespace
{
    class TrackButton final : public QAbstractButton
    {
    public:
        TrackButton(const Home::MusicTrack &track, QWidget *parent) :
            QAbstractButton(parent),
            _artist(track.artist)
        {
            setText(track.title);
            setAccessibleName(track.title + " " + track.artist);
            setToolTip(accessibleName());
            setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            setFixedHeight(M::PlaylistRow);
            setCursor(Qt::PointingHandCursor);
            setFocusPolicy(Qt::StrongFocus);
            setCheckable(true);
            setAutoExclusive(true);
            connect(&Palette::instance(), &Palette::appColorChange, this, qOverload<>(&QWidget::update));
        }

    private:
        void paintEvent(QPaintEvent *) override
        {
            const auto &colors = Palette::instance();
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            if (isChecked() || underMouse() || hasFocus())
            {
                p.setBrush(colors[isChecked() ? ColorRole::SecondaryContainer : ColorRole::SurfaceContainerHighest]);
                p.drawRoundedRect(rect(), M::Gap, M::Gap);
            }
            const auto ink = colors[isChecked() ? ColorRole::OnSecondaryContainer : ColorRole::OnSurface];
            const int inset = M::Gap;
            const int icon = M::MuteSize;
            const int span = width() - 3 * inset - icon;
            p.setPen(ink);
            p.setFont(UiFont::make(M::TitleFont, M::TitleWeight));
            p.drawText(QRect(inset, 0, span, _artist.isEmpty() ? height() : height() / 2),
                       Qt::AlignLeft | Qt::AlignVCenter, p.fontMetrics().elidedText(text(), Qt::ElideRight, span));
            if (!_artist.isEmpty())
            {
                p.setFont(UiFont::make(M::ArtistFont));
                if (!isChecked())
                    p.setPen(colors[ColorRole::OnSurfaceVariant]);
                p.drawText(QRect(inset, height() / 2, span, height() / 2), Qt::AlignLeft | Qt::AlignVCenter,
                           p.fontMetrics().elidedText(_artist, Qt::ElideRight, span));
            }
            if (isChecked())
                SvgIcon::paint(p, SvgIcon::Kind::Check,
                               QRect(width() - inset - icon, (height() - icon) / 2, icon, icon), ink);
        }
        QString _artist;
    };
} // namespace

Playlist::Playlist(MusicPlayer *player, QWidget *parent) :
    ScrollArea(parent),
    _player(player)
{
    setFrameShape(QFrame::NoFrame);
    setWidgetResizable(true);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *body = new QWidget;
    auto *list = new QVBoxLayout(body);
    list->setContentsMargins(0, 0, 0, 0);
    list->setSpacing(M::DetailGap);
    const auto &tracks = player->tracks();
    for (int i = 0; i < tracks.size(); ++i)
    {
        auto *button = new TrackButton(tracks[i], body);
        list->addWidget(button);
        connect(button, &QAbstractButton::clicked, player, [player, i] { player->select(i); });
    }
    const int rows = qMin(int(tracks.size()), M::PlaylistRows);
    setFixedHeight(rows * M::PlaylistRow + qMax(0, rows - 1) * M::DetailGap);
    setWidget(body);
    body->setAutoFillBackground(false);
    connect(player, &MusicPlayer::trackChanged, this, &Playlist::syncSelection);
}

void Playlist::showEvent(QShowEvent *event)
{
    ScrollArea::showEvent(event);
    syncSelection();
}

void Playlist::syncSelection()
{
    if (!isVisible() || _player->index() < 0)
        return;
    auto *item = widget()->layout()->itemAt(_player->index())->widget();
    static_cast<TrackButton *>(item)->setChecked(true);
    ensureWidgetVisible(item, 0, 0);
}
