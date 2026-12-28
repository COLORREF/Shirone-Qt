#pragma once

#include "Core/Home/HomeTypes.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include <QTimer>
#include <QVariantAnimation>
#include <QWidget>

class DisplayPanel;
class SearchPanel;
class TopBarButton;
class TopBarPanelEffect;
class QVBoxLayout;

class TopBar final : public QWidget
{
    Q_OBJECT
public:
    TopBar(const Home::TopBar &data, QWidget *viewport);
    void applyLayout(const ResponsiveLayout::Metrics &metrics);
    void setScrollPosition(int value);
    void setActiveLink(const QUrl &url);

signals:
    void linkRequested(const QUrl &url);
    void postRequested(const QString &id);

protected:
    void paintEvent(QPaintEvent *) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    static UiMetrics::IconKind themeIcon();
    void selectTheme(UiMetrics::IconKind icon);
    static bool selected(const Home::NavLink &link, const QUrl &active);
    void layoutButtons();
    void setBannerRatio(qreal ratio);
    void updateSurface(bool animate);
    void refreshSelection();
    void selectLink(const QUrl &url);
    void openPanel(TopBarButton *anchor);
    void closePanel();
    int populateLinks(QVBoxLayout *layout, const QList<Home::NavLink> &links);
    bool menuKey(int key);
    int populateTheme(QVBoxLayout *layout);

    Home::TopBar _data;
    ResponsiveLayout::Metrics _metrics;
    QUrl _active{QStringLiteral("/")};
    TopBarButton *_brand;
    TopBarButton *_menu;
    TopBarButton *_search;
    TopBarButton *_settings;
    TopBarButton *_theme;
    QList<TopBarButton *> _links;
    TopBarButton *_anchor = nullptr;
    bool _closingPanel = false;
    int _displayTab = 0;
    DisplayPanel *_display = nullptr;
    QWidget *_panel = nullptr;
    SearchPanel *_searchPanel = nullptr;
    TopBarPanelEffect *_panelEffect = nullptr;
    QWidget *_scrim = nullptr;
    QTimer _closeTimer;
    QVariantAnimation _transition;
    int _scroll = 0;
    qreal _bannerRatio = 1;
    bool _overBanner = true;
};
