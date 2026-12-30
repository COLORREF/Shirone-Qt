#include "TableDialog.h"
#include "Table.h"
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QScroller>

namespace Markdown
{
    using namespace Metrics;
    namespace
    {
        constexpr int MaxWidthRem = 90, PanelRadius = 28, CloseSize = 36;
        constexpr qreal TitleSize = 1.375, ScrimOpacity = .32;
    } // namespace

    TableDialog::TableDialog(Table *owner) :
        MediaOverlay(owner),
        _style(owner->_style),
        _area(new QScrollArea(this)),
        _table(new Table(owner->_rows, owner->_align, _area)),
        _close(new MediaButton(this, _style, Icon::Close, tr("关闭")))
    {
        setAccessibleName(tr("表格预览"));
        _area->setAccessibleName(accessibleName());
        _area->setFrameShape(QFrame::NoFrame);
        _area->setWidget(_table);
        _area->viewport()->setAutoFillBackground(false);
        _table->setAutoFillBackground(false);
        QScroller::grabGesture(_area->viewport(), QScroller::TouchGesture);
        connect(_close, &QAbstractButton::clicked, this, &QWidget::close);
        connect(_table, &Table::imageRequested, owner, &Table::imageRequested);
        connect(_table, &Table::heightChanged, this, &TableDialog::arrange);
        connect(_table, &Table::linkActivated, owner, [this, owner](const QString &href) {
            close();
            emit owner->linkActivated(href);
        });
        setStyle(_style);
        open();
        _area->setFocus();
    }

    void TableDialog::setStyle(const Style &style)
    {
        _style = style;
        _area->setStyleSheet(QString("QScrollBar{background:transparent} QScrollBar:vertical{width:%1px}"
                                     "QScrollBar:horizontal{height:%1px} QScrollBar::handle{background:%2;"
                                     "border-radius:4px;min-width:24px;min-height:24px}"
                                     "QScrollBar::add-line,QScrollBar::sub-line{width:0;height:0}")
                                 .arg(Small)
                                 .arg(style.outline.name()));
        if (isVisible())
            arrange();
    }

    void TableDialog::resizeEvent(QResizeEvent *)
    {
        arrange();
    }

    void TableDialog::arrange()
    {
        const int panelWidth = qMin(width() - 2 * Gap, MaxWidthRem * _style.rem);
        const int header = qMax(_style.touchTarget, CloseSize);
        const int available = qMax(1, panelWidth - 2 * Large);
        const int maxHeight = qMax(1, height() - 2 * (Gap + Large) - header - Medium);

        // 预览单独排版。先尝试铺满可用宽度，长表再为纵向滚动条预留空间。
        int h = _table->arrange(available, _style);
        if (h > maxHeight)
            h = _table->arrange(qMax(1, available - Small), _style);
        _table->resize(_table->_tableWidth, h);
        const int viewportHeight = qMin(maxHeight, h + (_table->width() > available ? Small : 0));
        _panel = QRect(0, 0, panelWidth, 2 * Large + header + Medium + viewportHeight);
        _panel.moveCenter(rect().center());
        _close->setGeometry(_panel.right() + 1 - Large - header, _panel.y() + Large, header, header);
        _area->setGeometry(_panel.x() + Large, _panel.y() + Large + header + Medium, available, viewportHeight);
        update();
    }

    void TableDialog::mousePressEvent(QMouseEvent *event)
    {
        if (!_panel.contains(event->pos()))
            close();
    }

    void TableDialog::paintEvent(QPaintEvent *)
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        auto shadow = _style.shadow;
        shadow.setAlphaF(ScrimOpacity);
        p.fillRect(rect(), shadow);
        p.setPen(Qt::NoPen);
        p.setBrush(_style.high);
        p.drawRoundedRect(_panel, PanelRadius, PanelRadius);
        p.setBrush(_style.lowest);
        p.drawRoundedRect(_area->geometry(), Radius, Radius);
        auto font = _style.font;
        font.setPixelSize(qRound(_style.rem * TitleSize));
        p.setFont(font);
        p.setPen(_style.text);
        const QRect title(_area->x(), _close->y(), _close->x() - _area->x(), _close->height());
        p.drawText(title, Qt::AlignLeft | Qt::AlignVCenter, accessibleName());
    }
} // namespace Markdown
