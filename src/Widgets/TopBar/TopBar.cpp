#include "TopBar.h"
#include "Core/SizeManager/Interaction.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "TopBarButton.h"
#include "Core/Paltette/Palette.h"
#include "Core/Theme/ThemeModeController.h"
#include <QPainter>
#include <QDesktopServices>
#include <algorithm>

namespace M = UiMetrics::TopBar;
using Icon = UiMetrics::IconKind;
using Role = TopBarButton::Role;

Icon TopBar::themeIcon()
{
    const auto &mode = ThemeModeController::controller();
    if (mode.isFollowSystem())
        return Icon::AutoTheme;
    return mode.isAppLight() ? Icon::Sun : Icon::Moon;
}

void TopBar::selectTheme(Icon icon)
{
    auto &mode = ThemeModeController::controller();
    if (icon == Icon::AutoTheme)
        mode.followSystem();
    else
        mode.setAppTheme(icon == Icon::Sun ? Theme::Light : Theme::Dark);
    _theme->setSymbol(themeIcon());
}

bool TopBar::selected(const Home::NavLink &link, const QUrl &active)
{
    return link.url == active || std::any_of(link.children.cbegin(), link.children.cend(),
                                             [&](const auto &child) { return child.url == active; });
}

TopBar::TopBar(const Home::TopBar &data, QWidget *viewport) :
    QWidget(viewport),
    _data(data),
    _brand(new TopBarButton(Role::Brand, data.title, Icon::Count, this)),
    _menu(new TopBarButton(Role::Action, tr("菜单"), Icon::Menu, this)),
    _search(new TopBarButton(Role::Action, data.search, Icon::Search, this)),
    _settings(new TopBarButton(Role::Action, data.settings, Icon::PaletteOutline, this)),
    _theme(new TopBarButton(Role::Action, data.theme, themeIcon(), this))
{
    viewport->installEventFilter(this);
    connect(_brand, &QAbstractButton::clicked, this, [this] { selectLink(QUrl("/")); });
    for (const auto &link: data.links)
    {
        auto *button = new TopBarButton(Role::Link, link.label, link.icon, this);
        button->setLink(link);
        _links.append(button);
        if (link.children.isEmpty())
            connect(button, &QAbstractButton::clicked, this, [this, url = link.url] { selectLink(url); });
        else
        {
            button->installEventFilter(this);
            connect(button, &QAbstractButton::clicked, this, [this, button] { openPanel(button); });
        }
    }
    refreshSelection();
    _search->installEventFilter(this);
    _theme->installEventFilter(this);
    for (auto *button: {_menu, _search, _settings, _theme})
        connect(button, &QAbstractButton::clicked, this, [this, button] {
            if (button == _theme && _metrics.stacked)
            {
                const auto icon = themeIcon();
                selectTheme(icon == Icon::Sun ? Icon::Moon : icon == Icon::Moon ? Icon::AutoTheme : Icon::Sun);
            }
            else if (button == _search && _anchor == _search)
                _panel->setFocus();
            else if (button == _anchor)
                closePanel();
            else
                openPanel(button);
        });

    connect(&Palette::instance(), &Palette::appColorChange, this, [this] {
        _theme->setSymbol(themeIcon());
        update();
    });
    _closeTimer.setSingleShot(true);
    connect(&_closeTimer, &QTimer::timeout, this, &TopBar::closePanel);
    _transition.setDuration(M::TransitionMs);
    _transition.setEasingCurve(QEasingCurve::InOutCubic);
    connect(&_transition, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &value) { setBannerRatio(value.toReal()); });
}

void TopBar::setBannerRatio(qreal ratio)
{
    _bannerRatio = ratio;
    for (auto *button: {_brand, _menu, _search, _settings, _theme})
        button->setBannerRatio(ratio);
    for (auto *button: std::as_const(_links))
        button->setBannerRatio(ratio);
    update();
}

void TopBar::applyLayout(const ResponsiveLayout::Metrics &metrics)
{
    const bool changed = _metrics.topBarPadding != metrics.topBarPadding || _metrics.stacked != metrics.stacked;
    _metrics = metrics;
    if (changed || _brand->width() == 0)
        layoutButtons();
    updateSurface(false);
}

void TopBar::layoutButtons()
{
    closePanel();
    const int rem = _metrics.rootFontSize();
    const int side = Interaction::target(qRound(rem * M::ButtonRem));
    const int gap = qRound(rem * M::GapRem);
    const int y = (_metrics.topBarHeight - side) / 2;
    resize(parentWidget()->width(), _metrics.topBarHeight + M::Divider);
    const int margin = qMax(0, (width() - UiMetrics::PageWidth) / 2) + _metrics.topBarPadding;
    int left = margin;
    int right = width() - margin;
    for (auto *button: {_theme, _settings, _search})
    {
        button->setVisible(!button->text().isEmpty());
        if (button->isHidden())
            continue;
        button->setRem(rem);
        right -= side;
        button->setGeometry(right, y, side, side);
        right -= gap;
    }

    _brand->setRem(rem);
    int navWidth = -gap;
    for (auto *button: std::as_const(_links))
    {
        button->setRem(rem);
        navWidth += button->preferredWidth() + gap;
    }
    // 较长的自定义菜单也走抽屉，避免与两端操作区重叠。
    const bool drawer = _metrics.stacked || left + _brand->preferredWidth() + gap + navWidth > right;
    _menu->setVisible(drawer && !_links.isEmpty());
    if (!_menu->isHidden())
    {
        _menu->setRem(rem);
        _menu->setGeometry(left, y, side, side);
        left += side + gap;
    }
    const int brandWidth = qBound(0, _brand->preferredWidth(), qMax(0, right - left));
    _brand->setGeometry(left, y, brandWidth, side);
    left += brandWidth + gap;
    int x = qMin(right - navWidth, qMax(left, _data.centered ? (width() - navWidth) / 2 : left + rem));
    for (auto *button: std::as_const(_links))
    {
        button->setVisible(!drawer);
        button->setGeometry(x, y, button->preferredWidth(), side);
        x += button->width() + gap;
    }
}

void TopBar::setScrollPosition(int value)
{
    const bool previous = _scroll > M::ScrolledOffset;
    _scroll = value;
    if (previous != (_scroll > M::ScrolledOffset))
        update();
    updateSurface(true);
}

void TopBar::updateSurface(bool animate)
{
    const auto &options = DisplaySettings::instance().options();
    const bool over = options.banner && _scroll < _metrics.bannerHeight - M::BannerInset;
    if (animate && over == _overBanner)
        return;
    _overBanner = over;
    _transition.stop();
    const qreal target = over ? 1 : 0;
    if (!animate || options.reduceMotion)
    {
        setBannerRatio(target);
        return;
    }
    _transition.setStartValue(_bannerRatio);
    _transition.setEndValue(target);
    _transition.start();
}

void TopBar::paintEvent(QPaintEvent *)
{
    if (_bannerRatio == 1)
        return;
    const bool scrolled = _scroll > M::ScrolledOffset;
    const auto &palette = Palette::instance();
    const auto bg = palette[scrolled ? ColorRole::SurfaceContainer : ColorRole::Surface];
    QPainter p(this);
    p.setOpacity(1 - _bannerRatio);
    const int h = _metrics.topBarHeight;
    p.fillRect(0, 0, width(), h, bg);
    p.fillRect(0, h, width(), M::Divider, palette[ColorRole::OutlineVariant]);
}

void TopBar::refreshSelection()
{
    for (int i = 0; i < _links.size(); ++i)
        _links[i]->setSelected(selected(_data.links[i], _active));
}

void TopBar::selectLink(const QUrl &url)
{
    closePanel();
    if (url.scheme() == "https" || url.scheme() == "http")
        QDesktopServices::openUrl(url);
    else if (url.isRelative())
    {
        setActiveLink(url);
        emit linkRequested(url);
    }
}

void TopBar::setActiveLink(const QUrl &url)
{
    if (_active == url)
        return;
    _active = url;
    refreshSelection();
}
