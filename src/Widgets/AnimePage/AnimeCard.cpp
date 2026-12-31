#include "AnimeCard.h"
#include "AnimeStatus.h"
#include "Core/AppResources/AppResources.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "ImageProcessing/ImageRenderCache.h"
#include "Widgets/CardControls/CardText.h"
#include "Widgets/CardControls/WavyProgress.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include "Widgets/UiMotion.h"
#include <QAbstractButton>
#include <QKeyEvent>
#include <QPaintEvent>
#include <QPainterPath>

using Icon = UiMetrics::IconKind;

class AnimeCard::Cover final : public QAbstractButton
{
public:
    explicit Cover(AnimeCard *card) :
        QAbstractButton(card),
        _card(card),
        _rating(QString::number(card->_item.rating))
    {
        const auto &item = card->_item;
        setObjectName("animeCover");
        setEnabled(!item.url.isEmpty());
        setFocusPolicy(isEnabled() ? Qt::TabFocus : Qt::NoFocus);
        if (isEnabled())
            setCursor(Qt::PointingHandCursor);
        setAccessibleName(item.title + tr(" · 评分 ") + _rating);
        setToolTip(item.title);
        setFont(UiFont::make(qRound(.75 * card->_rem), QFont::Medium));
        connect(&_motion, &UiMotion::valueChanged, this, [this](const QVariant &value) {
            _hover = value.toReal();
            update();
        });
        connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
    }

private:
    bool event(QEvent *event) override
    {
        const bool result = QAbstractButton::event(event);
        const auto type = event->type();
        if (type == QEvent::Enter || type == QEvent::Leave || type == QEvent::FocusIn || type == QEvent::FocusOut)
            _motion.play(_hover, isEnabled() && (underMouse() || hasFocus()) ? 1. : 0.);
        return result;
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
            return click();
        QAbstractButton::keyPressEvent(event);
    }

    void paintEvent(QPaintEvent *) override
    {
        // 第一次滚入视口时请求，切换布局和筛选复用同一张封面。
        if (!_requested && !_card->_item.coverUrl.isEmpty())
        {
            _requested = true;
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
            resources.requestImage(QUrl(_card->_item.coverUrl), request, false);
        }
        const auto &colors = Palette::instance();
        const auto rem = _card->_rem;
        const QRectF area(rect());
        const int radius = _card->_list ? 12 : rem;
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        QPainterPath clip;
        clip.addRoundedRect(area.adjusted(0, 0, 0, _card->_list ? 0 : radius), radius, radius);
        p.setClipPath(clip);
        if (_image.hasSource())
        {
            _image.rebuild(size(), devicePixelRatioF());
            const qreal scale = DisplaySettings::instance().options().reduceMotion ? 1. : 1 + .04 * _hover;
            QRectF target(QPointF(), area.size() * scale);
            target.moveCenter(area.center());
            p.drawPixmap(target, _image.pixmap(), QRectF(_image.pixmap().rect()));
        }
        else
        {
            QLinearGradient bg(area.topLeft(), area.bottomRight());
            bg.setColorAt(0, colors[ColorRole::PrimaryContainer]);
            bg.setColorAt(1, colors[ColorRole::SurfaceContainerHighest]);
            p.fillRect(area, bg);
            const auto side = 2.5 * rem;
            SvgIcon::paint(p, Icon::Anime, QRectF((width() - side) / 2, (height() - side) / 2, side, side),
                           colors[ColorRole::Primary]);
        }
        QLinearGradient scrim(area.topLeft(), area.bottomLeft());
        scrim.setColorAt(0, QColor(0, 0, 0, 71));
        scrim.setColorAt(.26, Qt::transparent);
        scrim.setColorAt(.7, Qt::transparent);
        scrim.setColorAt(1, QColor(0, 0, 0, 51));
        p.fillRect(area, scrim);
        p.setPen(Qt::NoPen);
        if (_hover > 0)
        {
            p.save();
            p.setOpacity(_hover);
            p.fillRect(area, QColor(0, 0, 0, isDown() ? 110 : 82));
            p.translate(area.center());
            p.setBrush(colors[ColorRole::PrimaryContainer]);
            const qreal r = 1.75 * rem;
            p.drawEllipse(QPointF(), r, r);
            SvgIcon::paint(p, Icon::Play, QRectF(-r / 2, -r / 2, r, r), colors[ColorRole::OnPrimaryContainer]);
            p.restore();
        }
        const int side = qRound(.875 * rem), w = side + 18 + fontMetrics().horizontalAdvance(_rating);
        const QRect badge(width() - w - 8, 8, w, rem + 8);
        p.setBrush(QColor(0, 0, 0, 158));
        p.drawRoundedRect(badge, 8, 8);
        SvgIcon::paint(p, Icon::Star, QRect(badge.x() + 8, badge.y() + (badge.height() - side) / 2, side, side),
                       colors[ColorRole::TertiaryFixed]);
        p.setPen(Qt::white);
        p.drawText(badge.adjusted(side + 10, 0, -8, 0), Qt::AlignCenter, _rating);
    }

    AnimeCard *_card;
    QString _rating;
    ImageRenderCache _image;
    bool _requested = false;
    qreal _hover = 0;
    UiMotion _motion{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Decelerate};
};

AnimeCard::AnimeCard(const Home::AnimeItem &item, int rem, QWidget *parent) :
    QWidget(parent),
    _item(item),
    _rem(rem),
    _cover(new Cover(this))
{
    QStringList info{item.year, item.studio};
    info.removeAll(QString());
    _meta = info.join(" · ");
    if (item.status == "watching" && item.total > 0)
    {
        _progress = QString::number(item.watched) + "/" + QString::number(item.total);
        _wave = new WavyProgress(this);
    }
    setAccessibleName(item.title);
    setAccessibleDescription(
        QStringList{animeStatus(item.status).label, _progress, item.description, _meta, item.genres.join(' ')}
            .join(' ')
            .simplified());
    setToolTip(item.title);
    setFont(UiFont::make(qRound(.75 * rem)));
    connect(_cover, &QAbstractButton::clicked, this, [this] { emit linkRequested(_item.url); });
    connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
}

void AnimeCard::setListMode(bool list)
{
    if (list == _list)
        return;
    _list = list;
    _cover->setGeometry(coverRect(width()));
    update();
}

QRect AnimeCard::coverRect(int width) const
{
    if (!_list)
        return {1, 1, width - 2, (width - 2) * 3 / 2};
    const int cap = _rem == UiMetrics::Viewport::CompactRem ? qRound(8.5 * _rem) : 11 * _rem;
    const int w = qMin(cap, qRound(width * .43));
    return {8, 8, w, 3 * w / 2};
}

void AnimeCard::resizeEvent(QResizeEvent *)
{
    _cover->setGeometry(coverRect(width()));
}

void AnimeCard::paintTrack(QPainter &p, QRect area) const
{
    const qreal ratio = qreal(_item.watched) / _item.total;
    _wave->paint(p, area, ratio, ratio > .1 && ratio < .95 ? 1. : 0.);
}

int AnimeCard::heightForWidth(int width) const
{
    return layoutContent(width, nullptr);
}

int AnimeCard::layoutContent(int width, QPainter *painter) const
{
    const auto cover = coverRect(width);
    const int pad = width < 10 * _rem ? 12 : _rem, gap = 8;
    const int left = pad + (_list ? cover.right() + 1 : 0), w = qMax(1, width - left - pad);
    const int top = _list ? pad : cover.bottom() + 13;
    const CardText title(_item.title, w, UiFont::make(_rem, QFont::DemiBold), qRound(_rem * 1.5), 2);
    const CardText desc(_item.description, w, font(), qRound(_rem * 1.09), _list ? 3 : 2);
    const int statusHeight = _rem + 6;
    const int progressY = top + statusHeight + gap + title.height() + gap;
    const int descY = progressY + (_wave ? _rem + 4 + gap : 0);
    const int metaHeight = _meta.isEmpty() ? 0 : _rem + gap;
    const auto tagFont = UiFont::make(qRound(_rem * .6875), QFont::Medium);
    const QFontMetrics tagMetrics(tagFont);
    QVector<QRect> tags;
    int x = 0, y = 0;
    for (const auto &genre: _item.genres)
    {
        const int tw = qMin(w, tagMetrics.horizontalAdvance("#" + genre) + 17);
        if (x && x + tw > w)
        {
            x = 0;
            y += _rem + 8;
        }
        tags.append(QRect(left + x, y, tw, _rem + 4));
        x += tw + 4;
    }
    const int tagHeight = tags.isEmpty() ? 0 : y + _rem + 4;
    const int bottom = descY + desc.height() + (desc.height() ? gap : 0) + metaHeight + tagHeight;
    const int total = qMax(bottom + pad - (tags.isEmpty() ? gap : 0), cover.bottom() + 9);
    if (!painter)
        return total;

    auto &p = *painter;
    const auto &colors = Palette::instance();
    const auto muted = colors[ColorRole::OnSurfaceVariant];
    const auto status = animeStatus(_item.status);
    const int side = qRound(.875 * _rem);
    const QRect pill(left, top, fontMetrics().horizontalAdvance(status.label) + 24 + side, statusHeight);
    p.setBrush(colors[status.background]);
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(pill, statusHeight / 2., statusHeight / 2.);
    SvgIcon::paint(p, status.icon, QRect(left + 10, top + (statusHeight - side) / 2, side, side),
                   colors[status.foreground]);
    p.setPen(colors[status.foreground]);
    p.drawText(pill.adjusted(14 + side, 0, -10, 0), Qt::AlignCenter, status.label);
    if (_wave)
    {
        const QRect row(left, progressY + 4, w, _rem);
        p.setPen(muted);
        p.drawText(row, Qt::AlignRight | Qt::AlignVCenter, _progress);
        paintTrack(p, row.adjusted(0, 0, -p.fontMetrics().horizontalAdvance(_progress) - 12, 0));
    }
    title.draw(p, QRect(left, pill.bottom() + 1 + gap, w, 0), colors[ColorRole::OnSurface]);
    desc.draw(p, QRect(left, descY, w, 0), muted);
    // 同一行卡片等高，题材和制作信息从底边向上对齐。
    const int tagY = height() - pad - tagHeight;
    if (!_meta.isEmpty())
        p.drawText(QRect(left, tagY - _rem - (tagHeight ? gap : 0), w, _rem), Qt::AlignVCenter,
                   p.fontMetrics().elidedText(_meta, Qt::ElideRight, w));
    p.setFont(tagFont);
    for (int i = 0; i < tags.size(); ++i)
    {
        const auto rect = tags[i].translated(0, tagY);
        p.setBrush(colors[ColorRole::SurfaceContainerHigh]);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(rect, 4, 4);
        p.setPen(muted);
        p.drawText(rect.adjusted(8, 0, -8, 0), Qt::AlignCenter,
                   tagMetrics.elidedText("#" + _item.genres[i], Qt::ElideRight, rect.width() - 16));
    }
    return total;
}

void AnimeCard::paintEvent(QPaintEvent *event)
{
    const auto &colors = Palette::instance();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    // 动画帧只刷新轨道，跳过文字和标签的重新排版。
    if (_wave && _wave->area().contains(event->rect()))
    {
        p.fillRect(event->rect(), colors[ColorRole::CardBg]);
        return paintTrack(p, _wave->area());
    }
    p.setPen(colors[ColorRole::OutlineVariant]);
    p.setBrush(colors[ColorRole::CardBg]);
    p.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), _rem, _rem);
    layoutContent(width(), &p);
}
