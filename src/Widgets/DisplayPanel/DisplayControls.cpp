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
            setRange(qRound(D::TextureScaleMin * D::ScaleUnits), qRound(D::TextureScaleMax * D::ScaleUnits));
        else
            setRange(D::MinOpacityPercent, D::MaxOpacityPercent);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        connect(this, &QSlider::valueChanged, this, [this] { applyValue(false); });
        auto &settings = DisplaySettings::instance();
        const auto sync = [this, &settings] {
            const auto &o = settings.options();
            const QSignalBlocker blocker(this);
            setValue(_field == Hue     ? o.hue
                     : _field == Scale ? qRound(o.textureScale * D::ScaleUnits)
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
            next.textureScale = reset ? defaults.textureScale : qreal(value()) / D::ScaleUnits;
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
        const qreal half = narrow ? D::ActiveThumbRadius : D::ThumbRadius;
        const qreal gap = D::ThumbGap + half;
        constexpr qreal top = (D::TrackHeight - D::RailHeight) / 2;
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
            const auto r = qMin(D::RailRadius, (x - gap) / 2);
            p.fillPath(UiShape::corners({0, top, x - gap, D::RailHeight}, r, qMin(r, D::RailInnerRadius),
                                        qMin(r, D::RailInnerRadius), r),
                       active);
        }
        if (w - x > gap)
        {
            const auto r = qMin(D::RailRadius, (w - x - gap) / 2);
            p.fillPath(UiShape::corners({x + gap, top, w - x - gap, D::RailHeight}, qMin(r, D::RailInnerRadius), r, r,
                                        qMin(r, D::RailInnerRadius)),
                       inactive);
        }
        p.setBrush(colors[ColorRole::Primary]);
        p.drawRoundedRect(QRectF(qBound(0., x - half, w - 2 * half), 0, 2 * half, D::TrackHeight), half, half);
        if (qAbs(w - D::RailRadius - x) >= gap + D::StopRadius)
        {
            p.setBrush(colors[_field == Hue ? ColorRole::Surface : ColorRole::Primary]);
            p.drawEllipse(QPointF(w - D::RailRadius, D::TrackHeight / 2), D::StopRadius, D::StopRadius);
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
        const int step = _kind == Style || _kind == Texture ? D::Columns : 1;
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
            const QSize size(D::TextureTileSize, name == "topography" ? D::TextureTileSize : D::WaveTileHeight);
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

    static QRectF centeredIcon(QPointF center, int side)
    {
        QRectF rect(0, 0, side, side);
        rect.moveCenter(center);
        return rect;
    }

    void Button::paintPreview(QPainter &p, QRectF box, QColor ink) const
    {
        const auto &colors = Palette::instance();
        const auto mid = box.center().x();
        if (_kind == Style)
        {
            QPainterPath pill;
            constexpr auto radius = D::StylePreviewHeight / 2.;
            const QRectF sample(mid - D::StylePreviewWidth / 2., D::StylePreviewTop, D::StylePreviewWidth,
                                D::StylePreviewHeight);
            pill.addRoundedRect(sample, radius, radius);
            p.save();
            p.setClipPath(pill);
            auto x = sample.left();
            constexpr std::array roles{ColorRole::Primary, ColorRole::Secondary, ColorRole::Tertiary};
            const auto stripe = sample.width() / roles.size();
            for (const auto role: roles)
            {
                p.fillRect(QRectF(x, sample.top(), qreal(qCeil(stripe)), sample.height()),
                           colors.preview(objectName(), role));
                x += stripe;
            }
            p.restore();
            p.setBrush(Qt::NoBrush);
            p.setPen(colors[ColorRole::OutlineVariant]);
            p.drawPath(pill);
            return;
        }

        constexpr int d = D::TexturePreviewInset;
        const QRectF preview(d, D::OptionGap, box.width() - 2 * d, D::TexturePreviewHeight);
        const qreal radius = isChecked() ? preview.height() / 2 : D::TexturePreviewRadius;
        p.setBrush(colors[ColorRole::SurfaceContainerLowest]);
        p.drawRoundedRect(preview, radius, radius);
        if (_icon == Icon::Block)
        {
            SvgIcon::paint(p, _icon, centeredIcon(preview.center(), D::ActionIcon), ink);
            return;
        }
        p.save();
        p.setOpacity(D::PreviewOpacity);
        const auto area = preview.adjusted(d, d, -d, -d);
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
            QRectF art(QPointF(),
                       QSizeF(D::TextureArtWidth, D::TextureArtHeight).scaled(area.size(), Qt::KeepAspectRatio));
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
            p.setPen(QPen(hasFocus() ? colors[ColorRole::Primary] : isChecked() ? track : knob, D::SwitchStroke));
            p.setBrush(track);
            constexpr int d = D::SwitchStroke / 2;
            const auto radius = box.height() / 2;
            p.drawRoundedRect(box.adjusted(d, d, -d, -d), radius, radius);
            const QPointF center(isChecked() ? box.width() - radius : radius, box.center().y());
            p.setBrush(knob);
            p.setPen(Qt::NoPen);
            p.drawEllipse(center, D::SwitchKnobRadius, D::SwitchKnobRadius);
            SvgIcon::paint(p, isChecked() ? Icon::Check : Icon::Close, centeredIcon(center, D::CheckIcon), track);
            return;
        }

        const bool cell = _kind == Style || _kind == Texture;
        if (_kind == Tab)
            box.setHeight(qMin(qreal(D::TabHeight), box.height()));
        box.moveCenter(QPointF(width(), height()) / (2 * _scale));
        const qreal radius = cell           ? (isDown()      ? D::PressedRadius
                                               : isChecked() ? D::LargeRadius
                                                             : D::CellRadius)
                             : _kind == Tab ? D::TabRadius
                                            : box.height() / 2;
        QPainterPath shape;
        if (_kind == Segment && !isChecked())
        {
            const bool first = group()->buttons().front() == this;
            const auto inner = isDown() ? D::SegmentPressedRadius : D::SegmentRadius;
            const auto left = first ? radius : inner, right = first ? inner : radius;
            shape = UiShape::corners(box, left, right, right, left);
        }
        else
            shape.addRoundedRect(box, radius, radius);
        if (!isEnabled())
        {
            ink = colors[ColorRole::OnSurface];
            auto disabled = ink;
            disabled.setAlphaF(D::DisabledFill);
            ink.setAlphaF(D::DisabledInk);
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
            hover.setAlphaF(isDown() ? D::PressedOpacity : D::HoverOpacity);
            p.fillPath(shape, hover);
        }
        if (_kind == Close)
        {
            SvgIcon::paint(p, Icon::Close, centeredIcon(box.center(), D::ActionIcon), ink);
            return;
        }
        int fontSize = D::LabelFont;
        if (cell)
        {
            paintPreview(p, box, ink);
            fontSize = _kind == Style ? D::OptionFont : D::TextureLabelFont;
            const int bottom =
                _kind == Style ? D::StylePreviewTop + D::StylePreviewHeight : D::OptionGap + D::TexturePreviewHeight;
            box = QRectF(D::LabelInset, bottom + D::OptionGap, box.width() - 2 * D::LabelInset, D::PreviewLabelHeight);
        }
        p.setFont(UiFont::make(fontSize, cell && isChecked() ? QFont::DemiBold : QFont::Medium));
        p.setPen(ink);
        const bool check = _kind == Segment && isChecked();
        const qreal side = check ? D::CheckIcon : D::ResetIcon;
        const int prefix = check ? D::CheckIcon + D::CheckGap : _kind == Reset ? D::ResetIcon + D::OptionGap : 0;
        const auto label =
            QFontMetricsF(p.font()).elidedText(text(), Qt::ElideRight, box.width() - prefix - 2 * D::LabelInset);
        if (prefix)
        {
            const qreal x = box.center().x() - (QFontMetricsF(p.font()).horizontalAdvance(label) + prefix) / 2;
            SvgIcon::paint(p, check ? Icon::Check : Icon::Restart, {x, box.center().y() - side / 2, side, side}, ink);
        }
        p.drawText(box.adjusted(prefix, 0, 0, 0), Qt::AlignCenter, label);
    }
} // namespace DisplayControls
