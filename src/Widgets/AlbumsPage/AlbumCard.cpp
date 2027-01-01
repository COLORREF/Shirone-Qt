#include "AlbumCard.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/CardControls/CardFlow.h"
#include "Widgets/CardControls/CardText.h"
#include "Widgets/CardControls/PageHeading.h"
#include "Widgets/CardControls/PreviewImage.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QPainterPath>
#include <QVBoxLayout>

using Icon = SvgIcon::Kind;

namespace
{
    void drawCover(QPainter &p, const CardImage &cover, const QRect &area, int radius, bool card)
    {
        p.save();
        QPainterPath clip;
        clip.addRoundedRect(area.adjusted(0, 0, 0, card ? radius : 0), radius, radius);
        p.setClipPath(clip);
        const auto &image = cover.pixmap(area.size(), p.device()->devicePixelRatioF());
        if (!image.isNull())
            p.drawPixmap(area, image);
        else
        {
            const auto &colors = Palette::instance();
            p.fillRect(area, colors[ColorRole::SurfaceContainerHigh]);
            const int side = qMin(2 * radius, area.height());
            QRect icon(0, 0, side, side);
            icon.moveCenter(area.center());
            SvgIcon::paint(p, Icon::Albums, icon, colors[ColorRole::OnSurfaceVariant]);
        }
        p.restore();
    }

    // 列表与详情共用标签流。用同一套换行规则测量和绘制，窄卡片内的长标签单独省略。
    int facts(const Home::Album &item, int rem, int width, bool detail, QPainter *p)
    {
        const auto face = UiFont::make(qRound(.75 * rem), QFont::Medium);
        const QFontMetrics fm(face);
        const auto &colors = Palette::instance();
        const auto ink = colors[ColorRole::OnSurfaceVariant];
        const int gap = rem / 2, h = qMax(rem, fm.height()), row = h + gap;
        if (p)
            p->setFont(face);
        int x = 0, y = 0;
        auto add = [&](const QString &text, Icon icon, bool tag = false) {
            if (text.isEmpty())
                return;
            const int inset = tag ? gap : 0;
            const int lead = tag ? 0 : detail ? rem + rem / 4 : x ? rem : 0;
            const int natural = qCeil(QFontMetricsF(face).horizontalAdvance(text));
            const int w = qMin(width, natural + lead + 2 * inset);
            if (x && x + w > width)
            {
                y += row + (tag ? gap : 0);
                x = 0;
            }
            if (p)
            {
                const QRect area(x, y, w, tag ? row : h);
                if (tag)
                {
                    p->setPen(Qt::NoPen);
                    p->setBrush(colors[ColorRole::SurfaceContainerHigh]);
                    p->drawRoundedRect(area, gap, gap);
                }
                else if (detail)
                    SvgIcon::paint(*p, icon, QRect(x, y + (h - rem) / 2, rem, rem), colors[ColorRole::Primary]);
                else if (x)
                {
                    p->setPen(colors[ColorRole::Outline]);
                    p->drawText(QRect(x, y, gap, h), Qt::AlignCenter, QStringLiteral("•"));
                }
                const auto box = area.adjusted(inset + (detail || x ? lead : 0), 0, -inset, 0);
                p->setPen(ink);
                p->drawText(box, Qt::AlignVCenter,
                            natural <= box.width() ? text : fm.elidedText(text, Qt::ElideRight, box.width()));
            }
            x += w + (tag ? gap : detail ? rem : gap);
        };
        add(item.date, Icon::Calendar);
        add(item.location, Icon::Location);
        if (detail && !item.isProtected)
            add(QObject::tr("%1 张照片").arg(item.photoCount), Icon::Albums);
        if (x)
            y += h;
        if (!item.tags.isEmpty())
        {
            x = 0;
            if (y)
                y += 3 * rem / 4;
            const int count = detail ? item.tags.size() : qMin(4, int(item.tags.size()));
            for (int i = 0; i < count; ++i)
                add("#" + item.tags[i], Icon::Tag, true);
            y += row;
        }
        return y;
    }

    class AlbumFacts final : public QWidget
    {
    public:
        AlbumFacts(const Home::Album &album, int rem, QWidget *parent) :
            QWidget(parent),
            _album(album),
            _rem(rem)
        {
            setAccessibleName(QStringList{album.date, album.location, album.tags.join(' ')}.join(' '));
        }

    private:
        void resizeEvent(QResizeEvent *) override
        {
            setFixedHeight(facts(_album, _rem, width(), true, nullptr));
        }
        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            facts(_album, _rem, width(), true, &p);
        }
        const Home::Album _album;
        const int _rem;
    };
} // namespace

AlbumCard::AlbumCard(const Home::Album &album, int rem, QWidget *parent) :
    GridTile(album.title, rem, parent),
    _album(album),
    _cover(this, album.coverUrl, PreviewImageSide)
{
    setObjectName("albumCard");
    setAccessibleDescription((album.isProtected ? tr("受保护相册。") : QString()) + album.description);
    setFont(UiFont::make(qRound(1.375 * rem), QFont::Bold));
}

int AlbumCard::heightForWidth(int width) const
{
    return layoutBody(width, nullptr);
}

int AlbumCard::layoutBody(int width, QPainter *p) const
{
    const int pad = _rem, w = qMax(1, width - 2 * pad), arrow = 3 * pad / 2;
    const CardText title(text(), qMax(1, w - 2 * pad), font(), qRound(1.72 * pad));
    const CardText description(_album.description, w, UiFont::make(qRound(.875 * pad)), qRound(1.31 * pad), 2);
    int y = 3 * width / 4 + pad;
    if (p)
    {
        const auto &colors = Palette::instance();
        title.draw(*p, QRect(pad, y, w, 0), colors[ColorRole::OnSurface]);
        p->save();
        p->translate(width - pad + qRound(hover() * pad / 4), y + (title.step - arrow) / 2);
        p->scale(-1, 1);
        SvgIcon::paint(*p, Icon::ArrowBack, QRect(0, 0, arrow, arrow),
                       colors[underMouse() || hasFocus() ? ColorRole::Primary : ColorRole::OnSurfaceVariant]);
        p->restore();
    }
    y += title.height();
    if (description.height())
    {
        y += pad / 2;
        if (p)
            description.draw(*p, QRect(pad, y, w, 0), Palette::instance()[ColorRole::OnSurfaceVariant]);
        y += description.height();
    }
    y += 3 * pad / 4;
    if (p)
        p->translate(pad, y);
    return y + facts(_album, pad, w, false, p) + pad;
}

void AlbumCard::paintContent(QPainter &p)
{
    const int d = hasFocus() ? UiMetrics::Button::FocusWidth : 1;
    const QRect area(d, d, width() - 2 * d, 3 * width() / 4 - d);
    drawCover(p, _cover, area, _rem - d, true);
    if (_album.isProtected)
    {
        const QRect badge(width() - 3 * _rem, _rem, 2 * _rem, 2 * _rem);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 195));
        p.drawEllipse(badge);
        const int inset = _rem / 2;
        SvgIcon::paint(p, Icon::Lock, badge.adjusted(inset, inset, -inset, -inset), Qt::white);
    }
    layoutBody(width(), &p);
}

AlbumHeader::AlbumHeader(const Home::Album &album, int rem, QWidget *parent) :
    QWidget(parent),
    _rem(rem),
    _hasCover(!album.coverUrl.isEmpty()),
    _cover(this, album.coverUrl, PreviewImageSide)
{
    auto *body = new QVBoxLayout(this);
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(3 * rem / 4);
    auto *actions = new CardFlow(this, 0, 0);
    back = actions->addAction(tr("返回相册"), rem, Icon::ArrowBack);
    back->setObjectName("albumBack");
    body->addWidget(actions);
    if (!album.title.isEmpty())
    {
        body->addWidget(new PageHeading(this, rem, Icon::Albums, album.title, album.description));
        body->addWidget(new AlbumFacts(album, rem, this));
    }
    connect(&Palette::instance(), &Palette::appColorChange, this, qOverload<>(&QWidget::update));
}

void AlbumHeader::resizeEvent(QResizeEvent *)
{
    if (!_hasCover)
        return;
    const bool small = width() <= 32 * _rem;
    const int w = small ? 3 * _rem : qMin(14 * _rem, width() * 3 / 10);
    const int h = w * 3 / 4;
    layout()->setContentsMargins(0, 0, small ? 0 : w + 3 * _rem / 2, 0);
    setMinimumHeight(h);
    _area = QRect(width() - w, small ? 0 : (height() - h) / 2, w, h);
}

void AlbumHeader::paintEvent(QPaintEvent *)
{
    if (!_area.isEmpty())
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        drawCover(p, _cover, _area, qMin(_rem, _area.width() / 4), false);
    }
}
