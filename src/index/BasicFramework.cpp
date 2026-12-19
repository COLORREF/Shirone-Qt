#include "Core/Defs.h"
#include "Core/Paltette/Palette.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include "Core/Theme/ThemeModeController.h"
#include "Core/UiFont.h"
//
// Created by TX on 2026/6/12.
//

#include "BasicFramework.h"
#include "Core/DisplaySettings/DisplaySettings.h"

#include <QApplication>
#include <QDebug>
#include <QGlyphRun>
#include <QGraphicsDropShadowEffect>
#include <QGridLayout>
#include <QPainter>
#include <QResizeEvent>
#include <QScrollBar>
#include <QScroller>
#include <QTextLayout>
#include <QVBoxLayout>

#include "ContentWidget.h"
#include "Widgets/TopBar/TopBar.h"
#include "Widgets/BackToTopButton/BackToTopButton.h"
#include "Core/AppResources/AppResources.h"
#include "Core/SizeManager/SizeManager.h"
#include "Widgets/BannerCarouselWidget/BannerCarouselWidget.h"
#include "Widgets/TypewriterLabel/TypewriterLabel.h"
#include "Widgets/WaveWidget/WaveWidget.h"

namespace Metrics = UiMetrics::Page;

namespace
{
    void logBannerFont(const char *role, const BannerTextLabel *label, const QString &sample)
    {
        const auto &font = label->font();
        QTextLayout layout(sample, font);
        layout.beginLayout();
        if (auto line = layout.createLine(); line.isValid())
            line.setLineWidth(Metrics::MeasureWidth);
        layout.endLayout();
        QStringList actualFonts;
        for (const auto &run: layout.glyphRuns())
        {
            const auto actual = run.rawFont();
            const auto description =
                QStringLiteral("%1 / %2 / weight=%3").arg(actual.familyName(), actual.styleName()).arg(actual.weight());
            if (!actualFonts.contains(description))
                actualFonts.append(description);
        }
        qDebug() << "[BannerFont]" << role << "families=" << font.families()
                 << "pixelSize=" << font.pointSizeF() * label->logicalDpiY() / UiMetrics::Font::PointsPerInch
                 << "weight=" << font.weight() << "lineHeight=" << label->lineHeight()
                 << "fontLineSpacing=" << label->fontMetrics().lineSpacing() << "letterSpacing=" << font.letterSpacing()
                 << "sample=" << sample << "glyphFonts=" << actualFonts;
    }
} // namespace

BasicFramework::BasicFramework(QWidget *parent) :
    ScrollArea(parent),
    _scrollContent(new QWidget(this)),
    _vboxLayout(new QVBoxLayout(_scrollContent))
{
    setWidget(_scrollContent);
    setWidgetResizable(true);
    connect(qApp, &QGuiApplication::applicationStateChanged, this, &BasicFramework::updateBannerPlayback);

    connect(SizeManager::manager(), &SizeManager::layoutMetricsChanged, this, &BasicFramework::applyLayout);
    _vboxLayout->setSpacing(0);
    _vboxLayout->setContentsMargins(0, 0, 0, 0);
    connect(&AppResources::instance(), &AppResources::ready, this, &BasicFramework::initMainUI);
    connect(&AppResources::instance(), &AppResources::failed, this, [this] {
        auto *label = new QLabel(tr("资源加载失败"), _scrollContent);
        label->setWordWrap(true);
        _vboxLayout->addWidget(label);
    });
    if (AppResources::instance().isReady())
        initMainUI();
    else
        AppResources::instance().initialize();
}

bool BasicFramework::eventFilter(QObject *watched, QEvent *event)
{
    const bool handled = ScrollArea::eventFilter(watched, event);
    if (watched == _scrollContent && event->type() == QEvent::Resize && _bannerCarousel)
        _bannerCarousel->resize(_scrollContent->width(), _bannerCarousel->height());
    if (watched == viewport() || watched == _scrollContent || watched == _bannerCarousel)
    {
        switch (event->type())
        {
            case QEvent::Move:
            case QEvent::Resize:
            case QEvent::Show:
            case QEvent::Hide:
                updateBannerPlayback();
                break;
            default:
                break;
        }
    }
    return handled;
}

void BasicFramework::applyLayout(const ResponsiveLayout::Metrics &metrics)
{
    if (!_content || !_wave)
        return;
    _topBar->applyLayout(metrics);
    _bannerCarousel->setFixedHeight(metrics.bannerHeight);
    const auto &display = DisplaySettings::instance().options();
    _bannerSpace->changeSize(0, display.banner ? metrics.bannerHeight - metrics.bannerPanelOverlap : 0,
                             QSizePolicy::Minimum, QSizePolicy::Fixed);
    _vboxLayout->invalidate();
    _content->applyLayout(metrics);
    _wave->setCompact(metrics.compact);
    _wave->setFixedHeight(metrics.waveHeight);
    _wave->setAnimationEnabled(display.banner && metrics.waveHeight > 0);
    auto titleFont = UiFont::make(metrics.titleSize, UiMetrics::Banner::TitleWeight, _bannerTitle);
    // 选中 Outfit Regular，由 Qt 按请求的字重合成粗体。
    titleFont.setStyleName(UiMetrics::Font::RegularStyle);
    _bannerTitle->setFont(titleFont);
    _typewriterLabel->setFont(UiFont::make(metrics.subtitleSize, UiMetrics::Banner::SubtitleWeight, _typewriterLabel));
    _bannerTitle->setLineHeight(metrics.titleLineHeight);
    _typewriterLabel->setLineHeight(metrics.subtitleLineHeight);
    _bannerVboxLayout->setContentsMargins(metrics.bannerPaddingHorizontal, metrics.bannerPaddingTop,
                                          metrics.bannerPaddingHorizontal, metrics.bannerPaddingBottom);
    _bannerVboxLayout->itemAt(2)->spacerItem()->changeSize(0, qRound(metrics.bannerTextGap), QSizePolicy::Minimum,
                                                           QSizePolicy::Fixed);
    _bannerVboxLayout->invalidate();
}

void BasicFramework::updateBannerPlayback()
{
    if (!_wave)
        return; // 配置和字体加载完成前，首页组件尚未创建。
    const QRect bannerRect(_bannerCarousel->mapTo(viewport(), QPoint()), _bannerCarousel->size());
    const auto state = QGuiApplication::applicationState();
    const bool enabled = !DisplaySettings::instance().options().reduceMotion && isVisible() &&
                         _bannerCarousel->isVisible() && viewport()->rect().intersects(bannerRect) &&
                         state != Qt::ApplicationHidden && state != Qt::ApplicationSuspended;
    _bannerCarousel->setPlaybackEnabled(enabled);
    _typewriterLabel->setPlaybackEnabled(enabled);
    _wave->setPlaybackEnabled(enabled);
}

void BasicFramework::scrollToTop()
{
    if (DisplaySettings::instance().options().reduceMotion)
        verticalScrollBar()->setValue(0);
    else
        QScroller::scroller(viewport())->scrollTo(QPointF(), UiMetrics::Scrolling::PageDurationMs);
}

void BasicFramework::initMainUI()
{
    if (_content)
        return;
    const auto &data = AppResources::instance().home();
    auto &settings = DisplaySettings::instance();
    if (data.themeMode == "light" || data.themeMode == "dark")
        ThemeModeController::controller().setAppTheme(data.themeMode == "dark" ? Theme::Dark : Theme::Light);
    settings.initialize(data.display);
    _bannerCarousel = new BannerCarouselWidget(_scrollContent);
    auto *bannerLayout = new QGridLayout(_bannerCarousel);
    bannerLayout->setContentsMargins(0, 0, 0, 0);
    bannerLayout->setSpacing(0);
    _bannerVboxLayout = new QVBoxLayout;
    bannerLayout->addLayout(_bannerVboxLayout, 0, 0);
    _bannerTitle = new BannerTextLabel(_bannerCarousel);
    _bannerTitle->setObjectName(QStringLiteral("bannerTitle"));
    _typewriterLabel = new TypewriterLabel(_bannerCarousel);
    _content = new ContentWidget(data, _scrollContent);
    _content->setScrollArea(this);
    // 与滚动内容同级，固定在视口顶部，不占用横幅空间。
    _topBar = new TopBar(data.topBar, viewport());
    connect(verticalScrollBar(), &QScrollBar::valueChanged, _topBar, &TopBar::setScrollPosition);
    _topBar->setScrollPosition(verticalScrollBar()->value());
    _topBar->show();
    const QUrl home(QStringLiteral("/"));
    const QUrl archive(QStringLiteral("/archive/"));
    connect(_topBar, &TopBar::linkRequested, this, [this, home, archive](const QUrl &url) {
        if (url == home)
            _content->showHome();
        else if (url == archive)
            _content->showArchive();
    });
    connect(_content, &ContentWidget::archiveSelectionChanged, this,
            [this, home, archive](bool selected) { _topBar->setActiveLink(selected ? archive : home); });

    auto *backToTop = new BackToTopButton(this);
    backToTop->stackUnder(_topBar);
    connect(backToTop, &QAbstractButton::clicked, this, &BasicFramework::scrollToTop);
    // 等新一页布局更新后再平滑回顶。
    connect(_content, &ContentWidget::scrollToTopRequested, this, &BasicFramework::scrollToTop, Qt::QueuedConnection);
    _wave = new WaveWidget(_bannerCarousel);
    _vboxLayout->setSpacing(0);
    _vboxLayout->setContentsMargins(0, 0, 0, 0);
    // Banner 保留完整绘制高度，正文从波浪底部的重叠区进入。
    _bannerSpace = new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Fixed);
    _vboxLayout->addItem(_bannerSpace);
    _vboxLayout->addWidget(_content);
    _bannerCarousel->resize(_scrollContent->width(), _bannerCarousel->height());
    _bannerCarousel->lower();

    _bannerCarousel->setSizePolicy(QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Fixed);

    _bannerVboxLayout->setSpacing(0);
    _bannerVboxLayout->setContentsMargins(0, 0, 0, 0);
    _bannerVboxLayout->addStretch(1);
    _bannerVboxLayout->addWidget(_bannerTitle);
    _bannerVboxLayout->addSpacing(0);
    _bannerVboxLayout->addWidget(_typewriterLabel);
    _bannerVboxLayout->addStretch(1);
    bannerLayout->addWidget(_wave, 0, 0, Qt::AlignBottom);
    _wave->setAttribute(Qt::WA_TransparentForMouseEvents);

    _bannerTitle->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    _typewriterLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    _wave->setSizePolicy(QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Fixed);

    const QFont indexFont = QApplication::font();
    QPalette typewriterPal = _typewriterLabel->palette();
    typewriterPal.setColor(QPalette::ColorRole::WindowText, Palette::instance()[ColorRole::BannerText]);
    QPalette titlePal = _bannerTitle->palette();
    titlePal.setColor(QPalette::ColorRole::WindowText, Palette::instance()[ColorRole::BannerText]);

    _typewriterLabel->setFont(indexFont);
    _typewriterLabel->setPalette(typewriterPal);

    _bannerTitle->setFont(indexFont);
    _bannerTitle->setPalette(titlePal);
    _bannerTitle->setAlignment(Qt::AlignmentFlag::AlignCenter);
    _bannerTitle->setMinimumWidth(0);
    _bannerTitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Maximum);
    _typewriterLabel->setMinimumWidth(0);
    _typewriterLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Maximum);
    _bannerTitle->setText(data.homeText.title);

    auto *shadow = new QGraphicsDropShadowEffect(_bannerTitle);
    shadow->setOffset(0, UiMetrics::Banner::ShadowOffsetY);
    shadow->setBlurRadius(UiMetrics::Banner::ShadowBlur);
    shadow->setColor(Palette::instance()[ColorRole::BannerShadow]);
    _bannerTitle->setGraphicsEffect(shadow);
    auto *subtitleShadow = new QGraphicsDropShadowEffect(_typewriterLabel);
    subtitleShadow->setOffset(0, UiMetrics::Banner::ShadowOffsetY);
    subtitleShadow->setBlurRadius(UiMetrics::Banner::ShadowBlur);
    subtitleShadow->setColor(Palette::instance()[ColorRole::BannerShadow]);
    _typewriterLabel->setGraphicsEffect(subtitleShadow);

#ifdef Q_OS_WIN
    resize(Metrics::InitialWidth, Metrics::InitialHeight);
#endif

    applyLayout(SizeManager::manager()->metrics());
    logBannerFont("title", _bannerTitle, _bannerTitle->text());
    logBannerFont("subtitle", _typewriterLabel, data.homeText.subtitles.value(0));

    // 滚动移动内容容器，布局/窗口缩放改变视口或 Banner 的几何；均按需更新，无轮询。
    for (QWidget *widget: {viewport(), _scrollContent, static_cast<QWidget *>(_bannerCarousel)})
        widget->installEventFilter(this);
    connect(&settings, &DisplaySettings::bannerChanged, this, [this](bool banner) {
        _bannerCarousel->setVisible(banner);
        applyLayout(SizeManager::manager()->metrics());
        updateBannerPlayback();
    });
    const auto motion = [this, texts = data.homeText.subtitles](bool reduced) {
        _typewriterLabel->setTexts(texts);
        if (reduced)
            _typewriterLabel->setText(texts.value(0));
        else
            _typewriterLabel->start();
        updateBannerPlayback();
    };
    connect(&settings, &DisplaySettings::motionChanged, this, motion);
    _bannerCarousel->setVisible(settings.options().banner);
    motion(settings.options().reduceMotion);
}
