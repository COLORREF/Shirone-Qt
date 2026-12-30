#include "OptionBar.h"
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
        Tab(const QString &title, const Style &style, QWidget *parent) :
            QAbstractButton(parent),
            _style(style)
        {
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
            p.drawText(label, Qt::AlignCenter, fontMetrics().elidedText(text(), Qt::ElideRight, label.width()));
            if (isChecked())
                p.fillRect(label.x(), height() - 3, label.width(), 3, color);
        }

    private:
        const Style &_style;
    };

    OptionBar::OptionBar(const QStringList &titles, const Style &style, QWidget *parent) :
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
        for (const auto &title: titles)
        {
            auto *tab = new Tab(title, style, widget());
            tab->installEventFilter(this);
            connect(tab, &Tab::clicked, this, [this, index = int(_tabs.size())] { emit chosen(index); });
            _tabs.append(tab);
        }
    }

    void OptionBar::arrange(const QRect &bounds, int selected)
    {
        setGeometry(bounds);
        auto font = _style.font;
        font.setPixelSize(qRound(_style.rem * CodeSize));
        font.setWeight(QFont::Medium);
        const QFontMetrics fm(font);
        const int inset = _style.narrow ? Bar : Small;
        int x = inset;
        for (int i = 0; i < _tabs.size(); ++i)
        {
            auto *tab = _tabs[i];
            const int natural = fm.horizontalAdvance(tab->text());
            const int label = qMin(natural, 11 * _style.rem);
            tab->setFont(font);
            tab->setToolTip(natural > label ? tab->text() : QString());
            tab->setGeometry(x, Small, label + 2 * tab->padding(), height() - 2 * Small);
            tab->setFocusPolicy(i == selected ? Qt::StrongFocus : Qt::ClickFocus);
            tab->setChecked(i == selected);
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
