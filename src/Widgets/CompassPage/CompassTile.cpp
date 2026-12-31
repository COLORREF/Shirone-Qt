#include "CompassTile.h"
#include "Core/AppResources/AppResources.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/CardControls/CardText.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QKeyEvent>
#include <QPainterPath>
#include <QTextBoundaryFinder>
#include <utility>

CompassTile::CompassTile(const Home::CompassEntry &entry, int rem, QWidget *parent) :
    QAbstractButton(parent),
    _rem(rem),
    _icon(entry.imageUrl.isEmpty() ? entry.icon : SvgIcon::Kind::Count),
    _note(entry.note),
    _imageUrl(entry.imageUrl)
{
    if (_note.isEmpty())
        _note = entry.host.startsWith("www.") ? entry.host.mid(4) : entry.host;
    QTextBoundaryFinder initial(QTextBoundaryFinder::Grapheme, entry.label);
    _initial = entry.label.left(initial.toNextBoundary()).toUpper();
    setObjectName("compassTile");
    setText(entry.label);
    setAccessibleName(entry.label);
    setAccessibleDescription(entry.note.isEmpty() ? entry.host : entry.note + " · " + entry.host);
    setToolTip(entry.url.toDisplayString());
    setFont(UiFont::make(rem, QFont::DemiBold));
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setAttribute(Qt::WA_Hover);
    _reveal.setEasingCurve(QEasingCurve::Linear);
    connect(&_reveal, &UiMotion::valueChanged, this, qOverload<>(&QWidget::update));
    connect(&_hover, &UiMotion::valueChanged, this, qOverload<>(&QWidget::update));
    connect(&Palette::instance(), &Palette::appColorChange, this, qOverload<>(&QWidget::update));
}

void CompassTile::reveal(int index)
{
    // 每组依次入场，延迟合并到同一个时间轴，连续输入时不会遗留延时回调。
    const int delay = qMin(index, 7) * 45;
    _reveal.setDuration(delay + UiMetrics::Motion::MediumMs);
    _reveal.play(-qreal(delay) / UiMetrics::Motion::MediumMs, 1.);
}

bool CompassTile::event(QEvent *event)
{
    const bool handled = QAbstractButton::event(event);
    const auto type = event->type();
    if (type == QEvent::Enter || type == QEvent::Leave || type == QEvent::FocusIn || type == QEvent::FocusOut)
        _hover.play(_hover.currentValue().toReal(), underMouse() || hasFocus() ? 1. : 0.);
    return handled;
}

void CompassTile::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        return click();
    QAbstractButton::keyPressEvent(event);
}

void CompassTile::requestImage()
{
    auto &resources = AppResources::instance();
    auto *request = new QObject(this);
    connect(&resources, &AppResources::imageReady, request,
            [this, request](QObject *owner, const QUrl &, const QImage &image) {
                if (owner == request)
                {
                    request->deleteLater();
                    _image.setSource(image);
                    update();
                }
            });
    resources.requestImage(QUrl(std::exchange(_imageUrl, QString())), request, false);
}

void CompassTile::paintIcon(QPainter &p, const QRect &box) const
{
    const auto &colors = Palette::instance();
    const auto ink = colors[ColorRole::OnSecondaryContainer];
    const qreal radius = 12 + _hover.currentValue().toReal() * (box.width() / 2. - 12);
    p.setPen(Qt::NoPen);
    p.setBrush(colors[ColorRole::SecondaryContainer]);
    p.drawRoundedRect(box, radius, radius);
    if (_image.hasSource())
    {
        const auto &pixmap = _image.pixmap();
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

void CompassTile::paintEvent(QPaintEvent *)
{
    if (!_imageUrl.isEmpty())
        requestImage();
    const qreal t = qMax(0., _reveal.currentValue().toReal());
    if (!t)
        return;
    const auto &colors = Palette::instance();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal progress = _hover.easingCurve().valueForProgress(t);
    p.setOpacity(progress);
    p.translate(0, (1 - progress) * _rem / 4);
    const bool highlighted = underMouse() || hasFocus();
    const int stroke = hasFocus() ? UiMetrics::Button::FocusWidth : 1;
    const qreal d = stroke / 2.;
    const auto bounds = QRectF(rect()).adjusted(d, d, -d, -d);
    p.setPen(QPen(colors[highlighted ? ColorRole::Primary : ColorRole::OutlineVariant], stroke));
    p.setBrush(colors[ColorRole::CardBg]);
    p.drawRoundedRect(bounds, _rem, _rem);
    if (highlighted || isDown())
    {
        auto layer = colors[ColorRole::Primary];
        layer.setAlphaF(isDown() ? UiMetrics::Button::PressedOpacity : UiMetrics::Button::HoverOpacity);
        p.setBrush(layer);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(bounds, _rem, _rem);
    }
    const int imageSide = qRound(2.75 * _rem) - 16;
    _image.rebuild({imageSide, imageSide}, devicePixelRatioF(), ImageScaler::Fit::Contain);
    layoutContent(width(), &p);
}
