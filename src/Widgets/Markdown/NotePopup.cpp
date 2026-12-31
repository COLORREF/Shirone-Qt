#include "NotePopup.h"
#include "Layout.h"
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <algorithm>

namespace Markdown
{
    using namespace Metrics;

    NoteButton::NoteButton(QWidget *parent, const Style &style, const QString &label) :
        QAbstractButton(parent),
        _style(style)
    {
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
        setAccessibleName(label);
    }

    void NoteButton::paintEvent(QPaintEvent *)
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto center = QRectF(rect()).center();
        paintNoteMarker(p, _style, center);
        if (isDown() || underMouse())
        {
            auto tint = _style.onSecondaryContainer;
            tint.setAlphaF(isDown() ? .12 : .08);
            p.setBrush(tint);
            p.setPen(Qt::NoPen);
            p.drawEllipse(center, NoteSize / 2., NoteSize / 2.);
        }
        if (hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange))
        {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(_style.primary, 2));
            p.drawEllipse(QRectF(rect()).adjusted(1, 1, -1, -1));
        }
    }

    void NoteButton::keyPressEvent(QKeyEvent *event)
    {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
            click();
        else
            QAbstractButton::keyPressEvent(event);
    }

    NotePopup *NotePopup::open(QWidget *source, const QRect &anchor, const QJsonObject &note, const Style &style)
    {
        auto *popup = new NotePopup(source, anchor, note, style);
        popup->MediaOverlay::open();
        popup->_area->setFocus();
        return popup;
    }

    NotePopup::NotePopup(QWidget *source, const QRect &anchor, const QJsonObject &note, const Style &style) :
        MediaOverlay(source),
        _source(source),
        _anchor(anchor),
        _area(new QScrollArea(this)),
        _content(new View),
        _abbr(note["abbr"].toBool())
    {
        setAccessibleName(note["label"].toString());
        _area->setFrameShape(QFrame::NoFrame);
        _area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        _area->viewport()->setAutoFillBackground(false);
        _area->setWidget(_content);
        _content->setAutoFillBackground(false);
        source->installEventFilter(this);
        if (auto *host = qobject_cast<View *>(source->parentWidget()))
        {
            host->_layout->note = this;
            connect(_content, &View::imageRequested, host, &View::imageRequested);
            connect(_content, &View::diagramRequested, host, &View::diagramRequested);
        }
        connect(_content, &View::linkActivated, this, [this](const QString &href) {
            if (href.startsWith('#'))
            {
                const int y = _content->revealAnchor(href.mid(1));
                if (y >= 0)
                {
                    _area->verticalScrollBar()->setValue(y);
                    return;
                }
            }
            close();
            emit linkActivated(href);
        });
        // 复用正文的排版与选择逻辑，代码块可以独立换行、复制和折叠。
        auto blocks = note["blocks"].toArray();
        const QJsonArray title{QJsonObject{{"text", accessibleName()}, {"bold", true}}};
        if (!_abbr)
            blocks.prepend(QJsonObject{{"type", "paragraph"}, {"spans", title}});
        setStyle(style);
        // 注解正文已在宿主文档中解码。
        _content->renderBlocks(blocks);
        connect(_content, &View::layoutChanged, this, &NotePopup::arrange);
    }

    void NotePopup::setStyle(const Style &style)
    {
        _style = style;
        _style.body = _abbr ? AbbreviationBody : NoteBody;
        _style.muted = _abbr ? style.inverseText : style.text;
        _area->verticalScrollBar()->setStyleSheet(
            QString("QScrollBar{background:transparent;width:%1px} "
                    "QScrollBar::handle{background:%2;border-radius:%3px;min-height:%4px} "
                    "QScrollBar::add-line,QScrollBar::sub-line{height:0}")
                .arg(Small)
                .arg(style.outline.name())
                .arg(Bar)
                .arg(Large));
        _content->setStyle(_style);
    }

    void NotePopup::arrange()
    {
        if (!_source)
            return;
        const int dx = _abbr ? Small : Gap, dy = _abbr ? Bar : Gap;
        const int limit = _abbr ? AbbreviationWidthRem : NoteWidthRem;
        int w = qMin(limit * _style.rem, width() - 2 * Gap);
        // 短注解按文本自然宽度展开。嵌有列表、代码等容器时用足可用空间。
        const auto &layout = *_content->_layout;
        if (std::all_of(layout.roots.cbegin(), layout.roots.cend(),
                        [](const auto &node) { return node.data["type"] == "paragraph"; }))
        {
            int ideal = 0;
            for (const auto &paragraph: layout.paragraphs)
                ideal = qMax(ideal, paragraph.text.idealWidth());
            w = qMin(w, ideal + 2 * dx + 2);
        }
        const int maxHeight = qMin(NoteHeightRem * _style.rem, qMax(2 * Gap + 1, height() - 2 * (Large + Gap)));
        _content->setFixedWidth(qMax(1, w - 2 * dx));
        const int h = qMin(_content->height() + 2 * dy, maxHeight);
        const QRect anchor(_source->mapTo(parentWidget(), _anchor.topLeft()), _anchor.size());
        int x = anchor.left() + Gap;
        if (x + w + Gap > width())
            x = anchor.right() - Gap - w;
        int y = anchor.bottom() + Small;
        if (y + h + Gap > height())
            y = anchor.top() - Small - h;
        if (_abbr)
        {
            x = anchor.center().x() - w / 2;
            if (anchor.top() - Small - h >= Gap)
                y = anchor.top() - Small - h;
        }
        _panel = QRect(qBound(Gap, x, width() - Gap - w), qBound(Gap, y, qMax(Gap, height() - Gap - h)), w, h);
        _area->setGeometry(_panel.adjusted(dx, dy, -Small, -dy));
        update();
    }

    bool NotePopup::eventFilter(QObject *watched, QEvent *event)
    {
        if (watched == _source)
        {
            if (event->type() == QEvent::Hide)
                close();
            else if (event->type() == QEvent::Move)
                arrange();
        }
        return MediaOverlay::eventFilter(watched, event);
    }

    void NotePopup::resizeEvent(QResizeEvent *)
    {
        arrange();
    }

    void NotePopup::mousePressEvent(QMouseEvent *event)
    {
        if (!_panel.contains(event->pos()))
            close();
    }

    void NotePopup::paintEvent(QPaintEvent *)
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        if (_abbr)
        {
            p.setBrush(_style.inverseSurface);
            p.drawRoundedRect(_panel, Bar, Bar);
            return;
        }
        auto shadow = _style.shadow;
        const QRect offset = _panel.translated(0, Bar);
        for (int i = Small; i > 0; --i)
        {
            shadow.setAlphaF(.05 * (Small + 1 - i) / Small);
            p.setBrush(shadow);
            p.drawRoundedRect(offset.adjusted(-i, -i, i, i), Gap + i, Gap + i);
        }
        p.setPen(_style.outline);
        p.setBrush(_style.high);
        p.drawRoundedRect(QRectF(_panel).adjusted(.5, .5, -.5, -.5), Gap, Gap);
    }
} // namespace Markdown
