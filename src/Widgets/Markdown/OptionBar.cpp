#include "OptionBar.h"
#include "Document.h"
#include "InlineText.h"
#include <optional>
#include <QAbstractButton>
#include <QKeyEvent>
#include <QPainter>
#include <QScrollBar>
#include <QScroller>
#include <QSettings>

namespace Markdown
{
    using namespace Metrics;

    namespace
    {
        QSettings preferences()
        {
#ifdef Q_OS_WASM
            constexpr auto format = QSettings::WebLocalStorageFormat;
#else
            constexpr auto format = QSettings::NativeFormat;
#endif
            return QSettings(format, QSettings::UserScope, "Shirone", "Markdown");
        }
    } // namespace

    QString OptionBar::preference(const QString &group)
    {
        return preferences().value("tabs/" + group).toString();
    }

    void OptionBar::remember(const QString &group, const QString &value)
    {
        preferences().setValue("tabs/" + group, value);
    }

    class OptionBar::Tab final : public QAbstractButton
    {
    public:
        Tab(const QJsonObject &item, const Style &style, QWidget *parent) :
            QAbstractButton(parent),
            _style(style),
            _spans(displaySpans(item["spans"].toArray()))
        {
            const auto title = item["title"].toString();
            if (_spans.isEmpty())
                _spans.append(QJsonObject{{"text", title}});
            setText(title);
            setAccessibleName(title);
            setCursor(Qt::PointingHandCursor);
            setCheckable(true);
            setAutoExclusive(true);
        }

        int padding() const
        {
            return _style.narrow ? Small : Medium;
        }

        int measure()
        {
            auto style = _style;
            style.font.setWeight(QFont::Medium);
            style.text = isChecked() ? style.primary : style.muted;
            // 与表格共用单行小字号排版，按同一个 QTextLayout 的实际字宽取整。
            _label.emplace(_spans, style, 0, true);
            const int limit = TabWidthRem * style.rem;
            _label->layout(limit);
            const int natural = _label->idealWidth();
            setToolTip(natural > limit ? text() : QString());
            return qMin(natural, limit) + 2 * padding();
        }

        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            const auto color = isChecked() ? _style.primary : _style.muted;
            if (underMouse() || hasFocus())
            {
                p.setPen(hasFocus() ? QPen(_style.primary, 2) : QPen(Qt::NoPen));
                p.setBrush(_style.high);
                p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), Small, Small);
            }
            const auto label = rect().adjusted(padding(), 0, -padding(), 0);
            p.setPen(color);
            const QPoint origin(label.x(), (height() - _label->height()) / 2);
            if (_label->idealWidth() > label.width())
            {
                auto font = _style.font;
                font.setPixelSize(qRound(_style.rem * CodeSize));
                p.setFont(font);
                const auto ellipsis = QString(QChar(0x2026));
                const int end = label.width() - QFontMetrics(font).horizontalAdvance(ellipsis);
                p.drawText(label, Qt::AlignRight | Qt::AlignVCenter, ellipsis);
                p.save();
                p.setClipRect(label.adjusted(0, 0, end - label.width(), 0));
                _label->paint(p, _style, origin);
                p.restore();
            }
            else
                _label->paint(p, _style, origin);
            if (isChecked())
                p.fillRect(label.x(), height() - TabIndicator, label.width(), TabIndicator, color);
        }

    private:
        const Style &_style;
        QJsonArray _spans;
        std::optional<InlineText> _label;
    };

    OptionBar::OptionBar(const QJsonArray &items, const Style &style, QWidget *parent) :
        QScrollArea(parent),
        _style(style)
    {
        setFrameShape(QFrame::NoFrame);
        setFocusPolicy(Qt::NoFocus);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setWidget(new QWidget);
        widget()->setAutoFillBackground(false);
        viewport()->setAutoFillBackground(false);
        QScroller::grabGesture(viewport(), QScroller::TouchGesture);
        for (const auto &item: items)
        {
            auto *tab = new Tab(item.toObject(), style, widget());
            tab->installEventFilter(this);
            connect(tab, &Tab::clicked, this, [this, index = int(_tabs.size())] { emit chosen(index); });
            _tabs.append(tab);
        }
    }

    void OptionBar::arrange(const QRect &bounds, int selected)
    {
        setGeometry(bounds);
        const int inset = _style.narrow ? Bar : Small;
        int x = inset;
        for (int i = 0; i < _tabs.size(); ++i)
        {
            auto *tab = _tabs[i];
            tab->setChecked(i == selected);
            tab->setGeometry(x, Small, tab->measure(), height() - 2 * Small);
            tab->setFocusPolicy(i == selected ? Qt::StrongFocus : Qt::ClickFocus);
            x += tab->width();
        }
        widget()->resize(x + inset, height());
        show();
        ensureWidgetVisible(_tabs[selected], inset, 0);
    }

    bool OptionBar::eventFilter(QObject *target, QEvent *event)
    {
        if (event->type() != QEvent::KeyPress)
            return QScrollArea::eventFilter(target, event);
        const int count = _tabs.size();
        int next = 0;
        while (next < count && _tabs[next] != target)
            ++next;
        if (next == count)
            return QScrollArea::eventFilter(target, event);
        switch (static_cast<QKeyEvent *>(event)->key())
        {
            case Qt::Key_Left:
                next = (next + count - 1) % count;
                break;
            case Qt::Key_Right:
                next = (next + 1) % count;
                break;
            case Qt::Key_Home:
                next = 0;
                break;
            case Qt::Key_End:
                next = count - 1;
                break;
            case Qt::Key_Enter:
            case Qt::Key_Return:
                break;
            default:
                return false;
        }
        _tabs[next]->setFocus(Qt::TabFocusReason);
        _tabs[next]->click();
        return true;
    }

    void OptionBar::wheelEvent(QWheelEvent *event)
    {
        const auto delta = event->pixelDelta().isNull() ? event->angleDelta() : event->pixelDelta();
        auto *bar = horizontalScrollBar();
        const int previous = bar->value();
        bar->setValue(previous - (delta.x() ? delta.x() : delta.y()));
        event->setAccepted(previous != bar->value());
    }
} // namespace Markdown
