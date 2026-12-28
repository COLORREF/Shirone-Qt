#include "ArticleToc.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/CardControls/CardButton.h"
#include "Widgets/Markdown/View.h"
#include "Widgets/ScrollArea/ScrollArea.h"
#include <QAbstractButton>
#include <QEvent>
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
            setFixedHeight(fontMetrics().horizontalAdvance(title) > textWidth(Sidebar::WrapWidth)
                               ? 2 * (TocLine + TocPadding)
                               : TocRow);
            connect(&Palette::instance(), &Palette::appColorChange, this, qOverload<>(&QWidget::update));
        }

    private:
        int textWidth(int width) const
        {
            return width - _indent - TocMark - 2 * Sidebar::RowInset;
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
            const QRect mark(_indent, (height() - TocMark) / 2, TocMark, TocMark);
            if (_number)
            {
                p.setBrush(colors[isChecked() ? ColorRole::Primary : ColorRole::SecondaryContainer]);
                p.drawRoundedRect(mark, Sidebar::BadgeRadius, Sidebar::BadgeRadius);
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
    _close(new CardButton(SvgIcon::Kind::Close, tr("关闭"), CardButton::Style::Plain,
                          2 * UiMetrics::Viewport::NormalRem, this))
{
    _scroll->setFrameShape(QFrame::NoFrame);
    _scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    _scroll->setWidgetResizable(true);
    contentLayout->addWidget(_scroll);
    connect(_close, &QAbstractButton::clicked, this, [this] { togglePopup(false); });
    connect(this, &ArticleToc::anchorRequested, this, [this] { togglePopup(false); });
    _close->hide();
    hide();
}

void ArticleToc::attachToViewport(QWidget *viewport)
{
    _dock = parentWidget()->layout();
    _toggle =
        new CardButton(SvgIcon::Kind::Toc, tr("文章目录"), CardButton::Style::Filled, TocPopupRadius * 2, viewport);
    _toggle->hide();
    viewport->installEventFilter(this);
    connect(_toggle, &QAbstractButton::clicked, this, [this] { togglePopup(!_popup); });
}

void ArticleToc::setFloating(bool floating)
{
    if (!_toggle)
        return;
    if (!floating)
        togglePopup(false);
    _toggle->setVisible(floating && !_entries.isEmpty());
    placePopup();
}

void ArticleToc::placePopup()
{
    namespace B = UiMetrics::BackToTop;
    auto *viewport = _toggle->parentWidget();
    const auto rem = viewport->width() < UiMetrics::Viewport::Medium ? UiMetrics::Viewport::CompactRem
                                                                     : UiMetrics::Viewport::NormalRem;
    const int side = qRound(B::SizeRem * rem);
    _toggle->setFixedSize(side, side);
    _toggle->move(viewport->width() - side - B::Right, viewport->height() - 2 * side - B::Bottom - TocHeaderPadding);
    if (_popup)
    {
        const int w = qMin(UiMetrics::SidebarWidth, viewport->width() - 2 * TocHeaderPadding);
        const int h = sizeHint().height();
        setGeometry(viewport->width() - w - TocHeaderPadding, viewport->height() - h - TocHeaderPadding, w, h);
    }
}

void ArticleToc::togglePopup(bool open)
{
    if (_popup == open)
        return;
    _popup = open;
    setHeaderVisible(!open);
    _close->setVisible(open);
    if (open)
        setParent(_toggle->parentWidget());
    else
        _dock->addWidget(this);
    updateHeight();
    placePopup();
    setVisible(!_entries.isEmpty());
    if (open)
        raise();
    update();
}

void ArticleToc::setBlocks(const QJsonArray &blocks)
{
    togglePopup(false);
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
    rows->setContentsMargins(0, TocPadding, TocGap, TocPadding);
    int number = 0;
    for (const auto &heading: std::as_const(headings))
    {
        const int level = qBound(1, heading["level"].toInt(), 6);
        if (level >= base + TocDepth)
            continue;
        QString title;
        for (const QJsonValue span: heading["spans"].toArray())
            title += span["text"].toString();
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
    setVisible(!_entries.isEmpty());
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
    int available = window()->height() - TocReservedHeight;
    if (_popup)
    {
        const int rem = window()->width() < UiMetrics::Viewport::Medium ? UiMetrics::Viewport::CompactRem
                                                                        : UiMetrics::Viewport::NormalRem;
        _close->setFixedSize(2 * rem, 2 * rem);
        _close->move(width() - Sidebar::Padding - _close->width(), TocHeaderPadding);
        const int header = _close->height() + 2 * TocHeaderPadding;
        const int padding = Sidebar::RowInset;
        layout()->setContentsMargins(padding, header + padding, padding, padding);
        available = qMin(qRound(window()->height() * TocPopupRatio), rem * TocPopupHeightRem) - header - 2 * padding;
    }
    else
    {
        layout()->setContentsMargins(Sidebar::Padding, Sidebar::Padding, Sidebar::Padding, Sidebar::Padding);
    }
    _scroll->setFixedHeight(qMin(qMax(TocRow, available), _scroll->widget()->sizeHint().height()));
}

void ArticleToc::resizeEvent(QResizeEvent *event)
{
    SidebarCard::resizeEvent(event);
    if (_popup)
        _close->move(width() - Sidebar::Padding - _close->width(), TocHeaderPadding);
}

void ArticleToc::paintEvent(QPaintEvent *event)
{
    if (!_popup)
        return SidebarCard::paintEvent(event);

    const auto &colors = Palette::instance();
    const int header = _close->height() + 2 * TocHeaderPadding;
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(colors[ColorRole::SurfaceContainerHigh]);
    painter.setPen(colors[ColorRole::OutlineVariant]);
    painter.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), TocPopupRadius, TocPopupRadius);
    painter.drawLine(0, header, width(), header);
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
    if (watched == window() && event->type() == QEvent::Resize)
        updateHeight();
    if (_toggle && watched == _toggle->parentWidget() && event->type() == QEvent::Resize)
    {
        updateHeight();
        placePopup();
    }
    return SidebarCard::eventFilter(watched, event);
}
