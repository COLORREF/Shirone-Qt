#include "ArticleToc.h"
#include "Widgets/Markdown/Document.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/CardControls/CardButton.h"
#include "Widgets/Markdown/View.h"
#include "Widgets/ScrollArea/ScrollArea.h"
#include <QAbstractButton>
#include "Core/SizeManager/Interaction.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include "Widgets/Overlay.h"
#include "Widgets/UiMotion.h"
#include <QEvent>
#include <QGraphicsOpacityEffect>
#include <QWindow>
#include <QJsonObject>
#include <QPainter>
#include <QTextLayout>
#include <QVBoxLayout>

namespace
{
    using namespace UiMetrics::Article;
    namespace Sidebar = UiMetrics::Sidebar;

    class TocButton final : public QAbstractButton
    {
    public:
        TocButton(const QString &title, int level, int number, QWidget *parent) :
            QAbstractButton(parent),
            _indent(TocIndent[level]),
            _number(number)
        {
            setText(title);
            setToolTip(title);
            setAccessibleName(title);
            setCursor(Qt::PointingHandCursor);
            setFocusPolicy(Qt::StrongFocus);
            setAttribute(Qt::WA_Hover);
            setCheckable(true);
            setAutoExclusive(true);
            setFont(UiFont::make(TocFont));
            setFixedHeight(Interaction::target(fontMetrics().horizontalAdvance(title) > textWidth(Sidebar::WrapWidth)
                                                   ? 2 * (TocLine + TocPadding)
                                                   : TocRow));
            connect(&Palette::instance(), &Palette::appColorChange, this, qOverload<>(&QWidget::update));
        }

    private:
        int textWidth(int width) const
        {
            return width - _indent - TocMark - 2 * Sidebar::RowInset;
        }

        void keyPressEvent(QKeyEvent *event) override
        {
            if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
                return click();
            QAbstractButton::keyPressEvent(event);
        }

        void paintEvent(QPaintEvent *) override
        {
            const auto &colors = Palette::instance();
            QPainter p(this);
            p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
            p.setPen(Qt::NoPen);
            if (isChecked() || underMouse() || hasFocus())
            {
                auto background = colors[isChecked() ? ColorRole::SecondaryContainer : ColorRole::OnSurface];
                if (!isChecked())
                    background.setAlphaF(Sidebar::ItemHover);
                p.setBrush(background);
                p.drawRoundedRect(rect(), Sidebar::RowRadius, Sidebar::RowRadius);
            }
            if (hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange))
            {
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(colors[ColorRole::Primary], Sidebar::ItemFocusWidth));
                p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), Sidebar::RowRadius, Sidebar::RowRadius);
                p.setPen(Qt::NoPen);
            }
            const QRect mark(_indent, (height() - TocMark) / 2, TocMark, TocMark);
            if (_number)
            {
                p.setBrush(colors[isChecked() ? ColorRole::Primary : ColorRole::SecondaryContainer]);
                p.drawRoundedRect(mark, TocMark / 2, TocMark / 2);
                p.setPen(colors[isChecked() ? ColorRole::OnPrimary : ColorRole::OnSecondaryContainer]);
                p.setFont(UiFont::make(TocNumberFont, QFont::Bold));
                p.drawText(mark, Qt::AlignCenter, QString::number(_number));
            }
            else
            {
                p.setBrush(colors[isChecked() ? ColorRole::Primary : ColorRole::OnSurfaceVariant]);
                const int radius = (isChecked() ? TocActiveDot : TocDot) / 2;
                p.drawEllipse(mark.center(), radius, radius);
            }
            p.setFont(isChecked() ? UiFont::make(TocFont, QFont::DemiBold) : font());
            p.setPen(colors[isChecked()    ? ColorRole::OnSecondaryContainer
                            : underMouse() ? ColorRole::OnSurface
                                           : ColorRole::OnSurfaceVariant]);
            const int available = textWidth(width());
            const int left = _indent + TocMark + Sidebar::RowInset;
            // 目录最多两行，过长单词任意位置换行，第二行才省略。
            QTextLayout title(text(), p.font());
            QTextOption option;
            option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
            title.setTextOption(option);
            title.beginLayout();
            auto first = title.createLine();
            first.setLineWidth(available);
            title.endLayout();
            const int split = first.textLength();
            const bool two = split < text().size();
            QRect line(left, height() / 2 - (two ? TocLine : TocLine / 2), available, TocLine);
            p.drawText(line, Qt::AlignVCenter, text().left(split));
            if (two)
                p.drawText(line.translated(0, TocLine), Qt::AlignVCenter,
                           p.fontMetrics().elidedText(text().mid(split), Qt::ElideRight, available));
        }

        int _indent, _number;
    };
} // namespace

ArticleToc::ArticleToc(QWidget *parent) :
    SidebarCard(tr("文章目录"), parent),
    _scroll(new ScrollArea(this)),
    _close(new CardButton(SvgIcon::Kind::Close, tr("关闭"), CardButton::Style::Plain, ControlSize, this))
{
    _scroll->setFrameShape(QFrame::NoFrame);
    _scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    _scroll->setWidgetResizable(true);
    contentLayout->addWidget(_scroll);
    connect(_close, &QAbstractButton::clicked, this, &ArticleToc::closePopup);
    connect(this, &ArticleToc::anchorRequested, this, &ArticleToc::closePopup);
    _close->hide();
    hide();
}

void ArticleToc::openPopup(QAbstractButton *trigger, QWidget *anchor)
{
    for (auto *scroller: QScroller::activeScrollers())
        scroller->stop();
    _toggle = trigger;
    _anchor = anchor;
    _dock = parentWidget()->layout();
    // 遮罩挂在顶层窗口，覆盖滚动条，目录仍复用侧栏中的条目和选中状态。
    _popup = new QWidget(window());
    auto color = Palette::instance()[ColorRole::Scrim];
    color.setAlphaF(UiMetrics::TopBar::ScrimOpacity);
    auto palette = _popup->palette();
    palette.setColor(QPalette::Window, color);
    _popup->setPalette(palette);
    _popup->setAutoFillBackground(true);
    setParent(_popup);
    setAttribute(Qt::WA_NoMousePropagation, true);
    setHeaderVisible(false);
    _close->show();
    placePopup();
    auto *effect = new QGraphicsOpacityEffect(_popup);
    _popup->setGraphicsEffect(effect);
    auto *fade = new UiMotion(effect, UiMetrics::Motion::ShortMs, UiMetrics::Motion::Decelerate);
    connect(fade, &UiMotion::valueChanged, effect, [effect](const QVariant &v) { effect->setOpacity(v.toReal()); });
    _popup->show();
    show();
    fade->play(0, 1);
    qApp->installEventFilter(this);
    _close->setFocus(Qt::PopupFocusReason);
    for (const auto &entry: std::as_const(_entries))
        if (entry.button->isChecked())
            _scroll->ensureWidgetVisible(entry.button, 0, TocPadding);
}

void ArticleToc::placePopup()
{
    if (!_popup)
        return;
    if (_toggle->isHidden())
        return closePopup();
    auto *host = window();
    _popup->setGeometry(host->rect());
    const auto safe = host->rect().marginsRemoved(host->windowHandle()->safeAreaMargins());
    const auto bounds = safe.adjusted(TocHeaderPadding, TocHeaderPadding, -TocHeaderPadding, -TocHeaderPadding);
    const int rem = ResponsiveLayout::forWidth(host->width()).rootFontSize();
    const QRect anchor(_anchor->mapTo(host, QPoint()), _anchor->size());
    const int w = qMin(TocPopupWidthRem * rem, bounds.width());
    const int x = _anchor == _toggle ? anchor.right() + 1 - w : anchor.center().x() - w / 2;
    const int header = ControlPadding + _close->height() + 2 * TocPadding;
    const int bottom = qMax(bounds.top() + header + TocRow + TocHeaderPadding, anchor.top() - TocHeaderPadding);
    const int limit =
        qMin(bottom - bounds.top(), qMin(qRound(host->height() * TocPopupRatio), rem * TocPopupHeightRem));
    layout()->setContentsMargins(TocHeaderPadding, header, TocHeaderPadding, TocHeaderPadding);
    const int h = qMin(limit, header + _scroll->widget()->sizeHint().height() + TocHeaderPadding);
    _scroll->setFixedHeight(qMax(0, h - header - TocHeaderPadding));
    layout()->activate();
    setGeometry(qBound(bounds.left(), x, bounds.right() + 1 - w), bottom - h, w, h);
    _close->move(w - ControlPadding - _close->width(), ControlPadding);
}

void ArticleToc::closePopup()
{
    if (!_popup)
        return;
    qApp->removeEventFilter(this);
    _popup->hide();
    _popup->deleteLater();
    _popup = nullptr;
    setAttribute(Qt::WA_NoMousePropagation, false);
    _close->hide();
    setHeaderVisible(true);
    _dock->addWidget(this);
    updateHeight();
    show();
    if (_toggle->isVisible())
        _toggle->setFocus(Qt::PopupFocusReason);
}

void ArticleToc::setBlocks(const QJsonArray &blocks)
{
    closePopup();
    // 深度相对文章中最浅标题计算，缩进仍按实际 h1…h6。
    int base = 6;
    QList<QJsonObject> headings;
    for (const QJsonValue block: blocks)
    {
        if (block["type"] == "heading")
        {
            headings.append(block.toObject());
            base = qMin(base, qBound(1, block["level"].toInt(), 6));
        }
    }
    _entries.clear();
    auto *list = new QWidget;
    auto *rows = new QVBoxLayout(list);
    rows->setSpacing(TocGap);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setAlignment(Qt::AlignTop);
    int number = 0;
    for (const auto &heading: std::as_const(headings))
    {
        const int level = qBound(1, heading["level"].toInt(), 6);
        if (level >= base + TocDepth)
            continue;
        QString title;
        for (const QJsonValue span: heading["spans"].toArray())
            title += Markdown::displaySpan(span.toObject()).value("text").toString();
        const QString id = heading["id"].toString();
        auto *button = new TocButton(title, level, level == base ? ++number : 0, list);
        connect(button, &QAbstractButton::clicked, this, [this, id] { emit anchorRequested(id); });
        rows->addWidget(button);
        _entries.append({id, button});
    }
    _scroll->setWidget(list);
    list->setAutoFillBackground(false);
    if (!_entries.isEmpty())
        _entries.first().button->setChecked(true);
    updateHeight();
    setVisible(hasEntries());
    emit entriesChanged();
}

void ArticleToc::updateScroll(int y, const Markdown::View *view)
{
    if (_entries.isEmpty())
        return;
    auto *active = _entries.first().button;
    for (const auto &entry: std::as_const(_entries))
    {
        if (view->anchorY(entry.id) > y)
            break;
        active = entry.button;
    }
    if (!active->isChecked())
    {
        active->setChecked(true);
        _scroll->ensureWidgetVisible(active, 0, TocPadding);
    }
}

void ArticleToc::updateHeight()
{
    if (!_scroll->widget())
        return;
    if (_popup)
        return placePopup();
    layout()->setContentsMargins(Sidebar::Padding, Sidebar::Padding, Sidebar::Padding, Sidebar::Padding);
    const int available = window()->height() - TocReservedHeight;
    _scroll->setFixedHeight(qMin(qMax(TocRow, available), _scroll->widget()->sizeHint().height()));
}

void ArticleToc::paintEvent(QPaintEvent *)
{
    const auto &colors = Palette::instance();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(colors[_popup ? ColorRole::SurfaceContainerHigh : ColorRole::SurfaceContainerLow]);
    painter.setPen(Qt::NoPen);
    const int radius = _popup ? TocPopupRadius : cornerRadius();
    painter.drawRoundedRect(rect(), radius, radius);
    if (!_popup)
        return;
    const int header = _close->height() + 2 * ControlPadding;
    SvgIcon::paint(painter, SvgIcon::Kind::Toc, QRect(Sidebar::Padding, (header - TocMark) / 2, TocMark, TocMark),
                   colors[ColorRole::Primary]);
    const int left = Sidebar::Padding + TocMark + Sidebar::RowInset;
    painter.setFont(UiFont::make(Sidebar::ItemFont, QFont::DemiBold));
    painter.setPen(colors[ColorRole::OnSurface]);
    painter.drawText(QRect(left, 0, _close->x() - left, header), Qt::AlignVCenter, tr("文章目录"));
}

void ArticleToc::showEvent(QShowEvent *event)
{
    SidebarCard::showEvent(event);
    window()->installEventFilter(this);
    updateHeight();
}

bool ArticleToc::eventFilter(QObject *watched, QEvent *event)
{
    if (_popup)
    {
        if ((watched == _popup && event->type() == QEvent::MouseButtonPress) ||
            (event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape))
        {
            closePopup();
            return true;
        }
        return Overlay::filter(this, true, watched, event);
    }
    if (watched == window() && event->type() == QEvent::Resize)
        updateHeight();
    return SidebarCard::eventFilter(watched, event);
}
