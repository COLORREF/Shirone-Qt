#include "TopBar.h"
#include "TopBarButton.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/ScrollArea/ScrollArea.h"
#include <QApplication>
#include <QGraphicsDropShadowEffect>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QSlider>
#include <QPainter>
#include <cmath>
#include <QVBoxLayout>

namespace M = UiMetrics::TopBar;
using Icon = UiMetrics::IconKind;
using Role = TopBarButton::Role;

// 同一条时间轴分别采样位移和透明度。缩放只作用于合成结果，避免动画中反复排版菜单文字。
class TopBarPanelEffect final : public QGraphicsDropShadowEffect
{
public:
    enum class Motion
    {
        None,
        Submenu,
        Search,
        Floating,
        Theme
    };

    TopBarPanelEffect(QWidget *panel, Motion motion, int rem) :
        QGraphicsDropShadowEffect(panel),
        _panel(panel),
        _motion(motion),
        _rem(rem)
    {
        connect(&_animation, &QVariantAnimation::valueChanged, this,
                [this](const QVariant &value) { applyFrame(value.toReal()); });
        connect(&_animation, &QVariantAnimation::finished, this, [this] {
            if (_closing)
                _panel->deleteLater();
        });
    }

    void reveal()
    {
        _bounds = _panel->geometry();
        if (_motion != Motion::None)
            animate(false);
        else
            _opacity = 1;
        _panel->show();
    }

    void dismiss()
    {
        _panel->setAttribute(Qt::WA_TransparentForMouseEvents);
        if (_motion == Motion::None)
        {
            _panel->hide();
            _panel->deleteLater();
            return;
        }
        animate(true);
    }

protected:
    void draw(QPainter *painter) override
    {
        painter->save();
        painter->setOpacity(_opacity);
        if (_scale < 1)
        {
            const auto image = sourcePixmap(Qt::LogicalCoordinates, nullptr, NoPad);
            const qreal dx = _motion == Motion::Theme ? _bounds.width() * (1 - _scale) / 2 : 0;
            painter->setRenderHint(QPainter::SmoothPixmapTransform);
            painter->translate(dx, 0);
            painter->scale(_scale, _scale);
            painter->drawPixmap(0, 0, image);
        }
        else if (_motion == Motion::Search)
            drawSource(painter);
        else
            QGraphicsDropShadowEffect::draw(painter);
        painter->restore();
    }

private:
    static QEasingCurve curve(const std::array<QPointF, 2> &points)
    {
        QEasingCurve easing(QEasingCurve::BezierSpline);
        easing.addCubicBezierSegment(points[0], points[1], {1, 1});
        return easing;
    }

    void animate(bool closing)
    {
        _animation.stop();
        _closing = closing;
        _from = _progress;
        _fromOpacity = _opacity;
        const bool theme = _motion == Motion::Theme;
        const bool search = _motion == Motion::Search;
        const bool longMotion = search || (theme && !closing);
        _movement = curve(longMotion ? M::Decelerate : theme ? M::Accelerate : M::Ease);
        _fade = curve(theme || search ? M::Standard : M::Ease);
        _animation.setDuration(longMotion ? M::TransitionMs : M::ShortMs);
        _animation.setStartValue(0.);
        _animation.setEndValue(1.);
        applyFrame(0);
        _animation.start();
    }

    void applyFrame(qreal t)
    {
        const qreal end = _closing ? 0 : 1;
        const qreal fadeTime = qMin(1., t * _animation.duration() / M::ShortMs);
        _progress = std::lerp(_from, end, _movement.valueForProgress(t));
        _opacity = std::lerp(_fromOpacity, end, _fade.valueForProgress(fadeTime));
        const qreal remaining = 1 - _progress;
        if (_motion == Motion::Search)
        {
            // 固定胶囊右边缘，左边缘从搜索按钮向导航区展开。
            const int width = qRound(std::lerp(_rem * M::ButtonRem, qreal(_bounds.width()), _progress));
            _panel->setGeometry(_bounds.adjusted(_bounds.width() - width, 0, 0, 0));
        }
        else if (_motion == Motion::Theme)
            _scale = std::lerp(M::ThemeClosedScale, 1., _progress);
        else
        {
            _panel->move(_bounds.topLeft() - QPoint(0, qRound(_rem * M::PanelOffsetRem * remaining)));
            if (_motion == Motion::Submenu)
                _scale = std::lerp(M::MenuClosedScale, 1., _progress);
        }
        update();
    }

    QWidget *_panel;
    Motion _motion;
    int _rem;
    QRect _bounds;
    QVariantAnimation _animation;
    QEasingCurve _movement, _fade;
    bool _closing = false;
    qreal _progress = 0, _from = 0, _fromOpacity = 0;
    qreal _opacity = 0, _scale = 1;
};

// 弹层也挂在视口，避免被栏高裁剪，桌面与 WASM 均不创建原生弹窗。
bool TopBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize)
        layoutButtons();
    if (event->type() == QEvent::Enter)
    {
        auto *button = dynamic_cast<TopBarButton *>(watched);
        const auto index = _links.indexOf(button);
        if (index >= 0 && !_data.links[index].children.isEmpty())
            openPanel(button);
        if (watched == _panel || watched == _anchor)
            _closeTimer.stop();
    }
    if (!_anchor)
        return false;

    if (event->type() == QEvent::Leave && (watched == _panel || watched == _anchor) && _links.contains(_anchor))
        _closeTimer.start(M::CloseDelayMs);
    if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape)
    {
        _anchor->setFocus();
        closePanel();
        return true;
    }
    if (event->type() == QEvent::MouseButtonPress)
    {
        auto *target = qobject_cast<QWidget *>(watched);
        if (target && target != _anchor && target != _panel && !_panel->isAncestorOf(target))
            closePanel();
    }
    return false;
}

void TopBar::closePanel()
{
    if (!_anchor)
        return;
    qApp->removeEventFilter(this);
    _closeTimer.stop();
    _anchor = nullptr;
    _panelEffect->dismiss();
    _panelEffect = nullptr;
    if (_scrim)
    {
        _scrim->hide();
        _scrim->deleteLater();
        _scrim = nullptr;
    }
    _panel = nullptr;
}

void TopBar::openPanel(TopBarButton *anchor)
{
    if (_anchor == anchor)
        return;
    closePanel();
    _anchor = anchor;
    const int rem = _metrics.rootFontSize();
    const int gap = qRound(rem * M::GapRem);
    const int inset = qRound(rem * M::MenuPaddingRem);
    auto *viewport = parentWidget();
    const bool drawer = anchor == _menu;
    const bool search = anchor == _search;
    const int index = _links.indexOf(anchor);
    using Motion = TopBarPanelEffect::Motion;
    auto motion = Motion::Floating;
    int w = M::MenuWidthRem * rem;
    int x = anchor->geometry().right() + 1 - w;
    int y = anchor->geometry().bottom() + 1 + gap;
    int radius = rem;
    int padding = inset;
    auto background = ColorRole::SurfaceContainer;
    if (drawer)
    {
        motion = Motion::None;
        _scrim = new QWidget(viewport);
        _scrim->setGeometry(viewport->rect());
        auto color = Palette::instance()[ColorRole::Scrim];
        color.setAlphaF(M::ScrimOpacity);
        QPalette palette;
        palette.setColor(QPalette::Window, color);
        _scrim->setPalette(palette);
        _scrim->setAutoFillBackground(true);
        _scrim->show();
        w = qMin(M::DrawerWidth, qRound(width() * M::DrawerRatio));
        x = y = 0;
        padding = qRound(rem * M::LinkPaddingRem);
        background = ColorRole::SurfaceContainerLow;
    }
    else if (index >= 0)
    {
        motion = Motion::Submenu;
        x = anchor->x();
        y -= 2 * gap;
    }
    else if (anchor == _theme)
    {
        motion = Motion::Theme;
        padding = M::ThemePaddingY;
        background = ColorRole::SurfaceContainerLow;
    }
    else if (anchor == _settings || (search && _metrics.stacked))
    {
        w = qMin(width() - 2 * rem, (search ? M::MobileSearchWidthRem : M::SettingsWidthRem) * rem);
        x = width() - w - qMax(0, (width() - UiMetrics::PageWidth) / 2) - (_metrics.compact || search ? rem : 0);
        y = _metrics.topBarHeight + (search ? rem : 0);
        padding = rem;
    }
    else if (search)
    {
        motion = Motion::Search;
        y = anchor->y();
        radius = anchor->height() / 2;
        padding = 0;
        background = ColorRole::SurfaceContainerHigh;
    }

    _panel = new QWidget(viewport);
    _panel->setObjectName("topBarPanel");
    auto *outer = new QVBoxLayout(_panel);
    outer->setSizeConstraint(QLayout::SetNoConstraint);
    outer->setContentsMargins(0, padding, 0, padding);
    auto *scroll = new ScrollArea(_panel);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    outer->addWidget(scroll);
    auto *body = new QWidget;
    auto *layout = new QVBoxLayout(body);
    const int horizontal = anchor == _theme ? M::ThemePaddingX : padding;
    layout->setContentsMargins(horizontal, 0, horizontal, 0);
    layout->setSpacing(0);
    layout->setAlignment(Qt::AlignTop);
    scroll->setWidget(body);
    body->setAutoFillBackground(false);
    QLineEdit *input = nullptr;
    if (search)
    {
        input = new QLineEdit(body);
        auto *symbol = new TopBarButton(Role::Action, _data.search, Icon::Search, input);
        symbol->setRem(rem);
        symbol->setFocusPolicy(Qt::NoFocus);
        symbol->setAttribute(Qt::WA_TransparentForMouseEvents);
        symbol->setGeometry(0, 0, anchor->height(), anchor->height());
        input->setPlaceholderText(_data.search);
        input->setFont(UiFont::make(rem, M::BodyWeight));
        input->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        input->setFrame(false);
        input->setTextMargins(anchor->height(), 0, rem, 0);
        input->setFixedHeight(anchor->height());
        layout->addWidget(input);
        connect(input, &QLineEdit::editingFinished, this, [this, panel = _panel] {
            if (_panel == panel)
                closePanel();
        });
    }
    else if (drawer || index >= 0)
        populateLinks(layout, drawer ? _data.links : _data.links[index].children, drawer);
    else if (anchor == _theme)
    {
        const int contentWidth = populateTheme(layout) + 2 * horizontal;
        w = qBound(M::ThemeMinWidthRem * rem, contentWidth, qRound(M::ThemeMaxWidthRem * rem));
        x = anchor->geometry().right() + 1 - w;
    }
    else
        populateSettings(layout);

    _panelEffect = new TopBarPanelEffect(_panel, motion, rem);
    auto *shadow = _panelEffect;
    shadow->setOffset(0, gap);
    shadow->setBlurRadius(rem);
    _panel->setGraphicsEffect(shadow);
    const auto restyle = [panel = _panel, background, shadow, radius, drawer] {
        const auto &colors = Palette::instance();
        auto shade = colors[ColorRole::Shadow];
        shade.setAlphaF(M::PressedOpacity);
        shadow->setColor(shade);
        panel->setStyleSheet(QStringLiteral("#topBarPanel { background: %1; border-radius: %2px; %3 }"
                                            "QLabel, QLineEdit { color: %4; background: transparent; }")
                                 .arg(colors[background].name())
                                 .arg(radius)
                                 .arg(drawer ? "border-top-left-radius:0; border-bottom-left-radius:0;" : "")
                                 .arg(colors[ColorRole::OnSurface].name()));
    };
    connect(&Palette::instance(), &Palette::appColorChange, _panel, restyle);
    restyle();
    const int available = viewport->height() - y;
    const int h = drawer ? available : qMin(available, layout->sizeHint().height() + 2 * padding);
    _panel->setGeometry(qBound(0, x, qMax(0, width() - w)), y, w, h);
    _panelEffect->reveal();
    qApp->installEventFilter(this);
    if (input)
        input->setFocus();
}

void TopBar::populateLinks(QVBoxLayout *layout, const QList<Home::NavLink> &links, bool drawer)
{
    const int rem = _metrics.rootFontSize();
    auto *body = layout->parentWidget();
    if (drawer)
    {
        const auto addLabel = [&](const QString &text, qreal size) {
            if (text.isEmpty())
                return;
            auto *label = new QLabel(text, body);
            label->setTextFormat(Qt::PlainText);
            label->setIndent(rem);
            label->setFont(UiFont::make(rem * size, M::BodyWeight, label));
            layout->addWidget(label);
        };
        addLabel(_data.title, M::DrawerTitleRem);
        addLabel(_data.subtitle, M::LabelRem);
        layout->addSpacing(rem);
    }
    const auto add = [&](const Home::NavLink &link, Role role) {
        auto *button = new TopBarButton(role, link.label, link.icon, body);
        button->setRem(rem);
        button->setLink(link);
        button->setSelected(selected(link, _active));
        button->setFixedHeight(role == Role::Menu    ? qRound(M::MenuRowRem * rem)
                               : role == Role::Child ? M::ChildRow
                                                     : M::DrawerRow);
        layout->addWidget(button);
        if (link.children.isEmpty())
            connect(button, &QAbstractButton::clicked, this, [this, url = link.url] { selectLink(url); });
        return button;
    };
    for (const auto &link: links)
    {
        auto *button = add(link, drawer ? Role::Drawer : Role::Menu);
        if (link.children.isEmpty())
            continue;
        button->setCheckable(true);
        button->setChecked(selected(link, _active));
        for (const auto &child: link.children)
        {
            auto *row = add(child, Role::Child);
            row->setVisible(button->isChecked());
            connect(button, &QAbstractButton::toggled, row, &QWidget::setVisible);
        }
    }
}

int TopBar::populateTheme(QVBoxLayout *layout)
{
    int contentWidth = 0;
    const auto add = [&](Icon icon, const QString &label) {
        auto *button = new TopBarButton(Role::ThemeItem, label, icon, layout->parentWidget());
        button->setRem(_metrics.rootFontSize());
        contentWidth = qMax(contentWidth, button->preferredWidth());
        button->setFixedHeight(M::ThemeRowRem * _metrics.rootFontSize());
        button->setSelected(themeIcon() == icon);
        layout->addWidget(button);
        connect(button, &QAbstractButton::clicked, this, [this, icon] {
            closePanel();
            selectTheme(icon);
        });
    };
    add(Icon::Sun, _data.lightLabel);
    add(Icon::Moon, _data.darkLabel);
    add(Icon::AutoTheme, _data.systemLabel);
    return contentWidth;
}

void TopBar::populateSettings(QVBoxLayout *layout)
{
    const int rem = _metrics.rootFontSize();
    auto *body = layout->parentWidget();
    auto *label = new QLabel(body);
    label->setFont(UiFont::make(rem * M::BrandFontRem, M::NavWeight, label));
    auto *slider = new QSlider(Qt::Horizontal, body);
    slider->setAccessibleName(tr("主题色"));
    slider->setRange(0, UiMetrics::ThemeColors::HueCount - 1);
    slider->setFixedHeight(2 * rem);
    auto *reset = new TopBarButton(Role::Menu, tr("恢复默认"), Icon::Repeat, body);
    reset->setRem(rem);
    reset->setFixedHeight(qRound(M::ButtonRem * rem));
    layout->setSpacing(rem / 2);
    layout->addWidget(label);
    layout->addWidget(slider);
    layout->addWidget(reset);
    auto &palette = Palette::instance();
    const auto refresh = [label, slider] {
        const auto &colors = Palette::instance();
        const QSignalBlocker blocker(slider);
        slider->setValue(colors.hue());
        label->setText(tr("主题色   %1°").arg(colors.hue()));
        QStringList stops;
        for (int i = 0; i <= M::HueStops; ++i)
        {
            const qreal t = qreal(i) / M::HueStops;
            const int hue = qRound(t * slider->maximum());
            stops << QStringLiteral("stop:%1 %2").arg(t).arg(colors.primaryForHue(hue).name());
        }
        slider->setStyleSheet(
            QStringLiteral("QSlider::groove:horizontal {height:8px;border-radius:4px;background:qlineargradient("
                           "x1:0,y1:0,x2:1,y2:0,%1);}"
                           "QSlider::handle:horizontal {width:16px;margin:-6px 0;border-radius:10px;"
                           "border:2px solid %2;background:%3;}")
                .arg(stops.join(','), colors[ColorRole::Surface].name(), colors[ColorRole::Primary].name()));
    };
    refresh();
    connect(&palette, &Palette::appColorChange, body, refresh);
    connect(slider, &QSlider::valueChanged, body,
            [](int hue) { Palette::instance().setColorGroups(ColorGroups::Custom, hue); });
    connect(reset, &QAbstractButton::clicked, body, [] { Palette::instance().setColorGroups(ColorGroups::Default); });
}
