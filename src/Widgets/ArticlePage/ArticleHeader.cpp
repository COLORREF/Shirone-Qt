#include "ArticleHeader.h"
#include "Core/UiFont.h"
#include "Core/Paltette/Palette.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QMouseEvent>
#include <QPainter>
#include <QTimer>

namespace M = UiMetrics::Article;
using Icon = UiMetrics::IconKind;

ArticleHeader::ArticleHeader(QWidget *parent) :
    QWidget(parent)
{
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
}

void ArticleHeader::setPost(const Home::PostSummary &post)
{
    _post = post;
    _copied = false;
    setAccessibleName(post.title);
    arrange();
}

void ArticleHeader::setRem(int rem)
{
    if (_rem == rem)
        return;
    _rem = rem;
    arrange();
}

void ArticleHeader::resizeEvent(QResizeEvent *event)
{
    if (event->size().width() != event->oldSize().width())
        arrange();
}

void ArticleHeader::arrange()
{
    const int r = _rem;
    const bool compact = r == UiMetrics::Viewport::CompactRem;
    const int gap = qRound(.75 * r), space = r / 2;
    const int badge = 2 * r, small = qRound(1.5 * r), button = qRound(2.5 * r);
    _items.clear();
    const QFontMetricsF fm(UiFont::make(qRound(.875 * r), QFont::Medium));
    const auto labelWidth = [&fm](const QString &text) { return qCeil(fm.horizontalAdvance(text)); };
    int x = 0, y = 0;
    if (_post.wordCount >= 0)
    {
        const int minutes = qMax(1, qRound(qreal(_post.wordCount) / M::ReadingWordsPerMinute));
        for (const auto &item: {qMakePair(Icon::Notes, tr("%1 字").arg(_post.wordCount)),
                                qMakePair(Icon::Schedule, tr("%1 分钟").arg(minutes))})
        {
            const int w = labelWidth(item.second);
            _items.append({item.first, {x, y, small, small}, {x + small + space, y, w, small}, item.second, {}});
            x += small + space + w + qRound(1.25 * r);
        }
        y += small + gap;
    }

    _title.setFont(UiFont::make(qRound(r * (compact ? M::CompactTitleRem : M::TitleRem)), QFont::Bold));
    _title.setText(_post.title);
    QTextOption options;
    options.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    _title.setTextOption(options);
    const qreal lineHeight = r * (compact ? M::CompactTitleLineRem : M::TitleLineRem);
    _title.beginLayout();
    qreal h = 0;
    for (auto line = _title.createLine(); line.isValid(); line = _title.createLine())
    {
        line.setLineWidth(qMax(1, width() - r - gap - button));
        line.setPosition(QPointF(r, y + h + (lineHeight - line.height()) / 2));
        h += lineHeight;
    }
    _title.endLayout();
    const int titleHeight = qMax(button, qCeil(h));
    _accent = QRect(0, y + (titleHeight - small) / 2, qRound(.25 * r), small);
    _copy = QRect(width() - button, y + (titleHeight - button) / 2, button, button);
    y += titleHeight + gap;
    x = 0;

    auto group = [&](Icon icon, const QString &text, const QString &id = QString()) {
        const int w = qMin(labelWidth(text), qMax(1, width() - badge - space));
        if (x && x + badge + space + w > width())
        {
            x = 0;
            y += badge + space;
        }
        _items.append({icon, {x, y, badge, badge}, {x + badge + space, y, w, badge}, text, id});
        x += badge + space + w + gap;
    };
    if (_post.encrypted)
        group(Icon::Lock, tr("已加密"));
    else
    {
        group(Icon::Calendar, _post.publishedAt.date().toString(Qt::ISODate));
        if (_post.updatedAt.isValid() && _post.updatedAt.date() != _post.publishedAt.date())
            group(Icon::EditCalendar, _post.updatedAt.date().toString(Qt::ISODate));
        group(Icon::Book, _post.category.name.isEmpty() ? tr("未分类") : _post.category.name, _post.category.id);
        if (_post.tags.isEmpty())
            group(Icon::Tag, tr("无标签"));
        else
        {
            int tagsWidth = badge + space;
            for (const auto &tag: _post.tags)
                tagsWidth += labelWidth(tag.name) + r;
            if (x && x + tagsWidth - r > width())
            {
                x = 0;
                y += badge + space;
            }
            group(Icon::Tag, _post.tags.first().name, _post.tags.first().id);
            for (int i = 1; i < _post.tags.size(); ++i)
            {
                const auto &tag = _post.tags[i];
                const int w = qMin(labelWidth(tag.name), width());
                x -= gap;
                if (x + r + w > width())
                {
                    x = badge + space + w <= width() ? badge + space : 0;
                    y += badge + space;
                }
                else
                {
                    _items.append({Icon::Count, {}, {x, y, r, badge}, "/", {}});
                    x += r;
                }
                _items.append({Icon::Tag, {}, {x, y, w, badge}, tag.name, tag.id});
                x += w + gap;
            }
        }
    }
    const int margin = qRound(1.25 * r);
    setFixedHeight(y + badge + margin + (_post.coverUrl.isEmpty() ? 1 + margin : 0));
    update();
}

void ArticleHeader::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const auto &colors = Palette::instance();
    p.setPen(Qt::NoPen);
    p.setBrush(colors[ColorRole::Primary]);
    p.drawRoundedRect(_accent, _accent.width() / 2., _accent.width() / 2.);
    if (_hover == _items.size())
    {
        p.setBrush(colors[ColorRole::BtnPlainBgHover]);
        p.drawEllipse(_copy);
    }
    const int inset = _copy.width() / 4;
    SvgIcon::paint(p, _copied ? Icon::Check : Icon::Link, _copy.adjusted(inset, inset, -inset, -inset),
                   colors[ColorRole::Primary]);
    p.setPen(colors[ColorRole::OnSurface]);
    _title.draw(&p, {});
    p.setFont(UiFont::make(qRound(.875 * _rem), QFont::Medium));
    for (int i = 0; i < _items.size(); ++i)
    {
        const auto &item = _items[i];
        if (!item.badge.isEmpty())
        {
            const bool small = item.badge.width() < 2 * _rem;
            p.setPen(Qt::NoPen);
            p.setBrush(colors[small ? ColorRole::SurfaceContainerHigh : ColorRole::BtnRegularBg]);
            const int radius = small ? 4 : 8;
            p.drawRoundedRect(item.badge, radius, radius);
            const int pad = qRound((small ? .25 : .375) * _rem);
            SvgIcon::paint(p, item.icon, item.badge.adjusted(pad, pad, -pad, -pad),
                           colors[small ? ColorRole::OnSurfaceVariant : ColorRole::BtnContent]);
        }
        p.setPen(colors[i == _hover                ? ColorRole::Primary
                        : item.icon == Icon::Count ? ColorRole::OutlineVariant
                                                   : ColorRole::OnSurfaceVariant]);
        p.drawText(item.label, Qt::AlignCenter,
                   p.fontMetrics().elidedText(item.text, Qt::ElideRight, item.label.width()));
    }
    if (_post.coverUrl.isEmpty())
    {
        p.setPen(QPen(colors[ColorRole::OutlineVariant], 1, Qt::DashLine));
        const int y = height() - 1 - qRound(1.25 * _rem);
        p.drawLine(0, y, width(), y);
    }
}

int ArticleHeader::hit(QPoint point) const
{
    if (_copy.contains(point))
        return _items.size();
    for (int i = 0; i < _items.size(); ++i)
        if (!_items[i].id.isEmpty() && _items[i].label.contains(point))
            return i;
    return -1;
}

void ArticleHeader::mouseMoveEvent(QMouseEvent *event)
{
    _hover = hit(event->pos());
    setCursor(_hover < 0 ? Qt::ArrowCursor : Qt::PointingHandCursor);
    setToolTip(_hover == _items.size() ? tr("复制文章链接") : QString());
    update();
}

void ArticleHeader::leaveEvent(QEvent *)
{
    _hover = -1;
    update();
}

void ArticleHeader::mouseReleaseEvent(QMouseEvent *event)
{
    const int i = hit(event->pos());
    if (event->button() != Qt::LeftButton || i < 0)
        return;
    if (i == _items.size())
    {
        emit linkRequested();
        _copied = true;
        update();
        QTimer::singleShot(1200, this, [this] {
            _copied = false;
            update();
        });
    }
    else if (_items[i].icon == Icon::Tag)
        emit tagRequested(_items[i].id);
    else
        emit categoryRequested(_items[i].id);
}
