#include "CompassTile.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/CardControls/CardText.h"
#include "Widgets/CardControls/PreviewImage.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QPainterPath>
#include <QTextBoundaryFinder>

CompassTile::CompassTile(const Home::CompassEntry &entry, int rem, QWidget *parent) :
    GridTile(entry.label, rem, parent),
    _icon(entry.imageUrl.isEmpty() ? entry.icon : SvgIcon::Kind::Count),
    _note(entry.note),
    _image(this, entry.imageUrl, PreviewImageSide)
{
    if (_note.isEmpty())
        _note = entry.host.startsWith("www.") ? entry.host.mid(4) : entry.host;
    QTextBoundaryFinder initial(QTextBoundaryFinder::Grapheme, entry.label);
    _initial = entry.label.left(initial.toNextBoundary()).toUpper();
    setObjectName("compassTile");
    setAccessibleDescription(entry.note.isEmpty() ? entry.host : entry.note + " · " + entry.host);
    setToolTip(entry.url.toDisplayString());
    setFont(UiFont::make(rem, QFont::DemiBold));
}

void CompassTile::paintIcon(QPainter &p, const QRect &box) const
{
    const auto &colors = Palette::instance();
    const auto ink = colors[ColorRole::OnSecondaryContainer];
    const qreal radius = 12 + hover() * (box.width() / 2. - 12);
    p.setPen(Qt::NoPen);
    p.setBrush(colors[ColorRole::SecondaryContainer]);
    p.drawRoundedRect(box, radius, radius);
    const int side = box.width() - 16;
    const auto &pixmap = _image.pixmap({side, side}, devicePixelRatioF(), ImageScaler::Fit::Contain);
    if (!pixmap.isNull())
    {
        QRectF target(QPointF(), pixmap.deviceIndependentSize());
        target.moveCenter(QRectF(box).center());
        QPainterPath clip;
        clip.addRoundedRect(target, 8, 8);
        p.save();
        p.setClipPath(clip);
        p.drawPixmap(target, pixmap, QRectF(pixmap.rect()));
        p.restore();
    }
    else if (_icon != SvgIcon::Kind::Count)
    {
        const int inset = (box.width() - 3 * _rem / 2) / 2;
        SvgIcon::paint(p, _icon, box.adjusted(inset, inset, -inset, -inset), ink);
    }
    else
    {
        p.setPen(ink);
        p.drawText(box, Qt::AlignCenter, _initial);
    }
}

int CompassTile::heightForWidth(int width) const
{
    return layoutContent(width, nullptr);
}

int CompassTile::layoutContent(int width, QPainter *painter) const
{
    const int pad = 13, side = qRound(2.75 * _rem), w = qMax(1, width - 2 * pad);
    const CardText title(text(), w, font(), 3 * _rem / 2);
    const CardText note(_note, w, UiFont::make(qRound(.75 * _rem)), _rem);
    const int titleY = pad + side + 12, noteY = titleY + title.height() + 4;
    if (painter)
    {
        const auto &colors = Palette::instance();
        const auto muted = colors[ColorRole::OnSurfaceVariant];
        paintIcon(*painter, QRect(pad, pad, side, side));
        SvgIcon::paint(*painter, SvgIcon::Kind::Outward, QRect(width - pad - _rem, pad, _rem, _rem), muted);
        title.draw(*painter, QRect(pad, titleY, w, 0), colors[ColorRole::OnSurface]);
        note.draw(*painter, QRect(pad, noteY, w, 0), muted);
    }
    return noteY + note.height() + pad;
}

void CompassTile::paintContent(QPainter &p)
{
    layoutContent(width(), &p);
}
