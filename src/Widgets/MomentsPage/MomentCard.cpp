#include "MomentCard.h"
#include "MomentGallery.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/Markdown/View.h"
#include "Widgets/MarkdownHost/MarkdownHost.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QVBoxLayout>

using Icon = SvgIcon::Kind;

MomentCard::MomentCard(const Home::Moment &item, const Home::Profile &profile, ImageRenderCache &avatar,
                       MarkdownHost &host, int rem, QWidget *parent) :
    QWidget(parent),
    _rem(rem),
    _padding(rem == UiMetrics::Viewport::CompactRem ? 16 : 20),
    _name(profile.name),
    _time(item.publishedAt.toString("yyyy-MM-dd HH:mm")),
    _location(item.location),
    _tags(item.tags),
    _pinned(item.pinned),
    _mood(item.mood),
    _avatar(avatar)
{
    setObjectName("moment-" + item.id);
    setAccessibleName((_pinned ? tr("置顶 ") : QString()) + _name + " " + _time);
    for (auto &tag: _tags)
        tag.prepend('#');
    setAccessibleDescription((item.text + " " + _location + " " + _tags.join(' ')).trimmed());
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    setFont(UiFont::make(qRound(.75 * rem)));
    connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
    auto *body = new QVBoxLayout(this);
    body->setSizeConstraints(QLayout::SetDefaultConstraint, QLayout::SetFixedSize);
    body->setSpacing(16);
    if (!item.blocks.isEmpty())
    {
        auto *view = new Markdown::View(this);
        body->addWidget(view);
        const auto refresh = [view] {
            auto style = MarkdownHost::style();
            style.body.size = .875;
            style.body.line *= style.body.size;
            style.body.gap = qRound(Markdown::Metrics::ParagraphGap * style.body.size * style.rem);
            style.prose = style.text;
            view->setStyle(style);
        };
        connect(&Palette::instance(), &Palette::appColorChange, view, refresh);
        connect(&DisplaySettings::instance(), &DisplaySettings::motionChanged, view, refresh);
        connect(
            view, &Markdown::View::linkActivated, view,
            [this, view](const QString &href) {
                const QUrl url(href);
                if (!MarkdownHost::isLocalAnchor(url))
                    return emit linkRequested(url);
                // 每条动态独立生成脚注编号，片段只在当前正文中查找。
                const int y = view->revealAnchor(url.fragment(QUrl::FullyDecoded));
                if (y >= 0)
                    emit scrollToPositionRequested(view->mapTo(this, QPoint(0, y)).y());
            },
            Qt::QueuedConnection);
        host.bind(view);
        refresh();
        view->setBlocks(item.blocks);
    }
    if (!item.images.isEmpty())
        body->addWidget(new MomentGallery(item.images, rem, this));
    arrange();
}

void MomentCard::resizeEvent(QResizeEvent *event)
{
    if (event->oldSize().width() != width())
        arrange();
}

void MomentCard::arrange()
{
    const int w = qMax(1, width() - 2 * _padding);
    const QFontMetricsF fm{font()};
    // 与 drawText 使用相同的行宽测量，给分数字形留出取整余量，避免短标签末字单独换行。
    const auto labelWidth = [&fm](const QString &text) {
        return qCeil(fm.boundingRect(QRectF(), Qt::TextSingleLine, text).width()) + 1;
    };
    const int avatar = qRound(2.5 * _rem), badge = _rem + 8;
    const int mood = _mood == Icon::Count ? 0 : _rem + 16;
    const int pin = _pinned ? _rem + 20 + labelWidth(tr("置顶")) : 0;
    const int badges = mood + pin + (mood && pin ? 4 : 0);
    // 时间保持完整，空间不足时心情和置顶徽章移到下一行。
    const int labelX = avatar + 12;
    const bool wrap = badges && labelX + labelWidth(_time) + 12 + badges > w;
    _identity = QRect(labelX, 0, qMax(1, w - labelX - (badges && !wrap ? badges + 12 : 0)), avatar);
    const int bx = wrap ? 0 : w - badges, by = wrap ? avatar + 12 : (avatar - badge) / 2;
    _moodBadge = QRect(bx, by, mood, badge);
    _pinBadge = QRect(bx + badges - pin, by, pin, badge);
    const int header = wrap ? by + badge : avatar;

    // 页脚从正文下方开始排，正文图片加载后的高度变化由布局负责。
    auto textHeight = [&fm](const QString &text, int available) {
        return qCeil(fm.boundingRect(QRectF(0, 0, qMax(1, available), 0), Qt::TextWrapAnywhere, text).height());
    };
    int y = 0, x = 0;
    if (!_location.isEmpty())
    {
        const int place = qMin(w, _rem + 4 + labelWidth(_location));
        _place = QRect(0, 0, place, qMax(badge, textHeight(_location, place - _rem - 4)));
        int total = 0;
        for (const auto &tag: _tags)
            total += labelWidth(tag) + 24;
        if (place + 12 + total - 8 <= w)
            x = w - total + 8;
        else
            y = _place.height() + 12;
    }
    _tagRects.clear();
    int footer = _place.height();
    for (const auto &tag: _tags)
    {
        const int tw = qMin(w, labelWidth(tag) + 16);
        if (x && x + tw > w)
        {
            x = 0;
            y = footer + 8;
        }
        const int th = qMax(badge, textHeight(tag, tw - 16) + 8);
        _tagRects.append(QRect(x, y, tw, th));
        x += tw + 8;
        footer = qMax(footer, y + th);
    }
    layout()->setContentsMargins(_padding, _padding + header + (layout()->count() ? 16 : 0), _padding,
                                 _padding + (footer ? footer + 12 : 0));
}

void MomentCard::paintEvent(QPaintEvent *)
{
    const auto &colors = Palette::instance();
    const auto primary = colors[ColorRole::Primary], muted = colors[ColorRole::OnSurfaceVariant];
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF frame = QRectF(rect()).adjusted(.5, .5, -.5, -.5);
    p.setPen(colors[ColorRole::OutlineVariant]);
    p.setBrush(colors[ColorRole::CardBg]);
    p.drawRoundedRect(frame, 16, 16);
    if (_pinned)
    {
        auto tint = primary;
        tint.setAlphaF(.32);
        p.setPen(tint);
        tint.setAlphaF(.05);
        p.setBrush(tint);
        p.drawRoundedRect(frame, 16, 16);
    }
    p.translate(_padding, _padding);
    p.setPen(Qt::NoPen);
    const QRect avatar(0, 0, _identity.height(), _identity.height());
    if (_avatar.hasSource())
    {
        _avatar.rebuild(avatar.size(), devicePixelRatioF());
        QPainterPath clip;
        clip.addEllipse(avatar);
        p.save();
        p.setClipPath(clip);
        p.drawPixmap(avatar, _avatar.pixmap());
        p.restore();
    }
    else
    {
        p.setBrush(colors[ColorRole::PrimaryContainer]);
        p.drawEllipse(avatar);
        p.setPen(colors[ColorRole::OnPrimaryContainer]);
        p.drawText(avatar, Qt::AlignCenter, _name.left(1));
    }
    p.setFont(UiFont::make(_rem, QFont::DemiBold));
    p.setPen(colors[ColorRole::OnSurface]);
    p.drawText(_identity.adjusted(0, 0, 0, -_rem), Qt::AlignVCenter,
               p.fontMetrics().elidedText(_name, Qt::ElideRight, _identity.width()));
    p.setFont(font());
    p.setPen(muted);
    p.drawText(_identity.adjusted(0, avatar.height() - _rem, 0, 0), Qt::AlignVCenter, _time);

    p.setPen(Qt::NoPen);
    p.setBrush(colors[ColorRole::SurfaceContainerHigh]);
    if (_mood != Icon::Count)
    {
        p.drawRoundedRect(_moodBadge, 12, 12);
        SvgIcon::paint(p, _mood, _moodBadge.adjusted(8, 4, -8, -4), muted);
    }
    if (_pinned)
    {
        p.setBrush(colors[ColorRole::PrimaryContainer]);
        p.drawRoundedRect(_pinBadge, 12, 12);
        const auto ink = colors[ColorRole::OnPrimaryContainer];
        SvgIcon::paint(p, Icon::Pin, QRect(_pinBadge.x() + 8, _pinBadge.y() + 4, _rem, _rem), ink);
        p.setPen(ink);
        p.drawText(_pinBadge.adjusted(_rem + 12, 0, -8, 0), Qt::AlignCenter, tr("置顶"));
    }
    p.translate(0, height() - layout()->contentsMargins().bottom() + 12 - _padding);
    if (!_location.isEmpty())
    {
        SvgIcon::paint(p, Icon::Location, QRect(0, (_place.height() - _rem) / 2, _rem, _rem), primary);
        p.setPen(muted);
        p.drawText(_place.adjusted(_rem + 4, 0, 0, 0), Qt::TextWrapAnywhere | Qt::AlignVCenter, _location);
    }
    p.setBrush(colors[ColorRole::SurfaceContainerHigh]);
    for (int i = 0; i < _tags.size(); ++i)
    {
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(_tagRects[i], 8, 8);
        p.setPen(muted);
        p.drawText(_tagRects[i].adjusted(8, 0, -8, 0), Qt::TextWrapAnywhere | Qt::AlignCenter, _tags[i]);
    }
}
