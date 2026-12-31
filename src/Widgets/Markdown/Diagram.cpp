#include "Diagram.h"
#include "CodeBlock.h"
#include "Document.h"
#include "DiagramTheme.h"
#include "MediaControls.h"
#include <QApplication>
#include <cmath>
#include <QJsonObject>
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSvgRenderer>
#include <QVariantAnimation>
#include <QPinchGesture>

namespace Markdown
{
    using namespace Metrics;
    namespace
    {
        constexpr int Inset = Gap + 1, ToolbarHeight = 40, DialogBar = 56;
        constexpr qreal ZoomStep = 1.25, MinZoom = .5, MaxZoom = 8, PanLimit = .4;

        void surface(QPainter &p, const QRect &rect, const Style &s)
        {
            p.setPen(s.outline);
            p.setBrush(s.lowest);
            p.drawRoundedRect(QRectF(rect).adjusted(.5, .5, -.5, -.5), Gap, Gap);
        }
    } // namespace

    // 两个视口共享矢量内容，分别维护缩放和平移。只在实际绘制时解析新主题。
    struct DiagramData
    {
        Style style;
        QSizeF size;
        QString title;
        QByteArray svg, rendered;
        QSvgRenderer renderer;
        bool dirty = true, loaded = false;

        void prepare()
        {
            if (!dirty)
                return;
            dirty = false;
            const auto next = themedDiagram(svg, style);
            if (next != rendered)
            {
                rendered = next;
                renderer.load(rendered);
            }
        }
    };

    class DiagramCanvas final : public QWidget
    {
    public:
        DiagramCanvas(QWidget *parent, std::shared_ptr<DiagramData> data, bool fullscreen) :
            QWidget(parent),
            _data(std::move(data)),
            _fullscreen(fullscreen)
        {
            setAccessibleName(_data->title);
            setFocusPolicy(Qt::StrongFocus);
            grabGesture(Qt::PinchGesture);
            _animation.setDuration(250);
            _animation.setEasingCurve(QEasingCurve::OutCubic);
            connect(&_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
                const auto t = value.toReal();
                transform(_from + (_target - _from) * t, _startPan * (1 - t) + _targetPan * t);
            });
            transform(1, {});
        }

        bool isFullscreen() const
        {
            return _fullscreen;
        }

        void adjustZoom(qreal factor)
        {
            const auto zoom = factor ? qBound(MinZoom, _target * factor, MaxZoom) : 1.;
            _animation.stop();
            _from = _zoom;
            _startPan = _pan;
            _target = zoom;
            _targetPan = factor ? _pan * (zoom / _zoom) : QPointF();
            if (_data->style.reduceMotion)
                transform(zoom, _targetPan);
            else
            {
                _animation.setStartValue(0.);
                _animation.setEndValue(1.);
                _animation.start();
            }
        }

    private:
        bool pannable() const
        {
            return _fullscreen || _zoom > 1.001;
        }
        void transform(qreal zoom, QPointF pan)
        {
            _zoom = zoom;
            const auto dx = width() * PanLimit, dy = height() * PanLimit;
            _pan = pannable() ? QPointF(qBound(-dx, pan.x(), dx), qBound(-dy, pan.y(), dy)) : QPointF();
            setCursor(_drag ? Qt::ClosedHandCursor : pannable() ? Qt::OpenHandCursor : Qt::ArrowCursor);
            update();
        }
        void zoomAt(QPointF point, qreal factor)
        {
            _animation.stop();
            const auto offset = point - QRectF(rect()).center();
            _target = qBound(MinZoom, _zoom * factor, MaxZoom);
            transform(_target, offset + (_pan - offset) * (_target / _zoom));
        }
        bool event(QEvent *event) override
        {
            if (event->type() == QEvent::Gesture)
            {
                auto *gestures = static_cast<QGestureEvent *>(event);
                if (auto *pinch = static_cast<QPinchGesture *>(gestures->gesture(Qt::PinchGesture)))
                {
                    zoomAt(mapFromGlobal(pinch->centerPoint()), pinch->scaleFactor());
                    gestures->accept(pinch);
                    return true;
                }
            }
            return QWidget::event(event);
        }
        void resizeEvent(QResizeEvent *) override
        {
            _animation.stop();
            transform(_target, {});
        }
        void wheelEvent(QWheelEvent *event) override
        {
            if (!_fullscreen && !(event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier)))
                return event->ignore();
            const int dy = event->angleDelta().y();
            zoomAt(event->position(), std::pow(ZoomStep, dy / 120.));
            event->accept();
        }
        void mousePressEvent(QMouseEvent *event) override
        {
            if (event->button() != Qt::LeftButton || !pannable())
                return;
            _animation.stop();
            _target = _zoom;
            _drag = true;
            _origin = event->position() - _pan;
            setCursor(Qt::ClosedHandCursor);
        }
        void mouseMoveEvent(QMouseEvent *event) override
        {
            if (_drag)
                transform(_zoom, event->position() - _origin);
        }
        void mouseReleaseEvent(QMouseEvent *) override
        {
            _drag = false;
            transform(_zoom, _pan);
        }
        void paintEvent(QPaintEvent *) override
        {
            _data->prepare();
            QPainter p(this);
            p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
            if (_fullscreen)
            {
                QPainterPath path;
                path.addRoundedRect(rect(), Gap, Gap);
                p.setClipPath(path);
            }
            if (!_data->renderer.isValid())
            {
                p.setPen(_data->style.muted);
                p.drawText(rect(), Qt::AlignCenter, _data->loaded ? tr("图表加载失败") : QStringLiteral("…"));
                return;
            }
            auto fit = qMin(width() / _data->size.width(), height() / _data->size.height());
            if (!_fullscreen)
                fit = qMin(1., fit);
            QRectF box({}, _data->size * (fit * _zoom));
            box.moveCenter(QRectF(rect()).center() + _pan);
            _data->renderer.render(&p, box);
        }

        std::shared_ptr<DiagramData> _data;
        const bool _fullscreen;
        bool _drag = false;
        qreal _zoom = 1, _from = 1, _target = 1;
        QPointF _pan, _origin, _startPan, _targetPan;
        QVariantAnimation _animation;
    };

    namespace
    {
        class Toolbar final : public QWidget
        {
        public:
            Toolbar(QWidget *parent, const Style &style, DiagramCanvas *canvas, std::function<void()> action) :
                QWidget(parent),
                _style(style)
            {
                const bool dialog = canvas && canvas->isFullscreen();
                const int size = dialog ? 40 : 32, gap = dialog ? 4 : 0;
                const int count = canvas ? 4 : 1;
                const int height = dialog ? DialogBar : ToolbarHeight;
                setFixedSize(8 + count * size + (count - 1) * gap, height);
                int x = 4;
                auto add = [&](Icon icon, const QString &label, auto click) {
                    auto *button = new MediaButton(this, style, icon, label);
                    button->setGeometry(x, (height - size) / 2, size, size);
                    connect(button, &QAbstractButton::clicked, this, click);
                    x += size + gap;
                };
                if (!canvas)
                {
                    add(Icon::More, tr("图表控件"), action);
                    return;
                }
                add(Icon::ZoomIn, tr("放大"), [canvas] { canvas->adjustZoom(ZoomStep); });
                add(Icon::ZoomOut, tr("缩小"), [canvas] { canvas->adjustZoom(1 / ZoomStep); });
                add(Icon::FitScreen, tr("重置视图"), [canvas] { canvas->adjustZoom(0); });
                add(dialog ? Icon::Close : Icon::Fullscreen, dialog ? tr("关闭全屏") : tr("打开全屏"), action);
            }

        private:
            void paintEvent(QPaintEvent *) override
            {
                QPainter p(this);
                p.setRenderHint(QPainter::Antialiasing);
                p.setPen(Qt::NoPen);
                p.setBrush(_style.primaryContainer);
                p.drawRoundedRect(rect(), height() / 2., height() / 2.);
            }
            const Style &_style;
        };
    } // namespace

    class DiagramDialog final : public MediaOverlay
    {
    public:
        DiagramDialog(Diagram *owner, std::shared_ptr<DiagramData> data) :
            MediaOverlay(owner),
            _data(std::move(data))
        {
            setAccessibleName(tr("全屏图表：%1").arg(_data->title));
            _canvas = new DiagramCanvas(this, _data, true);
            _toolbar = new Toolbar(this, _data->style, _canvas, [this] { close(); });
            _close = new MediaButton(this, _data->style, Icon::Close, tr("关闭"));
            connect(_close, &QAbstractButton::clicked, this, &QWidget::close);
            open();
        }

    private:
        QRect panel() const
        {
            return rect().adjusted(Gap, Gap, -Gap, -Gap);
        }
        void resizeEvent(QResizeEvent *) override
        {
            const auto content = panel().adjusted(Gap, Gap, -Gap, -Gap);
            _close->setGeometry(content.right() - 35, content.y(), 36, 36);
            _toolbar->move((width() - _toolbar->width()) / 2, content.bottom() + 1 - DialogBar);
            _canvas->setGeometry(content.adjusted(1, 36 + Medium + 1, -1, -DialogBar - Medium - 1));
        }
        void mousePressEvent(QMouseEvent *event) override
        {
            if (!panel().contains(event->pos()))
                close();
        }
        void paintEvent(QPaintEvent *) override
        {
            const auto &s = _data->style;
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            p.fillRect(rect(), QColor(0, 0, 0, 82));
            p.setBrush(s.high);
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(panel(), 28, 28);
            auto font = s.font;
            font.setPixelSize(qRound(1.375 * s.rem));
            p.setFont(font);
            p.setPen(s.text);
            const QRect header(2 * Gap, 2 * Gap, _close->x() - 3 * Gap, 36);
            p.drawText(header, Qt::AlignLeft | Qt::AlignVCenter,
                       p.fontMetrics().elidedText(accessibleName(), Qt::ElideRight, header.width()));
            surface(p, _canvas->geometry().adjusted(-1, -1, 1, 1), s);
        }
        std::shared_ptr<DiagramData> _data;
        DiagramCanvas *_canvas;
        Toolbar *_toolbar;
        MediaButton *_close;
    };

    Diagram::Diagram(const QJsonObject &block, const QString &heading, QWidget *parent) :
        QWidget(parent),
        _url(safeUrl(block["url"].toString(), Resource::Diagram)),
        _fallback(block["fallback"].toObject()),
        _data(std::make_shared<DiagramData>())
    {
        _data->size = QSizeF(block["width"].toDouble(), block["height"].toDouble());
        _data->title = block["title"].toString();
        if (_data->title.isEmpty())
            _data->title = heading.isEmpty() ? tr("图表控件") : heading;
        _canvas = new DiagramCanvas(this, _data, false);
        _more = new Toolbar(this, _data->style, nullptr, [this] { expand(true); });
        _toolbar = new Toolbar(this, _data->style, _canvas, [this] { openDialog(); });
        _toolbar->hide();
        if (_url.isEmpty() || _data->size.isEmpty() || _data->size.width() > 32768 || _data->size.height() > 32768)
            setDiagram(_url, {});
    }

    int Diagram::arrange(int width, const Style &style)
    {
        _data->style = style;
        if (_source)
        {
            _source->setStyle(style);
            const int h = _source->heightForWidth(width);
            _source->setGeometry(0, 0, width, h);
            return h;
        }
        _data->dirty = true;
        const auto w = qMax(1, width - 2 * Inset);
        const auto h = qMax(1, qRound(_data->size.height() * qMin(1., w / _data->size.width())));
        _canvas->setGeometry(Inset, Inset + ToolbarHeight, w, h);
        for (auto *bar: {_more, _toolbar})
            bar->move(width - Inset - bar->width(), Inset);
        update();
        if (_dialog)
            _dialog->update();
        return 2 * Inset + ToolbarHeight + h;
    }

    void Diagram::setDiagram(const QString &url, const QByteArray &svg)
    {
        if (url != _url || _source)
            return;
        _data->svg = svg;
        _data->dirty = _data->loaded = true;
        _data->prepare();
        if (!_data->renderer.isValid())
        {
            if (_dialog)
                _dialog->close();
            qApp->removeEventFilter(this);
            _canvas->hide();
            _more->hide();
            _toolbar->hide();
            _source = new CodeBlock(_fallback, this);
            connect(_source, &CodeBlock::heightChanged, this, &Diagram::heightChanged);
            _source->show();
            emit heightChanged();
            return;
        }
        _canvas->update();
        if (_dialog)
            _dialog->update();
    }

    void Diagram::paintEvent(QPaintEvent *)
    {
        if (_source)
            return;
        if (!_requested)
        {
            _requested = true;
            emit requested(_url);
        }
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        surface(p, rect(), _data->style);
    }

    void Diagram::expand(bool expanded)
    {
        if (expanded)
            qApp->installEventFilter(this);
        else
            qApp->removeEventFilter(this);
        _more->setVisible(!expanded);
        _toolbar->setVisible(expanded);
        if (isVisible())
        {
            auto *bar = expanded ? _toolbar : _more;
            bar->findChild<QAbstractButton *>()->setFocus();
        }
    }

    bool Diagram::eventFilter(QObject *object, QEvent *event)
    {
        if (_dialog)
            return false;
        if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape)
        {
            expand(false);
            return true;
        }
        if (event->type() == QEvent::MouseButtonPress)
        {
            auto *target = qobject_cast<QWidget *>(object);
            if (target && target != _canvas && target != _toolbar && !_toolbar->isAncestorOf(target))
                expand(false);
        }
        return false;
    }

    void Diagram::openDialog()
    {
        if (!_dialog)
            _dialog = new DiagramDialog(this, _data);
    }

    void Diagram::hideEvent(QHideEvent *)
    {
        if (_dialog)
            _dialog->close();
        if (!_toolbar->isHidden())
            expand(false);
    }
} // namespace Markdown
