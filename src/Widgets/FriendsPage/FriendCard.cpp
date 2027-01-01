#include "FriendCard.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/CardControls/CardText.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QPainter>
#include <QPainterPath>
#include <QTextBoundaryFinder>

FriendCard::FriendCard(const Home::Friend &item, int rem, QWidget *parent) :
    TileButton(item.title, rem, parent),
    _item(item),
    _avatar(this, item.avatarUrl)
{
    setAccessibleDescription(item.host + " " + item.description + " " + item.tags.join(' '));
    setToolTip(item.url.toDisplayString());
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
}

QSize FriendCard::sizeHint() const
{
    const int width = 17 * _rem;
    return {width, heightForWidth(width)};
}

int FriendCard::heightForWidth(int width) const
{
    return layoutContent(width, nullptr);
}

int FriendCard::layoutContent(int width, QPainter *painter) const
{
    const auto px = [this](int n) { return qRound(qreal(n) * _rem / UiMetrics::Viewport::NormalRem); };
    const int pad = _rem, gap = px(12), side = px(48), arrow = px(20);
    const int body = qMax(1, width - 2 * pad), info = qMax(1, body - side - 2 * gap - arrow);
    const CardText title(_item.title, info, UiFont::make(px(22), QFont::DemiBold), px(28));
    const CardText host(_item.host, info, UiFont::make(px(12)), px(16));
    const CardText desc(_item.description, body, UiFont::make(px(14)), px(21), 2);
    const CardText tags(_item.tags.isEmpty() ? QString() : "#" + _item.tags.join("  #"), body,
                        UiFont::make(px(12), QFont::Medium), px(16));
    const int infoHeight = title.height() + px(4) + host.height(), header = qMax(side, infoHeight);
    const int total =
        2 * pad + header + (desc.height() ? gap + desc.height() : 0) + (tags.height() ? gap + tags.height() : 0);
    if (!painter)
        return total;

    auto &p = *painter;
    const auto &colors = Palette::instance();
    const auto muted = colors[ColorRole::OnSurfaceVariant];
    const bool active = underMouse() || hasFocus() || isDown();
    const QRect face(pad, pad + (header - side) / 2, side, side);
    p.save();
    QPainterPath circle;
    circle.addEllipse(face);
    p.setClipPath(circle);
    const auto &avatar = _avatar.pixmap(face.size(), devicePixelRatioF());
    if (!avatar.isNull())
        p.drawPixmap(face, avatar);
    else
    {
        p.fillRect(face, colors[ColorRole::PrimaryContainer]);
        p.setPen(colors[ColorRole::OnPrimaryContainer]);
        p.setFont(title.font);
        QTextBoundaryFinder initial(QTextBoundaryFinder::Grapheme, _item.title);
        p.drawText(face, Qt::AlignCenter, _item.title.left(initial.toNextBoundary()));
    }
    p.restore();

    QRect area(pad + side + gap, pad + (header - infoHeight) / 2, info, 0);
    title.draw(p, area, colors[active ? ColorRole::Primary : ColorRole::OnSurface]);
    host.draw(p, area.translated(0, title.height() + px(4)), muted);
    SvgIcon::paint(p, SvgIcon::Kind::Outward, QRect(width - pad - arrow, pad + (header - arrow) / 2, arrow, arrow),
                   active ? colors[ColorRole::Primary] : muted);
    desc.draw(p, QRect(pad, pad + header + gap, body, 0), muted);
    tags.draw(p, QRect(pad, height() - pad - tags.height(), body, 0), muted);
    return total;
}

void FriendCard::paintContent(QPainter &p)
{
    layoutContent(width(), &p);
}
