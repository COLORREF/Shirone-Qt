//
// Created by TX on 2026/6/12.
//

#ifndef SHIRONE_QT_BASICFRAMEWORK_H
#define SHIRONE_QT_BASICFRAMEWORK_H

#include "Core/SizeManager/ResponsiveLayout.h"
#include <QLabel>
#include <QTimer>
#include <QVBoxLayout>

#include "Widgets/ScrollArea/ScrollArea.h"

class TopBar;
class ContentWidget;
class TypewriterLabel;
class WaveWidget;
class BannerCarouselWidget;
class BannerTextLabel;
class ArticleBanner;

class BasicFramework : public ScrollArea
{
    Q_OBJECT
    friend class Widget;

public:
    explicit BasicFramework(QWidget *parent);

protected:
    void keyPressEvent(QKeyEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    TopBar *_topBar = nullptr;
    QWidget *_scrollContent;
    QVBoxLayout *_vboxLayout;
    QSpacerItem *_bannerSpace = nullptr;
    BannerCarouselWidget *_bannerCarousel = nullptr;
    QVBoxLayout *_bannerVboxLayout = nullptr;
    BannerTextLabel *_bannerTitle = nullptr;
    TypewriterLabel *_typewriterLabel = nullptr;
    ArticleBanner *_articleBanner = nullptr;
    ContentWidget *_content = nullptr;
    WaveWidget *_wave = nullptr;
    QTimer _scrollIdle;
    bool _scrolling = false;

    void applyLayout(const ResponsiveLayout::Metrics &metrics);

    void updateBannerPlayback();
    void trackScrolling();
    void scrollTo(int y);

private slots:
    void initMainUI();
};

#endif // SHIRONE_QT_BASICFRAMEWORK_H
