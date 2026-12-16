#include "DisplayPanel.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"

#include <QAbstractButton>
#include <QMouseEvent>
#include <QPainter>
#include <QSlider>

namespace D = UiMetrics::Display;
using Icon = UiMetrics::IconKind;
using Options = Home::DisplayOptions;

namespace
{
    // 所有子控件共用 16px 根字号的逻辑坐标，窄屏按 rem 缩放。
    constexpr int pageTop = D::ColorSection + D::SectionGap;
    constexpr int motionTop = pageTop + D::PageSection + D::SectionGap;
    constexpr int trackTop = D::SectionInset + D::HeadingHeight + 12;
    constexpr int stylesTop = trackTop + D::TrackHeight + 16 + D::LabelHeight + D::OptionGap;
    constexpr int specTop = D::ColorSection - D::SectionInset - D::SegmentHeight;
    constexpr int segmentLabel = D::LabelHeight + 6;
    constexpr int backgroundTop = pageTop + D::SectionInset + segmentLabel;
    constexpr int layoutTop = backgroundTop + D::SegmentHeight + 12 + segmentLabel;
    constexpr int texturesTop = pageTop + D::PageSection - D::SectionInset - 2 * D::TextureHeight - D::OptionGap;
    constexpr std::array segmentTops{specTop, backgroundTop, layoutTop};

    class HueSlider final : public QSlider
    {
    public:
        explicit HueSlider(QWidget *parent) :
            QSlider(Qt::Horizontal, parent)
        {
            setAccessibleName("主题色");
            setRange(0, UiMetrics::ThemeColors::HueCount);
            setSingleStep(D::HueStep);
            setCursor(Qt::PointingHandCursor);
            setFocusPolicy(Qt::StrongFocus);
        }

    private:
        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            const qreal scale = height() / qreal(D::TrackHeight);
            const auto &colors = Palette::instance();
            const auto &stops = colors.groupTheme().second == Theme::Dark ? D::DarkTrack : D::LightTrack;
            QLinearGradient gradient(0, 0, width(), 0);
            for (int i = 0; i < int(stops.size()); ++i)
                gradient.setColorAt(qreal(i) / (stops.size() - 1), QColor::fromRgb(stops[i]));
            p.setBrush(gradient);
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(rect(), 4 * scale, 4 * scale);
            const qreal x = 8 * scale + (width() - 16 * scale) * value() / maximum();
            auto outline = colors[ColorRole::OnSurface];
            outline.setAlphaF(hasFocus() ? 1 : .35);
            p.setPen(outline);
            p.setBrush(QColor::fromRgbF(1, 1, 1, isSliderDown() ? .6 : underMouse() ? .8 : .7));
            p.drawRoundedRect(QRectF(x - 4 * scale, 4 * scale, 8 * scale, 16 * scale), 2 * scale, 2 * scale);
        }

        void seek(qreal x)
        {
            const qreal inset = 8. * height() / D::TrackHeight;
            setValue(qRound((x - inset) / (width() - 2 * inset) * maximum() / singleStep()) * singleStep());
        }

        void mousePressEvent(QMouseEvent *event) override
        {
            if (event->button() == Qt::LeftButton)
            {
                setSliderDown(true);
                seek(event->position().x());
            }
        }

        void mouseMoveEvent(QMouseEvent *event) override
        {
            if (isSliderDown())
                seek(event->position().x());
        }

        void mouseReleaseEvent(QMouseEvent *) override
        {
            setSliderDown(false);
        }
        void wheelEvent(QWheelEvent *event) override
        {
            event->ignore();
        }
    };

    class OptionButton final : public QAbstractButton
    {
    public:
        enum Kind
        {
            Style,
            Texture,
            Segment,
            Motion,
            Reset
        };
        OptionButton(QWidget *parent, qreal scale, Kind kind, const QString &label, Icon icon = Icon::Count) :
            QAbstractButton(parent),
            _scale(scale),
            _kind(kind),
            _icon(icon)
        {
            setText(label);
            setCheckable(kind != Reset);
            setCursor(Qt::PointingHandCursor);
            setFocusPolicy(Qt::StrongFocus);
            setAttribute(Qt::WA_Hover);
        }

    private:
        void nextCheckState() override {} // 选中态单向同步自 DisplaySettings。

        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            p.scale(_scale, _scale);
            const QRectF box(0, 0, width() / _scale, height() / _scale);
            const auto &colors = Palette::instance();
            const auto ink = colors[isChecked() ? ColorRole::OnSecondaryContainer : ColorRole::OnSurfaceVariant];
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
                SvgIcon::paint(p, isChecked() ? Icon::Check : Icon::Close,
                               QRectF(center - QPointF(8, 8), QSizeF(16, 16)), track);
                return;
            }

            const int radius = _kind == Segment ? 8 : D::Radius;
            p.setPen(Qt::NoPen);
            if (isChecked())
            {
                p.setBrush(colors[ColorRole::SecondaryContainer]);
                p.drawRoundedRect(box, radius, radius);
            }
            if (underMouse() || isDown() || hasFocus())
            {
                auto hover = colors[ColorRole::OnSurface];
                hover.setAlphaF(isDown() ? UiMetrics::TopBar::PressedOpacity : UiMetrics::TopBar::HoverOpacity);
                p.setBrush(hover);
                p.drawRoundedRect(box, radius, radius);
            }
            if (_kind == Reset)
            {
                SvgIcon::paint(p, _icon, box.adjusted(6, 6, -6, -6), ink);
                return;
            }
            p.setPen(ink);
            if (_kind == Segment)
            {
                p.setFont(UiFont::make(D::SegmentFont, QFont::Medium));
                if (isChecked())
                {
                    const qreal left = box.center().x() - QFontMetricsF(p.font()).horizontalAdvance(text()) / 2 - 10;
                    SvgIcon::paint(p, Icon::Check, {left, box.center().y() - 8, 16, 16}, ink);
                }
                p.drawText(box.translated(isChecked() ? 10 : 0, 0), Qt::AlignCenter, text());
                return;
            }
            const qreal mid = box.center().x();
            if (_kind == Style)
            {
                auto stroke = colors[ColorRole::OnSurface];
                stroke.setAlphaF(.2);
                p.setPen(stroke);
                qreal x = mid - D::DotSize * 1.5 - 4;
                for (const auto role: {ColorRole::Primary, ColorRole::Secondary, ColorRole::Tertiary})
                {
                    p.setBrush(colors.preview(objectName(), role));
                    p.drawEllipse(QRectF(x, 8, D::DotSize, D::DotSize));
                    x += D::DotSize + 4;
                }
            }
            else
                SvgIcon::paint(p, _icon, {mid - D::SymbolSize / 2., 8, D::SymbolSize, D::SymbolSize}, ink);
            auto caption = UiFont::make(D::OptionFont, isChecked() ? QFont::Bold : QFont::Medium);
            if (isChecked())
                caption.setStyleName(UiMetrics::Font::RegularStyle);
            p.setFont(caption);
            p.setPen(ink);
            p.drawText(QRectF(0, box.height() - 24, box.width(), 16), Qt::AlignCenter,
                       QFontMetricsF(p.font()).elidedText(text(), Qt::ElideRight, box.width() - 4));
        }

        qreal _scale;
        Kind _kind;
        Icon _icon;
    };
} // namespace

DisplayPanel::DisplayPanel(int rem, QWidget *parent) :
    QWidget(parent),
    _scale(rem / qreal(UiMetrics::Viewport::NormalRem)),
    _slider(new HueSlider(this)),
    _reset(new OptionButton(this, _scale, OptionButton::Reset, "恢复默认", Icon::Reset)),
    _motion(new OptionButton(this, _scale, OptionButton::Motion, "减少动态效果"))
{
    setFixedHeight(qRound((motionTop + D::MotionSection) * _scale));
    auto &settings = DisplaySettings::instance();
    connect(_slider, &QSlider::valueChanged, this, [&settings](int hue) {
        auto next = settings.options();
        next.hue = hue;
        settings.apply(next);
    });
    connect(_reset, &QAbstractButton::clicked, &settings, &DisplaySettings::reset);
    connect(_motion, &QAbstractButton::clicked, this, [&settings] {
        auto next = settings.options();
        next.reduceMotion = !next.reduceMotion;
        settings.apply(next);
    });

    // 一个选项只修改对应字段，重置和外部更新复用相同的选中态同步逻辑。
    const auto option = [this, &settings](OptionButton::Kind kind, const QString &label, auto member, auto value,
                                          Icon icon = Icon::Count) {
        auto *button = new OptionButton(this, _scale, kind, label, icon);
        connect(button, &QAbstractButton::clicked, button, [&settings, member, value] {
            auto next = settings.options();
            next.*member = value;
            settings.apply(next);
        });
        const auto sync = [button, &settings, member, value] {
            button->setChecked(settings.options().*member == value);
        };
        connect(&settings, &DisplaySettings::changed, button, sync);
        sync();
        return button;
    };

    static const QHash<QString, QString> styleNames = {
        {"tonalSpot", "柔和"},    {"vibrant", "鲜艳"}, {"content", "内容"},
        {"expressive", "表现力"}, {"rainbow", "彩虹"}, {"fruitSalad", "水果沙拉"},
        {"monochrome", "单色"},   {"neutral", "中性"}, {"fidelity", "保真"}};
    for (const auto &style: Palette::instance().styles())
    {
        auto *button = option(OptionButton::Style, styleNames.value(style), &Options::style, style);
        button->setObjectName(style);
        _styles << button;
    }
    _segments << option(OptionButton::Segment, "MD3 2021", &Options::spec, QString("2021"))
              << option(OptionButton::Segment, "M3E 2025", &Options::spec, QString("2025"))
              << option(OptionButton::Segment, "纯色", &Options::banner, false)
              << option(OptionButton::Segment, "横幅", &Options::banner, true)
              << option(OptionButton::Segment, "列表", &Options::grid, false)
              << option(OptionButton::Segment, "网格", &Options::grid, true);
    const auto texture = [&](const QString &key, const QString &label, Icon icon) {
        _textures << option(OptionButton::Texture, label, &Options::texture, key, icon);
    };
    texture("none", "无纹理", Icon::Block);
    texture("starlight", "星芒光斑", Icon::Moments);
    texture("cyber-dots", "极客点阵", Icon::GridView);
    texture("topography", "流光等高线", Icon::Waves);
    texture("geometric", "几何晶体", Icon::Geometric);
    texture("sakura", "落樱微瓣", Icon::Flower);
    connect(&settings, &DisplaySettings::changed, this, &DisplayPanel::refresh);
    connect(&Palette::instance(), &Palette::appColorChange, this, [this] { update(); });
    refresh();
}

void DisplayPanel::refresh()
{
    const auto &settings = DisplaySettings::instance();
    const QSignalBlocker blocker(_slider);
    _slider->setValue(settings.options().hue);
    _reset->setVisible(settings.modified());
    _motion->setChecked(settings.options().reduceMotion);
    update();
}

void DisplayPanel::resizeEvent(QResizeEvent *)
{
    constexpr int inset = D::SectionInset;
    const qreal usable = width() / _scale - 2 * inset;
    const auto place = [this](QWidget *child, qreal x, int y, qreal w, int h) {
        child->setGeometry(QRectF(x * _scale, y * _scale, w * _scale, h * _scale).toRect());
    };
    place(_slider, inset, trackTop, usable, D::TrackHeight);
    place(_reset, inset + usable - D::HueWidth - 2 * D::HeadingHeight - 8, inset, D::HeadingHeight, D::HeadingHeight);
    place(_motion, inset + usable - D::SwitchWidth, motionTop + inset, D::SwitchWidth, D::SwitchHeight);
    const auto grid = [&](const auto &buttons, int top, int height) {
        const qreal w = (usable - 2 * D::OptionGap) / 3;
        for (int i = 0; i < buttons.size(); ++i)
            place(buttons[i], inset + (i % 3) * (w + D::OptionGap), top + (i / 3) * (height + D::OptionGap), w, height);
    };
    grid(_styles, stylesTop, D::StyleHeight);
    grid(_textures, texturesTop, D::TextureHeight);
    for (int i = 0; i < _segments.size(); ++i)
        place(_segments[i], inset + 2 + (i % 2) * (usable / 2 - 2), segmentTops[i / 2] + 2, usable / 2 - 2,
              D::SegmentHeight - 4);
}

void DisplayPanel::paintEvent(QPaintEvent *)
{
    const auto &colors = Palette::instance();
    const auto &options = DisplaySettings::instance().options();
    QPainter p(this);
    p.scale(_scale, _scale);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    const qreal w = width() / _scale;
    constexpr int left = D::SectionInset;
    const qreal right = w - left;
    const auto section = [&](int y, int h) {
        p.drawRoundedRect(QRectF(0, y, w, h), D::SectionRadius, D::SectionRadius);
    };
    p.setBrush(colors[ColorRole::SurfaceContainerHigh]);
    section(0, D::ColorSection);
    section(pageTop, D::PageSection);
    section(motionTop, D::MotionSection);
    p.setBrush(colors[ColorRole::SurfaceContainer]);
    for (int y: segmentTops)
        p.drawRoundedRect(QRectF(left, y, right - left, D::SegmentHeight), D::Radius, D::Radius);

    const qreal chip = right - D::HeadingHeight - 4 - D::HueWidth;
    const QRectF capsule(chip, left, D::HueWidth, D::HeadingHeight);
    p.drawRoundedRect(capsule, 14, 14);
    p.setBrush(colors[ColorRole::Primary]);
    p.drawRoundedRect(QRectF(left, left + 6, 4, 16), 2, 2);
    p.setPen(colors[ColorRole::OutlineVariant]);
    p.drawEllipse(QRectF(right - D::HeadingHeight, left, D::HeadingHeight, D::HeadingHeight));
    p.setPen(colors[ColorRole::OnSurface]);
    auto labelFont = UiFont::make(D::LabelFont, QFont::Bold);
    labelFont.setStyleName(UiMetrics::Font::RegularStyle);
    p.setFont(labelFont);
    p.drawText(capsule, Qt::AlignCenter, QString::number(options.hue));
    auto headingFont = UiFont::make(D::TitleFont, QFont::Bold);
    headingFont.setStyleName(UiMetrics::Font::RegularStyle);
    p.setFont(headingFont);
    const QRectF title(left + 12, left,
                       chip - left - 16 - (DisplaySettings::instance().modified() ? D::HeadingHeight : 0),
                       D::HeadingHeight);
    p.drawText(title, Qt::AlignVCenter, QFontMetricsF(p.font()).elidedText("主题色", Qt::ElideRight, title.width()));
    p.setFont(labelFont);
    SvgIcon::paint(p, Icon::MotionOff, {left, motionTop + 23, D::SymbolSize, D::SymbolSize},
                   colors[ColorRole::Primary]);
    p.drawText(QRectF(left + 26, motionTop, w - 2 * left - D::SwitchWidth - 26, D::MotionSection), Qt::AlignVCenter,
               "减少动态效果");
    p.setPen(colors[ColorRole::OnSurfaceVariant]);
    const auto label = [&](int y, const QString &text) {
        p.drawText(QRectF(left + 4, y, right - left - 4, D::LabelHeight), Qt::AlignVCenter, text);
    };
    label(stylesTop - 28, "配色风格");
    label(specTop - segmentLabel, "配色规范");
    label(backgroundTop - segmentLabel, "页面背景");
    label(layoutTop - segmentLabel, "布局");
    label(texturesTop - 28, "背景纹理");
}
