#include "FriendCard.h"
#include "Core/AppResources/AppResources.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTextBoundaryFinder>
#include <QTextLayout>

namespace
{
    // 标题、域名和标签允许长词换行。简介仅显示两行，末行省略超长内容。
    struct Text
    {
        QFont font;
        int step;
        QStringList lines;

        Text(const QString &value, int width, const QFont &face, int lineHeight, int limit = 0) :
            font(face),
            step(qMax(lineHeight, QFontMetrics(font).height()))
        {
            if (value.isEmpty())
                return;
            QTextLayout layout(value, font);
            QTextOption option;
            option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
            layout.setTextOption(option);
            layout.beginLayout();
            for (auto line = layout.createLine(); line.isValid(); line = layout.createLine())
            {
                line.setLineWidth(width);
                if (lines.size() + 1 == limit)
                {
                    lines.append(QFontMetrics(font).elidedText(value.mid(line.textStart()), Qt::ElideRight, width));
                    break;
                }
                lines.append(value.mid(line.textStart(), line.textLength()).trimmed());
            }
            layout.endLayout();
        }

        int height() const
        {
            return int(lines.size()) * step;
        }

        void draw(QPainter &p, QRect area, QColor color) const
        {
            p.setFont(font);
            p.setPen(color);
            area.setHeight(step);
            for (const auto &line: lines)
            {
                p.drawText(area, Qt::AlignVCenter, line);
                area.translate(0, step);
            }
        }
    };
} // namespace

FriendCard::FriendCard(const Home::Friend &item, int rem, QWidget *parent) :
    QAbstractButton(parent),
    _rem(rem),
    _item(item)
{
    setText(item.title);
    setAccessibleName(item.title);
    setAccessibleDescription(item.host + " " + item.description + " " + item.tags.join(' '));
    setToolTip(item.url.toDisplayString());
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setAttribute(Qt::WA_Hover);
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
    connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
}

void FriendCard::showEvent(QShowEvent *event)
{
    QAbstractButton::showEvent(event);
    if (_item.avatarUrl.isEmpty())
        return;
    auto &resources = AppResources::instance();
    connect(&resources, &AppResources::imageReady, this, [this](QObject *owner, const QUrl &, const QImage &image) {
        if (owner == this)
        {
            _avatar.setSource(image);
            update();
        }
    });
    resources.requestImage(QUrl(_item.avatarUrl), this, false);
    _item.avatarUrl.clear();
}

void FriendCard::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        return click();
    QAbstractButton::keyPressEvent(event);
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
    const Text title(_item.title, info, UiFont::make(px(22), QFont::DemiBold), px(28));
    const Text host(_item.host, info, UiFont::make(px(12)), px(16));
    const Text desc(_item.description, body, UiFont::make(px(14)), px(21), 2);
    const Text tags(_item.tags.isEmpty() ? QString() : "#" + _item.tags.join("  #"), body,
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
    if (_avatar.hasSource())
        p.drawPixmap(face, _avatar.pixmap());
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

void FriendCard::paintEvent(QPaintEvent *)
{
    const auto &colors = Palette::instance();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const int stroke = hasFocus() ? UiMetrics::Button::FocusWidth : 1;
    const qreal inset = stroke / 2.;
    const auto bounds = QRectF(rect()).adjusted(inset, inset, -inset, -inset);
    p.setPen(QPen(colors[hasFocus() ? ColorRole::Primary : ColorRole::OutlineVariant], stroke));
    p.setBrush(colors[ColorRole::CardBg]);
    p.drawRoundedRect(bounds, _rem, _rem);
    if (isDown() || underMouse() || hasFocus())
    {
        auto layer = colors[ColorRole::Primary];
        layer.setAlphaF(isDown() ? UiMetrics::Button::PressedOpacity : UiMetrics::Button::HoverOpacity);
        p.setBrush(layer);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(bounds, _rem, _rem);
    }
    _avatar.rebuild({3 * _rem, 3 * _rem}, devicePixelRatioF());
    layoutContent(width(), &p);
}
