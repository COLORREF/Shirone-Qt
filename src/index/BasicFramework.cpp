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
#include <QKeyEvent>
#include <QDebug>
#include <QGlyphRun>
#include <QGridLayout>
#include <QPainter>
#include <QResizeEvent>
#include <QScrollBar>
#include <QScroller>
#include <QTextLayout>
#include <QVBoxLayout>
#ifdef Q_OS_WASM
#include <QUrlQuery>
#include <emscripten/val.h>
#endif

#include "ArticleBanner.h"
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
#ifdef Q_OS_WASM
    bool hasCollection(const QUrlQuery &query)
    {
        for (const auto &route: SiteLinks::collections)
            if (query.hasQueryItem(route.key))
                return true;
        return false;
    }

    // 保留静态站点入口路径和其他参数，只替换集合页的路由和筛选条件。
    void syncCollectionLocation(const QUrl &active)
    {
        const auto section = active.path().section('/', 1, 1);
        const auto browser = emscripten::val::global("window");
        const auto href = browser["location"]["href"].as<std::string>();
        QUrl url(QString::fromStdString(href));
        QUrlQuery query(url);
        bool collection = false;
        for (const auto &route: SiteLinks::collections)
            if (section == route.key)
                collection = true;
        if (!collection && !hasCollection(query))
            return;
        for (const auto &route: SiteLinks::collections)
        {
            if (route.filter && (section == route.key || query.hasQueryItem(route.key)))
                query.removeAllQueryItems(route.filter);
            query.removeAllQueryItems(route.key);
        }
        for (const auto *key: {"q", "tag", "page"})
            query.removeAllQueryItems(key);
        if (collection)
        {
            url.setFragment({});
            query.removeAllQueryItems("post");
            query.addQueryItem(section, "1");
            for (const auto &item: QUrlQuery(active).queryItems(QUrl::FullyEncoded))
                query.addQueryItem(item.first, item.second);
        }
        url.setQuery(query);
        const auto target = url.toEncoded().toStdString();
        if (target != href)
        {
            const auto history = browser["history"];
            history.call<void>("replaceState", history["state"], std::string(), target);
        }
    }
#endif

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

void BasicFramework::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape && _content && _content->reading())
        return _content->leaveReading();
    ScrollArea::keyPressEvent(event);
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
    // 文章页在 lg 以下采用无横幅布局，顶部栏和正文必须同时切换。
    auto page = metrics;
    _topBar->setVisible(!_content->reading());
    if (_content->reading() || (_content->currentArticle() && metrics.stacked))
        page.bannerHeight = 0;
    _topBar->applyLayout(page);
    const auto &display = DisplaySettings::instance().options();
    const bool banner = display.banner && page.bannerHeight > 0;
    _bannerCarousel->setFixedHeight(metrics.bannerHeight);
    _bannerCarousel->setVisible(banner);
    _bannerSpace->changeSize(0, banner ? page.bannerHeight - page.bannerPanelOverlap : 0, QSizePolicy::Minimum,
                             QSizePolicy::Fixed);
    _vboxLayout->invalidate();
    _content->applyLayout(page);
    _wave->setCompact(metrics.compact);
    _wave->setFixedHeight(metrics.waveHeight);
    _wave->setAnimationEnabled(banner && metrics.waveHeight > 0);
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
    const bool enabled = !_scrolling && !DisplaySettings::instance().options().reduceMotion && isVisible() &&
                         _bannerCarousel->isVisible() && viewport()->rect().intersects(bannerRect) &&
                         state != Qt::ApplicationHidden && state != Qt::ApplicationSuspended;
    _bannerCarousel->setPlaybackEnabled(enabled);
    _typewriterLabel->setPlaybackEnabled(enabled && !_typewriterLabel->isHidden());
    _wave->setPlaybackEnabled(enabled);
}

void BasicFramework::trackScrolling()
{
    auto *bar = verticalScrollBar();
    auto *scroller = QScroller::scroller(viewport());
    _scrollIdle.setSingleShot(true);
    _scrollIdle.setInterval(UiMetrics::Scrolling::IdleMs);
    const auto setScrolling = [this](bool active) {
        if (_scrolling == active)
            return;
        _scrolling = active;
        _content->setScrolling(active);
        _articleBanner->setScrolling(active);
        _bannerTitle->setScrolling(active);
        _typewriterLabel->setScrolling(active);
        updateBannerPlayback();
    };
    // 拖动或自动滚动时保持暂停。连续滚轮、触控板和按键滚动由最后一次位移延时收尾。
    const auto track = [this, bar, scroller, setScrolling] {
        // 减少动态效果时直接定位，新标题应一次性显示完整阴影。
        if (DisplaySettings::instance().options().reduceMotion)
        {
            _scrollIdle.stop();
            setScrolling(false);
            return;
        }
        setScrolling(true);
        if (bar->isSliderDown() || scroller->state() != QScroller::Inactive)
            _scrollIdle.stop();
        else
            _scrollIdle.start();
    };
    connect(&_scrollIdle, &QTimer::timeout, this, [setScrolling] { setScrolling(false); });
    connect(bar, &QScrollBar::valueChanged, this, track);
    connect(bar, &QScrollBar::sliderPressed, this, track);
    connect(bar, &QScrollBar::sliderReleased, this, track);
    connect(scroller, &QScroller::stateChanged, this, track);
    connect(&DisplaySettings::instance(), &DisplaySettings::motionChanged, this, [track](bool reduced) {
        if (reduced)
            track();
    });
}

void BasicFramework::scrollTo(int y)
{
    if (DisplaySettings::instance().options().reduceMotion)
        verticalScrollBar()->setValue(y);
    else
        QScroller::scroller(viewport())->scrollTo(QPointF(0, y), UiMetrics::Scrolling::PageDurationMs);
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
    // 在转场清理布局之前取得目的地。滚动途中打开“减少动态效果”时立即完成定位。
    connect(&settings, &DisplaySettings::motionChanged, this, [this](bool reduced) {
        auto *scroller = QScroller::scroller(viewport());
        if (reduced && scroller->state() == QScroller::Scrolling)
        {
            const int y = qRound(scroller->finalPosition().y());
            scroller->stop();
            verticalScrollBar()->setValue(y);
        }
    });
    _bannerCarousel = new BannerCarouselWidget(_scrollContent);
    auto *bannerLayout = new QGridLayout(_bannerCarousel);
    bannerLayout->setContentsMargins(0, 0, 0, 0);
    bannerLayout->setSpacing(0);
    _bannerVboxLayout = new QVBoxLayout;
    bannerLayout->addLayout(_bannerVboxLayout, 0, 0);
    _bannerTitle = new BannerTextLabel(_bannerCarousel);
    _bannerTitle->setObjectName(QStringLiteral("bannerTitle"));
    _typewriterLabel = new TypewriterLabel(_bannerCarousel);
    _articleBanner = new ArticleBanner(_bannerCarousel);
    _articleBanner->hide();
    bannerLayout->addWidget(_articleBanner, 0, 0);
    _content = new ContentWidget(data, _scrollContent);
    _content->setScrollArea(this);
    // 与滚动内容同级，固定在视口顶部，不占用横幅空间。
    _topBar = new TopBar(data.topBar, viewport());
    connect(verticalScrollBar(), &QScrollBar::valueChanged, _topBar, &TopBar::setScrollPosition);
    _topBar->setScrollPosition(verticalScrollBar()->value());
    _topBar->show();
    connect(_topBar, &TopBar::postRequested, _content, [this](const QString &id) { _content->showPost(id); });
    connect(_topBar, &TopBar::linkRequested, _content, &ContentWidget::openLink);
    connect(_content, &ContentWidget::activeLinkChanged, _topBar,
            [this](const QUrl &url) { _topBar->setActiveLink(url.adjusted(QUrl::RemoveQuery)); });
    connect(_content, &ContentWidget::pageChanged, this, [this] {
        const auto *post = _content->currentArticle();
        if (post)
            _articleBanner->setPost(*post);
        if (bool(post) == !_articleBanner->isHidden())
            return;
        _bannerTitle->setVisible(!post);
        _typewriterLabel->setVisible(!post);
        _articleBanner->setVisible(post != nullptr);
        applyLayout(SizeManager::manager()->metrics());
        updateBannerPlayback();
    });

    auto *backToTop = new BackToTopButton(this);
    backToTop->stackUnder(_topBar);
    connect(_content, &ContentWidget::readingChanged, this, [this, backToTop] {
        backToTop->setSuppressed(_content->reading());
        applyLayout(SizeManager::manager()->metrics());
        updateBannerPlayback();
    });
    connect(backToTop, &QAbstractButton::clicked, this, [this] { scrollTo(0); });
    // 等新一页布局更新后再平滑定位。
    connect(_content, &ContentWidget::scrollRequested, this, &BasicFramework::scrollTo, Qt::QueuedConnection);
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
    trackScrolling();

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

#ifdef Q_OS_WIN
    resize(Metrics::InitialWidth, Metrics::InitialHeight);
#endif

    applyLayout(SizeManager::manager()->metrics());
    logBannerFont("title", _bannerTitle, _bannerTitle->text());
    logBannerFont("subtitle", _typewriterLabel, data.homeText.subtitles.value(0));

    // 滚动移动内容容器，布局/窗口缩放改变视口或 Banner 的几何；均按需更新，无轮询。
    for (QWidget *widget: {viewport(), _scrollContent, static_cast<QWidget *>(_bannerCarousel)})
        widget->installEventFilter(this);
    connect(&settings, &DisplaySettings::bannerChanged, this, [this] {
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
    motion(settings.options().reduceMotion);

#ifdef Q_OS_WASM
    connect(_content, &ContentWidget::activeLinkChanged, this, syncCollectionLocation);
    const auto uri = emscripten::val::global("document")["baseURI"].as<std::string>();
    const QUrl url(QString::fromStdString(uri));
    const QUrlQuery query(url);
    if (query.hasQueryItem("post") || hasCollection(query))
        _content->openLink(url);
#endif
}
