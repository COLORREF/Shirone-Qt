#include "TopBar.h"
#include "Widgets/Overlay.h"
#include "Core/SizeManager/Interaction.h"
#include "SearchPanel.h"
#include "NavigationDrawer.h"
#include "TopBarButton.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "Core/Paltette/Palette.h"
#include "Widgets/DisplayPanel/DisplayPanel.h"
#include "Widgets/ScrollArea/ScrollArea.h"
#include <QApplication>
#include <QGraphicsDropShadowEffect>
#include <QGridLayout>
#include <QKeyEvent>
#include <QScopedValueRollback>
#include <QScrollBar>
#include <QScroller>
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
        Drawer,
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
            painter->setRenderHint(QPainter::SmoothPixmapTransform);
            painter->translate(_bounds.width() * (1 - _scale) / 2, 0);
            painter->scale(_scale, _scale);
            painter->drawPixmap(0, 0, image);
        }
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
        const bool drawer = _motion == Motion::Drawer;
        const bool settings = _motion == Motion::Display || _motion == Motion::Sheet;
        const bool longMotion = drawer || ((theme || settings) && !closing);
        const bool submenu = _motion == Motion::Submenu;
        _movement = curve(longMotion || submenu ? M::Decelerate : (theme || settings) ? M::Accelerate : M::Ease);
        _fade = settings ? _movement : curve(theme || drawer || submenu ? M::Standard : M::Ease);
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
        if (_motion == Motion::Drawer)
        {
            _opacity = 1;
            _panel->move(_bounds.topLeft() - QPoint(qRound(_bounds.width() * remaining), 0));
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
            _panel->move(_bounds.topLeft() - QPoint(0, qRound(_rem * M::PanelOffsetRem * remaining)));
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
    auto *dialog = _display ? _display->confirmation() : nullptr;
    if (_panel && event->type() == QEvent::ZOrderChange && watched->parent() == _panel->parentWidget())
    {
        auto *area = qobject_cast<QAbstractScrollArea *>(_panel->parentWidget());
        if (area && watched == area->verticalScrollBar()->parentWidget())
        {
            if (_scrim)
                _scrim->raise();
            _panel->raise();
            if (dialog)
                dialog->raise();
        }
    }
    if (_anchor && event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape)
    {
        if (dialog)
            _display->cancelReset();
        else
        {
            _anchor->setFocus(Qt::ShortcutFocusReason);
            closePanel();
        }
        return true;
    }
    if (_panel && (_scrim || _display))
    {
        if (Overlay::filter(dialog ? dialog : _panel, dialog || _scrim, watched, event))
            return true;
        if (dialog)
            return false;
    }
    if (event->type() == QEvent::KeyPress)
    {
        const auto key = static_cast<QKeyEvent *>(event)->key();
        if (!_anchor && (key == Qt::Key_Down || key == Qt::Key_Up) &&
            ((watched == _theme && !_metrics.stacked) || _links.contains(dynamic_cast<TopBarButton *>(watched))))
        {
            openPanel(static_cast<TopBarButton *>(watched));
            return menuKey(key == Qt::Key_Down ? Qt::Key_Home : Qt::Key_End);
        }
        if (_anchor && (_anchor == _theme || _links.contains(_anchor)) && menuKey(key))
            return true;
    }
    if (!_closingPanel && event->type() == QEvent::Enter)
    {
        auto *button = dynamic_cast<TopBarButton *>(watched);
        const auto index = _links.indexOf(button);
        if (!_display && watched == _search && !_metrics.stacked && !_scrim && !Interaction::coarsePointer())
            openPanel(_search);
        if (!_display && !_scrim && index >= 0 && !_data.links[index].children.isEmpty())
            openPanel(button);
        if (watched == _panel || watched == _anchor)
            _closeTimer.stop();
    }
    if (!_anchor)
        return false;

    if (_searchPanel && !_searchPanel->mobile() && watched == _panel && event->type() == QEvent::Leave)
        _closeTimer.start(M::SearchDelayMs);
    if (event->type() == QEvent::Leave && (watched == _panel || watched == _anchor) && _links.contains(_anchor) &&
        !_anchor->isChecked())
        _closeTimer.start(M::CloseDelayMs);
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
    // 隐藏面板会同步给下方按钮发送 Enter，关闭期间不重新打开悬停菜单。
    QScopedValueRollback closing(_closingPanel, true);
    qApp->removeEventFilter(this);
    _closeTimer.stop();
    if (_display)
    {
        _displayTab = _display->tab();
        _display->cancelReset();
        _anchor->setFocus();
        _display = nullptr;
    }
    if (Overlay::contains(_panel, QApplication::focusWidget()))
        _anchor->setFocus(Qt::OtherFocusReason);
    _anchor->setChecked(false);
    _searchPanel = nullptr;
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

    auto *viewport = parentWidget();
    const bool drawer = anchor == _menu;
    const bool search = anchor == _search;
    const int index = _links.indexOf(anchor);
    const bool submenu = index >= 0;
    using Motion = TopBarPanelEffect::Motion;
    auto motion = Motion::Floating;

    int y = anchor->geometry().bottom() + 1 + gap;

    auto *host = viewport;
    if (anchor == _settings || drawer || (search && _metrics.stacked))
    {
        // 模态层覆盖完整滚动区，包括浮在视口上方的滑块。
        if (auto *area = qobject_cast<QAbstractScrollArea *>(viewport->parentWidget());
            area && area->viewport() == viewport)
            host = area;
    }
    if (anchor == _settings)
    {
        _display = new DisplayPanel(rem, _displayTab, host);
        connect(_display, &DisplayPanel::closeRequested, this, &TopBar::closePanel);
        motion = _display->sheet() ? Motion::Sheet : Motion::Display;
    }
    if (drawer || motion == Motion::Sheet || (search && _metrics.stacked))
    {
        QScroller::scroller(viewport)->stop();
        _scrim = new QWidget(host);
        _scrim->setGeometry(host->rect());
        const auto refreshScrim = [scrim = _scrim] {
            auto color = Palette::instance()[ColorRole::Scrim];
            color.setAlphaF(M::ScrimOpacity);
            auto palette = scrim->palette();
            palette.setColor(QPalette::Window, color);
            scrim->setPalette(palette);
        };
        connect(&Palette::instance(), &Palette::appColorChange, _scrim, refreshScrim);
        refreshScrim();
        _scrim->setAutoFillBackground(true);
        _scrim->show();
    }
    if (_display)
    {
        _panel = _display;
        _panel->setGeometry(_display->panelGeometry());
    }
    else if (drawer)
    {
        motion = Motion::Drawer;
        auto *nav = new NavigationDrawer(_data, _active, rem, host);
        connect(nav, &NavigationDrawer::linkRequested, this, &TopBar::selectLink);
        connect(nav, &NavigationDrawer::closeRequested, this, &TopBar::closePanel);
        _panel = nav;
    }
    else if (search)
    {
        _searchPanel = new SearchPanel(anchor, rem, _metrics.stacked, host);
        _panel = _searchPanel;
        motion = _metrics.stacked ? Motion::Floating : Motion::None;
        connect(_searchPanel, &SearchPanel::closeRequested, this, &TopBar::closePanel);
        connect(_searchPanel, &SearchPanel::postRequested, this, [this](const QString &id) {
            closePanel();
            emit postRequested(id);
        });
    }
    else
    {
        motion = submenu ? Motion::Submenu : Motion::Theme;
        _panel = new QWidget(host);
        _panel->setObjectName("topBarPanel");
        if (submenu)
            layoutSubmenu(y, _data.links[index].children);
        else
            layoutTheme(y);
        const auto background = [panel = _panel, submenu] {
            const auto role = submenu ? ColorRole::SurfaceContainer : ColorRole::SurfaceContainerLow;
            panel->setStyleSheet(QStringLiteral("#topBarPanel {background:%1;border-radius:%2px}")
                                     .arg(Palette::instance()[role].name())
                                     .arg(M::MenuRadius));
        };
        connect(&Palette::instance(), &Palette::appColorChange, _panel, background);
        background();
    }
    _panel->raise();
    if (DisplaySettings::instance().options().reduceMotion)
        motion = Motion::None;
    _panelEffect = new TopBarPanelEffect(_panel, motion, rem);
    _panelEffect->setOffset(0, search ? 0 : submenu ? M::MenuShadowOffset : gap);
    _panelEffect->setBlurRadius(search ? 0 : submenu ? M::MenuShadowBlur : rem);
    auto refresh = [effect = _panelEffect, search, submenu] {
        auto shade = Palette::instance()[ColorRole::Shadow];
        shade.setAlphaF(search ? 0 : submenu ? M::MenuShadowOpacity : UiMetrics::Display::ShadowOpacity);
        effect->setColor(shade);
    };
    connect(&Palette::instance(), &Palette::appColorChange, _panelEffect, refresh);
    refresh();
    _panel->setGraphicsEffect(_panelEffect);
    if (_display)
        connect(_display, &DisplayPanel::geometryChanged, _panelEffect,
                [panel = _display, effect = _panelEffect] { effect->reposition(panel->panelGeometry()); });
    _panelEffect->reveal();
    qApp->installEventFilter(this);
    if (_display || drawer || search)
        _panel->setFocus();
    else if (anchor == _theme || anchor->hasFocus())
        menuKey(Qt::Key_Home);
}

bool TopBar::menuKey(int key)
{
    if (key == Qt::Key_Tab || key == Qt::Key_Backtab)
    {
        _anchor->setFocus();
        closePanel();
        return false;
    }
    if (key != Qt::Key_Up && key != Qt::Key_Down && key != Qt::Key_Home && key != Qt::Key_End)
        return false;
    const auto items = _panel->findChildren<QAbstractButton *>();
    if (items.isEmpty())
        return false;
    const int n = items.size();
    const int index = items.indexOf(qobject_cast<QAbstractButton *>(QApplication::focusWidget()));
    const int next = key == Qt::Key_Home  ? 0
                     : key == Qt::Key_End ? n - 1
                     : key == Qt::Key_Up  ? (index <= 0 ? n - 1 : index - 1)
                                          : (index + 1) % n;
    items[next]->setFocus(Qt::TabFocusReason);
    return true;
}

void TopBar::layoutSubmenu(int y, const QList<Home::NavLink> &links)
{
    const int rem = _metrics.rootFontSize();
    const int rowHeight = Interaction::target(qRound(M::MenuRowRem * rem));
    constexpr int pad = M::MenuPadding;
    // 直接按内容展开。窗口过矮时续排到下一列，保持键盘顺序与菜单配置一致。
    const int rows = qMax(1, (parentWidget()->height() - y - 2 * pad) / rowHeight);
    auto *layout = new QGridLayout(_panel);
    layout->setContentsMargins(pad, pad, pad, pad);
    layout->setSpacing(0);
    for (int i = 0; i < links.size(); ++i)
    {
        const auto &link = links[i];
        auto *button = new TopBarButton(Role::Menu, link.label, link.icon, _panel);
        button->setRem(rem);
        button->setLink(link);
        button->setSelected(selected(link, _active));
        button->setFixedHeight(rowHeight);
        layout->addWidget(button, i % rows, i / rows);
        connect(button, &QAbstractButton::clicked, this, [this, url = link.url] { selectLink(url); });
    }
    const auto size = layout->sizeHint();
    const int w = qMin(width() - 2 * rem, qMax(M::MenuMinWidthRem * rem * layout->columnCount(), size.width()));
    _panel->setGeometry(qMin(_anchor->x(), width() - rem - w), y, w, size.height());
}

void TopBar::layoutTheme(int y)
{
    auto *outer = new QVBoxLayout(_panel);
    outer->setContentsMargins(0, M::ThemePaddingY, 0, M::ThemePaddingY);
    auto *scroll = new ScrollArea(_panel);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    outer->addWidget(scroll);
    auto *body = new QWidget;
    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(M::ThemePaddingX, 0, M::ThemePaddingX, 0);
    layout->setSpacing(0);
    layout->setAlignment(Qt::AlignTop);
    scroll->setWidget(body);
    body->setAutoFillBackground(false);
    const int rem = _metrics.rootFontSize();
    int contentWidth = 0;
    const auto add = [&](Icon icon, const QString &label) {
        auto *button = new TopBarButton(Role::ThemeItem, label, icon, body);
        button->setRem(rem);
        contentWidth = qMax(contentWidth, button->preferredWidth());
        button->setFixedHeight(Interaction::target(M::ThemeRowRem * rem));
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
    const int w =
        qBound(M::ThemeMinWidthRem * rem, contentWidth + 2 * M::ThemePaddingX, qRound(M::ThemeMaxWidthRem * rem));
    const int h = qMin(parentWidget()->height() - y, layout->sizeHint().height() + 2 * M::ThemePaddingY);
    _panel->setGeometry(qMax(0, _theme->geometry().right() + 1 - w), y, w, h);
}
