#include "TopBar.h"
#include "TopBarButton.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "Core/Paltette/Palette.h"
#include "Widgets/DisplayPanel/DisplayPanel.h"
#include "Core/UiFont.h"
#include "Widgets/ScrollArea/ScrollArea.h"
#include <QApplication>
#include <QGraphicsDropShadowEffect>
#include <QKeyEvent>
#include <QScrollBar>
#include <QScroller>
#include <QLabel>
#include <QLineEdit>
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
        Display,
        Sheet,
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

    void reposition(const QRect &bounds)
    {
        _bounds = bounds;
        _panel->setGeometry(bounds);
    }

    void dismiss()
    {
        _panel->setAttribute(Qt::WA_TransparentForMouseEvents);
        if (_motion == Motion::None || DisplaySettings::instance().options().reduceMotion)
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
        const bool settings = _motion == Motion::Display || _motion == Motion::Sheet;
        const bool longMotion = search || ((theme || settings) && !closing);
        _movement = curve(longMotion ? M::Decelerate : (theme || settings) ? M::Accelerate : M::Ease);
        _fade = settings ? _movement : curve(theme || search ? M::Standard : M::Ease);
        _animation.setDuration(settings && !closing                     ? UiMetrics::Display::LayoutDurationMs
                               : longMotion || _motion == Motion::Sheet ? M::TransitionMs
                                                                        : M::ShortMs);
        _animation.setStartValue(0.);
        _animation.setEndValue(1.);
        applyFrame(0);
        _animation.start();
    }

    void applyFrame(qreal t)
    {
        const qreal end = _closing ? 0 : 1;
        const int fadeMs = _motion == Motion::Display && !_closing ? M::TransitionMs : M::ShortMs;
        const qreal fadeTime = qMin(1., t * _animation.duration() / fadeMs);
        _progress = std::lerp(_from, end, _movement.valueForProgress(t));
        _opacity = std::lerp(_fromOpacity, end, _fade.valueForProgress(fadeTime));
        const qreal remaining = 1 - _progress;
        if (_motion == Motion::Search)
        {
            // 固定胶囊右边缘，左边缘从搜索按钮向导航区展开。
            const int width = qRound(std::lerp(_rem * M::ButtonRem, qreal(_bounds.width()), _progress));
            _panel->setGeometry(_bounds.adjusted(_bounds.width() - width, 0, 0, 0));
        }
        else if (_motion == Motion::Sheet)
        {
            _opacity = 1;
            _panel->move(_bounds.topLeft() + QPoint(0, qRound(_bounds.height() * remaining)));
        }
        else if (_motion == Motion::Display)
            _panel->move(_bounds.topLeft() - QPoint(0, qRound(_rem * .5 * remaining)));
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
    // QAbstractScrollArea 重排时会把滚动条容器提到最前，保持遮罩覆盖可拖动区域。
    if (_display && event->type() == QEvent::ZOrderChange && watched->parent() == _display->parentWidget())
    {
        auto *area = qobject_cast<QAbstractScrollArea *>(_display->parentWidget());
        if (area && watched == area->verticalScrollBar()->parentWidget())
        {
            if (_scrim)
                _scrim->raise();
            _display->raise();
            if (auto *dialog = _display->confirmation())
                dialog->raise();
        }
    }
    if (_display && _display->confirmation())
    {
        if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape)
        {
            _display->cancelReset();
            return true;
        }
        return event->type() == QEvent::Wheel;
    }
    if (_display && _display->sheet() && event->type() == QEvent::Wheel)
    {
        auto *target = qobject_cast<QWidget *>(watched);
        if (target && target != _display && !_display->isAncestorOf(target))
            return true;
    }
    if (event->type() == QEvent::Enter)
    {
        auto *button = dynamic_cast<TopBarButton *>(watched);
        const auto index = _links.indexOf(button);
        if (!_display && index >= 0 && !_data.links[index].children.isEmpty())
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
    if (_display)
    {
        _displayTab = _display->tab();
        _display->cancelReset();
        _anchor->setFocus();
        _display = nullptr;
    }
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
    auto *host = viewport;
    if (anchor == _settings)
    {
        // 视口不含主滚动条。面板、遮罩和确认框共用外层滚动区的完整宽度与断点。
        if (auto *area = qobject_cast<QAbstractScrollArea *>(viewport->parentWidget());
            area && area->viewport() == viewport)
            host = area;
        _display = new DisplayPanel(rem, _displayTab, host);
        connect(_display, &DisplayPanel::closeRequested, this, &TopBar::closePanel);
        motion = _display->sheet() ? Motion::Sheet : Motion::Display;
    }
    if (drawer || motion == Motion::Sheet)
    {
        QScroller::scroller(viewport)->stop();
        _scrim = new QWidget(host);
        _scrim->setGeometry(host->rect());
        auto color = Palette::instance()[ColorRole::Scrim];
        color.setAlphaF(M::ScrimOpacity);
        QPalette palette;
        palette.setColor(QPalette::Window, color);
        _scrim->setPalette(palette);
        _scrim->setAutoFillBackground(true);
        _scrim->show();
    }
    if (_display)
    {
        _panel = _display;
        _panel->setGeometry(_display->panelGeometry());
        _panel->raise();
        if (DisplaySettings::instance().options().reduceMotion)
            motion = Motion::None;
        _panelEffect = new TopBarPanelEffect(_panel, motion, rem);
        _panelEffect->setOffset(0, gap);
        _panelEffect->setBlurRadius(rem);
        const auto updateShadow = [effect = _panelEffect] {
            auto shade = Palette::instance()[ColorRole::Shadow];
            shade.setAlphaF(UiMetrics::Display::ShadowOpacity);
            effect->setColor(shade);
        };
        connect(&Palette::instance(), &Palette::appColorChange, _panelEffect, updateShadow);
        updateShadow();
        _panel->setGraphicsEffect(_panelEffect);
        connect(_display, &DisplayPanel::geometryChanged, _panelEffect,
                [panel = _display, effect = _panelEffect] { effect->reposition(panel->panelGeometry()); });
        _panelEffect->reveal();
        qApp->installEventFilter(this);
        _display->setFocus();
        return;
    }
    if (drawer)
    {
        motion = Motion::None;
        w = qMin(M::DrawerWidth, qRound(width() * M::DrawerRatio));
        x = y = 0;
        padding = qRound(rem * M::LinkPaddingRem);
        background = ColorRole::SurfaceContainerLow;
    }
    else if (index >= 0)
    {
        motion = Motion::Submenu;
        x = anchor->x();
        radius = 24;
    }
    else if (anchor == _theme)
    {
        motion = Motion::Theme;
        radius = 24;
        padding = M::ThemePaddingY;
        background = ColorRole::SurfaceContainerLow;
    }
    else if (search && _metrics.stacked)
    {
        w = qMin(width() - 2 * rem, M::MobileSearchWidthRem * rem);
        x = width() - w - qMax(0, (width() - UiMetrics::PageWidth) / 2) - rem;
        y = _metrics.topBarHeight + rem;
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

    if (DisplaySettings::instance().options().reduceMotion)
        motion = Motion::None;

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
    const int available = qMax(0, viewport->height() - y);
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
