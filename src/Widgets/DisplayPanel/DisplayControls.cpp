#include "DisplayControls.h"
#include "Widgets/RoundedRect.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"

#include <QButtonGroup>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmapCache>
#include <QSvgRenderer>

namespace D = UiMetrics::Display;

namespace DisplayControls
{
    Slider::Slider(Field field, const QString &label, QWidget *parent) :
        QSlider(Qt::Horizontal, parent),
        _field(field)
    {
        setAccessibleName(label);
        if (field == Hue)
            setRange(0, UiMetrics::ThemeColors::HueCount);
        else if (field == Scale)
            setRange(qRound(D::TextureScaleMin * 10), qRound(D::TextureScaleMax * 10));
        else
            setRange(5, 25);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        connect(this, &QSlider::valueChanged, this, [this] { applyValue(false); });
        auto &settings = DisplaySettings::instance();
        const auto sync = [this, &settings] {
            const auto &o = settings.options();
            const QSignalBlocker blocker(this);
            setValue(_field == Hue     ? o.hue
                     : _field == Scale ? qRound(o.textureScale * 10)
                                       : qRound(o.textureOpacity * 100));
        };
        connect(&settings, &DisplaySettings::changed, this, sync);
        sync();
    }

    void Slider::applyValue(bool reset)
    {
        auto &settings = DisplaySettings::instance();
        auto next = settings.options();
        const auto &defaults = settings.defaults();
        if (_field == Hue)
            next.hue = reset ? defaults.hue : value();
        else if (_field == Scale)
            next.textureScale = reset ? defaults.textureScale : value() / 10.;
        else
            next.textureOpacity = reset ? defaults.textureOpacity : value() / 100.;
        settings.apply(next);
    }

    void Slider::paintEvent(QPaintEvent *)
    {
        const auto &colors = Palette::instance();
        const qreal scale = height() / qreal(D::TrackHeight);
        const qreal w = width() / scale;
        const qreal x = w * (value() - minimum()) / (maximum() - minimum());
        const bool narrow = isSliderDown() || (hasFocus() && !underMouse());
        const qreal gap = narrow ? 7 : 8;
        QPainter p(this);
        p.scale(scale, scale);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        QBrush active(colors[ColorRole::Primary]), inactive(colors[ColorRole::SecondaryContainer]);
        if (_field == Hue)
        {
            const auto &stops = colors.groupTheme().second == Theme::Dark ? D::DarkTrack : D::LightTrack;
            QLinearGradient gradient(0, 0, w, 0);
            for (int i = 0; i < int(stops.size()); ++i)
                gradient.setColorAt(qreal(i) / (stops.size() - 1), QColor::fromRgb(stops[i]));
            active = inactive = QBrush(gradient);
        }
        if (x > gap)
        {
            const auto r = qMin(8., (x - gap) / 2);
            p.fillPath(UiShape::corners({0, 6, x - gap, 16}, r, qMin(r, 2.), qMin(r, 2.), r), active);
        }
        if (w - x > gap)
        {
            const auto r = qMin(8., (w - x - gap) / 2);
            p.fillPath(UiShape::corners({x + gap, 6, w - x - gap, 16}, qMin(r, 2.), r, r, qMin(r, 2.)), inactive);
        }
        p.setBrush(colors[ColorRole::Primary]);
        const qreal half = narrow ? 1 : 2;
        p.drawRoundedRect(QRectF(qBound(0., x - half, w - 2 * half), 0, 2 * half, 28), half, half);
        if (qAbs(w - 8 - x) >= gap + 2)
        {
            p.setBrush(colors[_field == Hue ? ColorRole::Surface : ColorRole::Primary]);
            p.drawEllipse(QPointF(w - 8, 14), 2, 2);
        }
    }

    void Slider::seek(qreal x)
    {
        const int next = qBound(minimum(), minimum() + qRound(x / width() * (maximum() - minimum())), maximum());
        // 站点默认浓度允许超出面板范围，点击已钳制的端点也应应用该值。
        if (next == value())
            applyValue(false);
        else
            setValue(next);
    }

    void Slider::mousePressEvent(QMouseEvent *event)
    {
        if (event->button() == Qt::LeftButton)
        {
            setSliderDown(true);
            seek(event->position().x());
            update();
        }
    }

    void Slider::mouseMoveEvent(QMouseEvent *event)
    {
        if (isSliderDown())
            seek(event->position().x());
    }

    void Slider::mouseReleaseEvent(QMouseEvent *)
    {
        setSliderDown(false);
        update();
    }

    void Slider::mouseDoubleClickEvent(QMouseEvent *event)
    {
        if (event->button() == Qt::LeftButton)
            applyValue(true);
    }

    void Slider::wheelEvent(QWheelEvent *event)
    {
        event->ignore();
    }

    void Slider::keyPressEvent(QKeyEvent *event)
    {
        const int key = event->key();
        if ((event->modifiers() & Qt::ShiftModifier) && key >= Qt::Key_Left && key <= Qt::Key_Down)
            setValue(value() + (key == Qt::Key_Left || key == Qt::Key_Down ? -10 : 10));
        else
            QSlider::keyPressEvent(event);
    }

    Button::Button(QWidget *parent, int rem, Kind kind, const QString &label, Icon icon) :
        QAbstractButton(parent),
        _scale(rem / qreal(UiMetrics::Viewport::NormalRem)),
        _kind(kind),
        _icon(icon)
    {
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setText(label);
        setAccessibleName(label);
        setCheckable(kind != Reset && kind != Close && kind != Action);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_Hover);
    }

    void Button::keyPressEvent(QKeyEvent *event)
    {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
            return click();
        if (!group())
            return QAbstractButton::keyPressEvent(event);
        const auto items = group()->buttons();
        const int count = int(items.size());
        const int step = _kind == Style || _kind == Texture ? 3 : 1;
        int index = int(items.indexOf(this));
        switch (event->key())
        {
            case Qt::Key_Left:
                --index;
                break;
            case Qt::Key_Right:
                ++index;
                break;
            case Qt::Key_Up:
                index -= step;
                break;
            case Qt::Key_Down:
                index += step;
                break;
            case Qt::Key_Home:
                index = 0;
                break;
            case Qt::Key_End:
                index = count - 1;
                break;
            default:
                return QAbstractButton::keyPressEvent(event);
        }
        auto *next = items[(index + count) % count];
        next->setFocus(Qt::TabFocusReason);
        next->click();
    }

    // 等高线与波浪线复用页面蒙版，按参考预览的固定周期居中重复，独立于页面缩放及浓度。
    static QPixmap previewTile(const QString &name, QColor color, qreal dpr)
    {
        const auto key = QString("texture-preview:%1:%2:%3").arg(name, color.name()).arg(dpr);
        QPixmap tile;
        if (!QPixmapCache::find(key, &tile))
        {
            const QSize size(64, name == "topography" ? 64 : 13);
            tile = QPixmap(size * dpr);
            tile.fill(Qt::transparent);
            QPainter p(&tile);
            QSvgRenderer svg(QString(ResourcePath::Local::Texture).arg(name));
            svg.render(&p, QRectF(tile.rect()));
            p.setCompositionMode(QPainter::CompositionMode_SourceIn);
            p.fillRect(tile.rect(), color);
            p.end();
            tile.setDevicePixelRatio(dpr);
            QPixmapCache::insert(key, tile);
        }
        return tile;
    }

    void Button::paintPreview(QPainter &p, QRectF box, QColor ink) const
    {
        const auto &colors = Palette::instance();
        const auto mid = box.center().x();
        if (_kind == Style)
        {
            QPainterPath pill;
            pill.addRoundedRect({mid - 22, 12, 44, 22}, 11, 11);
            p.save();
            p.setClipPath(pill);
            qreal x = mid - 22;
            for (const auto role: {ColorRole::Primary, ColorRole::Secondary, ColorRole::Tertiary})
            {
                p.fillRect(QRectF(x, 12, 15, 22), colors.preview(objectName(), role));
                x += 44. / 3;
            }
            p.restore();
            p.setBrush(Qt::NoBrush);
            p.setPen(colors[ColorRole::OutlineVariant]);
            p.drawPath(pill);
            return;
        }

        const QRectF preview(4, 8, box.width() - 8, 44);
        const qreal radius = isChecked() ? 22 : 12;
        p.setBrush(colors[ColorRole::SurfaceContainerLowest]);
        p.drawRoundedRect(preview, radius, radius);
        if (_icon == Icon::Block)
        {
            SvgIcon::paint(p, _icon, {mid - 12, 18, 24, 24}, ink);
            return;
        }
        p.save();
        p.setOpacity(.85);
        const auto area = preview.adjusted(4, 4, -4, -4);
        const auto primary = colors[ColorRole::Primary];
        if (_icon == Icon::Count)
        {
            const auto tile = previewTile(objectName(), primary, devicePixelRatioF());
            const auto half = tile.deviceIndependentSize() / 2;
            QPainterPath clip;
            clip.addRoundedRect(preview, radius, radius);
            p.setClipPath(clip);
            p.drawTiledPixmap(area, tile, area.center() - area.topLeft() - QPointF(half.width(), half.height()));
        }
        else
        {
            QRectF art(QPointF(), QSizeF(130, 56).scaled(area.size(), Qt::KeepAspectRatio));
            art.moveCenter(area.center());
            SvgIcon::paint(p, _icon, art, primary);
        }
        p.restore();
    }

    void Button::paintEvent(QPaintEvent *)
    {
        const auto &colors = Palette::instance();
        auto ink =
            colors[isChecked() || _kind == Reset ? ColorRole::OnSecondaryContainer : ColorRole::OnSurfaceVariant];
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(_scale, _scale);
        QRectF box(0, 0, width() / _scale, height() / _scale);
        p.setPen(Qt::NoPen);
        if (_kind == Motion)
        {
            const auto track = colors[isChecked() ? ColorRole::Primary : ColorRole::SurfaceContainerHighest];
            const auto knob = colors[isChecked() ? ColorRole::OnPrimary : ColorRole::Outline];
            p.setPen(QPen(hasFocus() ? colors[ColorRole::Primary] : isChecked() ? track : knob, 2));
            p.setBrush(track);
            p.drawRoundedRect(box.adjusted(1, 1, -1, -1), 16, 16);
            const QPointF center(isChecked() ? box.width() - 16 : 16, box.center().y());
            p.setBrush(knob);
            p.setPen(Qt::NoPen);
            p.drawEllipse(center, 12, 12);
            SvgIcon::paint(p, isChecked() ? Icon::Check : Icon::Close, {center - QPointF(8, 8), QSizeF(16, 16)}, track);
            return;
        }

        const bool cell = _kind == Style || _kind == Texture;
        if (_kind == Tab)
            box.setHeight(qMin(32., box.height()));
        box.moveCenter(QPointF(width(), height()) / (2 * _scale));
        const qreal radius = cell ? (isDown() ? 8 : isChecked() ? 28 : 16) : _kind == Tab ? 12 : box.height() / 2;
        QPainterPath shape;
        if (_kind == Segment && !isChecked())
        {
            const bool first = group()->buttons().front() == this;
            const auto inner = isDown() ? 4. : 8.;
            const auto left = first ? radius : inner, right = first ? inner : radius;
            shape = UiShape::corners(box, left, right, right, left);
        }
        else
            shape.addRoundedRect(box, radius, radius);
        if (!isEnabled())
        {
            ink = colors[ColorRole::OnSurface];
            auto disabled = ink;
            disabled.setAlphaF(.1);
            ink.setAlphaF(.38);
            p.fillPath(shape, disabled);
        }
        else if (isChecked() || _kind == Reset)
            p.fillPath(shape, colors[ColorRole::SecondaryContainer]);
        else if (cell || _kind == Segment)
            p.fillPath(shape, colors[ColorRole::SurfaceContainerHighest]);
        else if (_kind == Action)
            ink = colors[ColorRole::Primary];
        if (isEnabled() && (underMouse() || isDown() || hasFocus()))
        {
            auto hover = ink;
            hover.setAlphaF(isDown() ? UiMetrics::TopBar::PressedOpacity : UiMetrics::TopBar::HoverOpacity);
            p.fillPath(shape, hover);
        }
        if (_kind == Close)
        {
            SvgIcon::paint(p, Icon::Close, {box.center() - QPointF(12, 12), QSizeF(24, 24)}, ink);
            return;
        }
        int fontSize = D::LabelFont;
        if (cell)
        {
            paintPreview(p, box, ink);
            fontSize = _kind == Style ? D::OptionFont : 12;
            box = QRectF(2, _kind == Style ? 42. : 60., box.width() - 4, 16);
        }
        p.setFont(UiFont::make(fontSize, cell && isChecked() ? QFont::DemiBold : QFont::Medium));
        p.setPen(ink);
        const bool check = _kind == Segment && isChecked();
        const int prefix = check ? 20 : _kind == Reset ? 26 : 0;
        const auto label = QFontMetricsF(p.font()).elidedText(text(), Qt::ElideRight, box.width() - prefix - 4);
        if (prefix)
        {
            const qreal x = box.center().x() - (QFontMetricsF(p.font()).horizontalAdvance(label) + prefix) / 2;
            const qreal side = check ? 16 : 18;
            SvgIcon::paint(p, check ? Icon::Check : Icon::Restart, {x, box.center().y() - side / 2, side, side}, ink);
        }
        p.drawText(box.adjusted(prefix, 0, 0, 0), Qt::AlignCenter, label);
    }
} // namespace DisplayControls
