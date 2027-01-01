#include "ShowcaseCard.h"
#include "Widgets/CardControls/CardFlow.h"
#include "Widgets/CardControls/CardImage.h"
#include "Widgets/CardControls/CardText.h"
#include "Widgets/CardControls/GridAction.h"
#include <QHelpEvent>
#include <QToolTip>

using Icon = SvgIcon::Kind;

namespace
{
    constexpr int Pad = 17; // 16px 内边距和 1px 描边
    constexpr int Gap = 12;
    constexpr int RowGap = 8;

    QRect mediaRect(int width)
    {
        const int w = qMax(1, width - 18);
        return {9, 9, w, qRound(w * 9. / 16)};
    }
} // namespace

class ShowcaseCard::Media final : public PanelButton
{
public:
    Media(ShowcaseCard *card, const QString &url, const QString &alt, bool linked) :
        PanelButton(card, {card->_rem}, alt),
        _card(card),
        _image(this, url, 0, [this] { failed(); })
    {
        setObjectName("showcaseCover");
        if (!linked)
        {
            setAttribute(Qt::WA_TransparentForMouseEvents);
            setFocusPolicy(Qt::NoFocus);
            setEnabled(false);
        }
    }

private:
    void failed()
    {
        // 游戏保留横幅并显示游戏图标，项目和设备退回无图卡片。
        if (_card->_section == Section::Game)
            return;
        _card->_media = nullptr;
        hide();
        deleteLater();
        _card->update();
        emit _card->layoutChanged();
    }

    QPainterPath shape() const override
    {
        QPainterPath path;
        path.addRoundedRect(rect(), 12, 12);
        return path;
    }

    void draw(QPainter &p) override
    {
        _card->_reveal.apply(p, s.rem);
        p.setClipPath(shape());
        p.fillRect(rect(), colors[ColorRole::SurfaceContainer]);
        const auto fit = _card->_section == Section::Device ? ImageScaler::Fit::Contain : ImageScaler::Fit::Cover;
        const auto &image = _image.pixmap(size(), devicePixelRatioF(), fit);
        if (!image.isNull())
        {
            const auto extra = QSizeF(size()) - image.deviceIndependentSize();
            p.drawPixmap(QPointF(extra.width() / 2, extra.height() / 2), image);
        }
        else if (_card->_section == Section::Game)
        {
            const int side = s.px(56);
            SvgIcon::paint(p, _card->_icon, QRect((width() - side) / 2, (height() - side) / 2, side, side),
                           colors[ColorRole::Primary]);
        }
    }

    ShowcaseCard *_card;
    CardImage _image;
};

ShowcaseCard::ShowcaseCard(Section section, const QString &title, const QString &description, Icon icon, int rem,
                           QWidget *parent) :
    QWidget(parent),
    _section(section),
    _title(title),
    _description(description),
    _icon(icon),
    _rem(rem)
{
    setAccessibleName(title);
    connect(&Palette::instance(), &Palette::appColorChange, this, qOverload<>(&QWidget::update));
}

ShowcaseCard::ShowcaseCard(const Home::Project &project, int rem, QWidget *parent) :
    ShowcaseCard(Section::Project, project.title, project.summary,
                 project.icon == Icon::Count ? Icon::Projects : project.icon, rem, parent)
{
    setObjectName("projectCard");
    _subtitle = {{project.year}};
    if (project.phase == "building")
        _subtitle.append({tr("构建中"), Icon::Construction});
    else if (project.phase == "exploring")
        _subtitle.append({tr("探索中"), Icon::ExploreOutline});
    else
        _subtitle.append({tr("已发布"), Icon::CheckCircle});
    if (!project.coverUrl.isEmpty())
        addMedia(project.coverUrl, project.coverAlt, project.website);
    addAction(tr("访问项目"), Icon::OpenInNew, project.website);
    addAction(tr("查看源码"), Icon::GitHub, project.repository);
    setDetails(project.featured ? tr("精选") : QString(), project.technologies);
}

ShowcaseCard::ShowcaseCard(const Home::Device &device, int rem, QWidget *parent) :
    ShowcaseCard(Section::Device, device.name, device.description,
                 device.icon == Icon::Count ? Icon::Devices : device.icon, rem, parent)
{
    setObjectName("deviceCard");
    _subtitle = {{device.brand}, {device.year}};
    if (device.status == "backup")
        _subtitle.append({tr("备用设备"), Icon::Inventory});
    else if (device.status == "archived")
        _subtitle.append({tr("退役收藏"), Icon::History});
    else if (device.status == "wishlist")
        _subtitle.append({tr("心愿清单"), Icon::Bookmark});
    else
        _subtitle.append({tr("主力在役"), Icon::CheckCircle});
    _specs = device.specs;
    if (!device.imageUrl.isEmpty())
        addMedia(device.imageUrl, device.name);
    addAction(tr("查看详情"), Icon::Outward, device.link);
    setDetails(device.featured ? tr("主力推荐") : QString(), {});
}

ShowcaseCard::ShowcaseCard(const Home::Game &game, int rem, QWidget *parent) :
    ShowcaseCard(Section::Game, game.name, game.description, game.icon == Icon::Count ? Icon::Games : game.icon, rem,
                 parent)
{
    setObjectName("gameCard");
    _subtitle = {{game.developer}};
    if (game.status == "completed")
        _subtitle.append({tr("已通关"), Icon::Trophy});
    else if (game.status == "backlog")
        _subtitle.append({tr("积压待玩"), Icon::Hourglass});
    else if (game.status == "wishlist")
        _subtitle.append({tr("愿望清单"), Icon::Bookmark});
    else
        _subtitle.append({tr("正在游玩"), Icon::PlayCircle});
    if (game.rating >= 0)
        _facts.append({QString::number(game.rating, 'f', 1), Icon::Star});
    if (game.hours >= 0)
        _facts.append({tr("%1 小时").arg(game.hours), Icon::Timer});
    _facts.append({game.platform, Icon::Games});
    _facts.append({game.year, Icon::Count, true});
    addMedia(game.coverUrl, game.name);
    addAction(tr("商店页面"), Icon::Outward, game.link);
    setDetails(game.featured ? tr("特别推荐") : QString(), game.tags);
}

void ShowcaseCard::addMedia(const QString &url, const QString &alt, const QUrl &link)
{
    _media = new Media(this, url, alt.isEmpty() ? _title : alt, !link.isEmpty());
    if (!link.isEmpty())
    {
        _media->setAccessibleName(tr("%1 · 访问项目").arg(_title));
        _media->setToolTip(link.toDisplayString());
        _media->installEventFilter(this);
        connect(_media, &QAbstractButton::clicked, this, [this, link] { emit linkRequested(link); });
    }
}

void ShowcaseCard::addAction(const QString &label, Icon icon, const QUrl &link)
{
    if (link.isEmpty())
        return;
    if (!_actions)
        _actions = new CardFlow(this, RowGap, RowGap, Qt::AlignRight);
    auto *action = new GridAction(label, icon, _rem, _reveal, _actions);
    action->setToolTip(link.toDisplayString());
    action->installEventFilter(this);
    connect(action, &QAbstractButton::clicked, this, [this, link] { emit linkRequested(link); });
    _actions->add(action);
    _actionWidth += (_actionWidth ? RowGap : 0) + action->sizeHint().width();
}

void ShowcaseCard::setDetails(const QString &featured, const QStringList &tags)
{
    _featured = featured;
    for (int i = 0; i < tags.size(); ++i)
        _tags.append({i + 1 < tags.size() ? tags[i] + QStringLiteral("  ·") : tags[i]});
    QStringList details{featured};
    for (const auto &fact: _subtitle)
        details.append(fact.text);
    for (const auto &fact: _facts)
        details.append(fact.text);
    details << _description << tags << _specs;
    setAccessibleDescription(details.join(' ').simplified());
}

QRect ShowcaseCard::featuredRect(int width) const
{
    const int side = _featured.isEmpty() ? 0 : qRound(1.125 * _rem);
    return {width - Pad - side, _media ? mediaRect(width).bottom() + Pad : Pad, side, side};
}

bool ShowcaseCard::event(QEvent *event)
{
    if (event->type() == QEvent::ToolTip)
    {
        auto *tip = static_cast<QHelpEvent *>(event);
        const QRect star = featuredRect(width());
        if (star.contains(tip->pos()))
        {
            QToolTip::showText(tip->globalPos(), _featured, this, star);
            return true;
        }
    }
    return QWidget::event(event);
}

bool ShowcaseCard::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut)
        update();
    return QWidget::eventFilter(watched, event);
}

int ShowcaseCard::drawFacts(const QList<Fact> &facts, QRect area, bool subtitle, QPainter *p) const
{
    const auto font = UiFont::make(qRound(.75 * _rem), subtitle ? QFont::Normal : QFont::Medium);
    const QFontMetricsF fm(font);
    const int h = qMax(_rem, qCeil(fm.height()));
    const int side = qRound(.875 * _rem);
    const int gap = subtitle ? Gap : RowGap;
    const auto &colors = Palette::instance();
    const auto muted = colors[ColorRole::OnSurfaceVariant];
    int x = 0, y = 0;
    for (const auto &fact: facts)
    {
        if (fact.text.isEmpty())
            continue;
        const int lead = fact.icon != Icon::Count ? side + 4 : 0;
        const int natural = qCeil(fm.horizontalAdvance(fact.text)) + lead;
        const int w = qMin(area.width(), natural);
        if (x && x + w > area.width())
        {
            x = 0;
            y += h + (subtitle ? 4 : RowGap);
        }
        if (p)
        {
            const int left = area.x() + (fact.trailing ? area.width() - w : x);
            const int top = area.y() + y;
            if (lead)
                SvgIcon::paint(*p, fact.icon, QRect(left, top + (h - side) / 2, side, side),
                               subtitle ? muted : colors[ColorRole::Primary]);
            p->setFont(font);
            p->setPen(muted);
            const auto text = w < natural ? fm.elidedText(fact.text, Qt::ElideRight, w - lead) : fact.text;
            p->drawText(QRect(left + lead, top, w - lead, h), Qt::AlignVCenter, text);
        }
        x += w + gap;
    }
    return x ? y + h : 0;
}

int ShowcaseCard::layoutBody(int width, QPainter *p) const
{
    const auto &colors = Palette::instance();
    const int w = qMax(1, width - 2 * Pad);
    const auto star = featuredRect(width);
    const int top = star.y();
    const int side = _media ? 0 : 3 * _rem;
    const int inset = side ? side + Gap : 0;
    const int titleWidth = qMax(1, w - inset - (star.isEmpty() ? 0 : star.width() + Gap));
    const CardText title(_title, titleWidth, UiFont::make(qRound(1.375 * _rem), QFont::DemiBold), qRound(1.75 * _rem));
    const QRect subtitle(Pad + inset, top + title.height() + 4, titleWidth, 0);
    const int heading = title.height() + 4 + drawFacts(_subtitle, subtitle, true, p);
    const int header = qMax(heading, side);
    if (p)
    {
        if (side)
        {
            const QRect tile(Pad, top + (header - side) / 2, side, side);
            p->setPen(Qt::NoPen);
            p->setBrush(colors[ColorRole::SecondaryContainer]);
            p->drawRoundedRect(tile, 16, 16);
            const int d = side / 4;
            SvgIcon::paint(*p, _icon, tile.adjusted(d, d, -d, -d), colors[ColorRole::OnSecondaryContainer]);
        }
        if (!star.isEmpty())
            SvgIcon::paint(*p, Icon::Star, star, colors[ColorRole::Tertiary]);
        title.draw(*p, QRect(Pad + inset, top, titleWidth, 0), colors[ColorRole::OnSurface]);
    }
    int y = top + header;
    if (!_facts.isEmpty())
        y += Gap + drawFacts(_facts, QRect(Pad, y + Gap, w, 0), false, p);
    if (!_description.isEmpty())
    {
        const CardText body(_description, w, UiFont::make(qRound(.875 * _rem)), qRound(1.25 * _rem));
        if (p)
            body.draw(*p, QRect(Pad, y + Gap, w, 0), colors[ColorRole::OnSurfaceVariant]);
        y += Gap + body.height();
    }
    if (_section == Section::Game && !_tags.isEmpty())
        y += Gap + drawFacts(_tags, QRect(Pad, y + Gap, w, 0), false, p);
    return y + Pad;
}

int ShowcaseCard::layoutFooter(int width, QPainter *p, bool place) const
{
    const int w = qMax(1, width - 2 * Pad);
    const int actionWidth = qMin(w, _actionWidth);
    const int actionHeight = _actions ? _actions->heightForWidth(actionWidth) : 0;

    // 无图项目的技术栈和设备规格优先与操作同行，空间不足时按钮独占下一行。
    const auto face = UiFont::make(qRound(.75 * _rem), QFont::Medium);
    const int room = w - actionWidth - Gap;
    const bool beside =
        actionHeight && ((!_specs.isEmpty() && QFontMetrics(face).horizontalAdvance(_specs) <= room) ||
                         (_section == Section::Project && !_media && !_tags.isEmpty() && room >= 6 * _rem));
    const int space = beside ? room : w;
    const CardText specs(_specs, space, face, _rem);
    const bool technologies = _section == Section::Project && !_tags.isEmpty();
    const int textHeight = technologies ? drawFacts(_tags, QRect(0, 0, space, 0), false, nullptr) : specs.height();
    const int h =
        beside ? qMax(textHeight, actionHeight) : textHeight + actionHeight + (textHeight && actionHeight ? RowGap : 0);
    if (!h)
        return 0;
    const int bottom = height() - Pad;
    if (p && textHeight)
    {
        const QRect area(Pad, bottom - h + (beside ? (h - textHeight) / 2 : 0), space, textHeight);
        if (technologies)
            drawFacts(_tags, area, false, p);
        else
            specs.draw(*p, area, Palette::instance()[ColorRole::OnSurfaceVariant]);
    }
    if (place && _actions)
        _actions->setGeometry(width - Pad - actionWidth, bottom - actionHeight - (beside ? (h - actionHeight) / 2 : 0),
                              actionWidth, actionHeight);
    return h + Gap;
}

int ShowcaseCard::heightForWidth(int width) const
{
    return layoutBody(width, nullptr) + layoutFooter(width, nullptr, false);
}

void ShowcaseCard::resizeEvent(QResizeEvent *)
{
    if (_media)
        _media->setGeometry(mediaRect(width()));
    layoutFooter(width(), nullptr, true);
}

void ShowcaseCard::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    _reveal.apply(p, _rem);
    if (p.opacity() == 0)
        return;
    const auto &colors = Palette::instance();
    const auto *focus = focusWidget();
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(colors[focus && focus->hasFocus() ? ColorRole::Primary : ColorRole::OutlineVariant]);
    p.setBrush(colors[ColorRole::CardBg]);
    p.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 16, 16);
    layoutBody(width(), &p);
    layoutFooter(width(), &p, false);
}
