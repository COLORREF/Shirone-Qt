#include "Core/AppResources/AppResources.h"
#include "Core/AppResources/Internal/CollectionData.h"
#include "Core/AppResources/Internal/GalleryData.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "Core/Music/MusicPlayer.h"
#include "Widgets/AlbumsPage/AlbumGallery.h"
#include "Widgets/AboutPage/AboutPage.h"
#include "Widgets/AlbumsPage/AlbumsPage.h"
#include "Widgets/AnimePage/AnimeCard.h"
#include "Widgets/AnimePage/AnimePage.h"
#include "Widgets/AnnouncementCard/AnnouncementCard.h"
#include "Widgets/ArchivePage/ArchivePage.h"
#include "Widgets/CardControls/CardFlow.h"
#include "Widgets/CompassPage/CompassPage.h"
#include "Widgets/DisplayPanel/DisplayPanel.h"
#include "Widgets/FriendsPage/FriendsPage.h"
#include "Widgets/Markdown/Lightbox.h"
#include "Widgets/Markdown/View.h"
#include "Widgets/MarkdownHost/MarkdownHost.h"
#include "Widgets/MomentsPage/MomentCard.h"
#include "Widgets/MomentsPage/MomentGallery.h"
#include "Widgets/MomentsPage/MomentsPage.h"
#include "Widgets/MusicPlayerCard/MusicPlayerCard.h"
#include "Widgets/PageTexture/PageTexture.h"
#include "Widgets/Pagination/Pagination.h"
#include "Widgets/ShowcasePage/ShowcasePage.h"
#include "Widgets/TimelinePage/TimelinePage.h"
#include "Widgets/TopBar/NavigationDrawer.h"
#include "Widgets/TopBar/TopBar.h"
#include "Widgets/ViewportImage.h"
#include "index/SiteLinks.h"

#include <QAbstractAnimation>
#include <QAbstractButton>
#include <QAudioDevice>
#include <QBuffer>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QMediaDevices>
#include <QPainter>
#include <QPaintEvent>
#include <QProgressBar>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrlQuery>
#include <QtTest>
#include <algorithm>

namespace
{
    QAbstractButton *button(QWidget *parent, const QString &label)
    {
        for (auto *item: parent->findChildren<QAbstractButton *>())
            if (item->isVisible() && (item->text() == label || item->accessibleName() == label))
                return item;
        return nullptr;
    }

    QSlider *slider(QWidget *parent, const QString &label)
    {
        for (auto *item: parent->findChildren<QSlider *>())
            if (item->accessibleName() == label && item->isVisible())
                return item;
        return nullptr;
    }

    QString imageUrl(QSize size, QColor color)
    {
        QImage image(size, QImage::Format_RGB32);
        image.fill(color);
        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        return "data:image/png;base64," + QString::fromLatin1(buffer.data().toBase64());
    }

    Home::Albums albumsData()
    {
        Home::Albums data;
        data.title = "相册";
        data.tags = {"街景", "C++", "Events"};
        data.items = {
            {"Qt_6-8", "Orbit", "C++ & Qt", "2025-08-01", "Tokyo", imageUrl({40, 30}, Qt::blue), {"C++", "Events"}, 2},
            {"OldTown", "巷口", "傍晚", "2025-07-01", "西安", {}, {"街景"}, 3},
            {"Private", "随拍", {}, {}, {}, {}, {"街景"}, 0, true}};
        return data;
    }

    Home::Anime animeData()
    {
        Home::Anime data;
        data.title = "番剧";
        data.tags = {"completed", "watching", "planned", "onHold", "dropped"};
        for (const auto &status: data.tags)
        {
            Home::AnimeItem item;
            item.title = "Series " + QString::number(data.items.size() + 1);
            item.status = status;
            data.items.append(item);
        }
        auto &first = data.items.first();
        first.url = QUrl("https://example.org/series/1");
        first.coverUrl = imageUrl({40, 60}, Qt::blue);
        first.watched = first.total = 12;
        auto &second = data.items[1];
        second.title = "Orbit";
        second.description = "C++ & Qt";
        second.year = "2024";
        second.studio = "Moon";
        second.genres = {"Action", "Sci-Fi"};
        second.watched = 8;
        second.total = 12;
        return data;
    }

    Home::TopBar navigationData()
    {
        using Icon = UiMetrics::IconKind;
        Home::TopBar data;
        data.title = "Shirone";
        data.links = {{"首页", Icon::HomeOutline, QUrl("/")},
                      {"更多",
                       Icon::Apps,
                       {},
                       {{"时间线", Icon::Timeline, QUrl("/timeline/")},
                        {"项目", Icon::Projects, QUrl("/projects/")},
                        {"我的设备", Icon::Devices, QUrl("/devices/")},
                        {"游戏", Icon::Games, QUrl("/games/")},
                        {"技能", Icon::Skills, QUrl("/skills/")},
                        {"关于", Icon::About, QUrl("/about/")},
                        {"GitHub", Icon::GitHub, QUrl("https://github.com/")}}}};
        return data;
    }

    Home::Compass compassData()
    {
        Home::Compass data;
        data.title = "站点罗盘";
        Home::CompassGroup dev{"dev", "开发", "常用工具", UiMetrics::IconKind::Compass};
        dev.entries = {
            {"Orbit", "C++ & Qt", "www.guide.example", {}, QUrl("https://www.guide.example/path?a=1&b=2")},
            {"Manual", {}, "docs.example", {}, QUrl("https://docs.example"), UiMetrics::IconKind::Star},
            {"Editor", QString(50, 'x'), "edit.example", imageUrl({30, 20}, Qt::blue), QUrl("https://edit.example")}};
        Home::CompassGroup art{"art", "设计"};
        art.entries = {{"Color", "Palette", "paint.example", {}, QUrl("https://paint.example")}};
        data.groups = {dev, art};
        return data;
    }
} // namespace

class DisplayTests final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        Home::DisplayOptions defaults;
        defaults.reduceMotion = true;
        defaults.textureScale = 1.3;
        DisplaySettings::instance().initialize(defaults);
    }

    void init()
    {
        DisplaySettings::instance().reset();
    }

    void longPageTransition()
    {
        struct StripePage final : QWidget
        {
            QRect painted;
            void paintEvent(QPaintEvent *event) override
            {
                painted = event->rect();
                QPainter painter(this);
                painter.fillRect(rect(), Qt::blue);
                painter.fillRect(0, 4000, width(), 500, Qt::red);
            }
        };
        auto options = DisplaySettings::instance().options();
        options.reduceMotion = false;
        DisplaySettings::instance().apply(options);
        QScrollArea area;
        area.resize(400, 300);
        auto *pages = new TransitionStackedWidget;
        auto *source = new StripePage;
        source->setFixedSize(360, 8000);
        pages->addWidget(source);
        pages->addWidget(new QWidget);
        area.setWidget(pages);
        area.show();
        QTRY_VERIFY(area.verticalScrollBar()->maximum() > 4500);
        area.verticalScrollBar()->setValue(4096);
        pages->setCurrentIndex(1);
        const auto center = [&] {
            source->painted = {};
            const auto image = area.viewport()->grab().toImage();
            return image.pixelColor(image.rect().center());
        };
        QCOMPARE(center(), QColor(Qt::red));
        QVERIFY(source->painted.contains(100, 4100));
        QVERIFY(source->painted.height() <= 2 * area.height());
        area.verticalScrollBar()->setValue(100);
        QCOMPARE(center(), QColor(Qt::blue));
        QVERIFY(source->painted.contains(100, 200));
        pages->setCurrentIndex(0);
        QCOMPARE(pages->currentWidget(), source);
        QVERIFY(!source->graphicsEffect());
    }

    void imageRequests()
    {
        // 由本机服务器控制回复时机，单独统计下载次数和接收者回调次数。
        QHash<QByteArray, QTcpSocket *> pending;
        QStringList paths;
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            auto *socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, &server, [&, socket] {
                if (!socket->canReadLine())
                    return;
                const auto line = socket->readLine();
                if (!line.startsWith("GET "))
                    return;
                const auto name = line.split(' ').value(1);
                socket->readAll();
                paths.append(QString::fromLatin1(name));
                pending.insert(name, socket);
            });
        });
        auto &resources = AppResources::instance();
        const auto url = [&](const QString &name) {
            return QUrl(QString("http://127.0.0.1:%1/%2").arg(server.serverPort()).arg(name));
        };
        int delivered = 0;
        auto ready = [&](const QImage &image, const QByteArray &) {
            QCOMPARE(image.size(), QSize(4, 3));
            ++delivered;
        };
        QObject page;
        auto *duplicate = resources.loadImage(url("shared"), &page, ready);
        resources.loadImage(url("shared"), &page, ready);
        resources.loadImage(url("shared"), &page, ready);
        auto *active = resources.loadImage(url("cancel"), &page, ready);
        resources.loadImage(url("a"), &page, ready);
        resources.loadImage(url("b"), &page, ready);
        auto *queued = resources.loadImage(url("skip"), &page, ready);
        resources.loadImage(url("next"), &page, ready);
        QTRY_COMPARE(paths.size(), 4);
        QCOMPARE(paths.count("/shared"), 1);
        QVERIFY(pending.contains("/cancel"));
        delete duplicate;
        delete queued;
        delete active;
        QTRY_VERIFY(pending.contains("/next"));
        QTRY_COMPARE(pending["/cancel"]->state(), QAbstractSocket::UnconnectedState);
        QVERIFY(!pending.contains("/skip"));
        const auto png = QByteArray::fromBase64(imageUrl({4, 3}, Qt::green).section(',', 1).toLatin1());
        const auto reply = [&](QTcpSocket *socket) {
            socket->write("HTTP/1.1 200 OK\r\nContent-Type: image/png\r\nConnection: close\r\nContent-Length: " +
                          QByteArray::number(png.size()) + "\r\n\r\n" + png);
            socket->disconnectFromHost();
        };
        reply(pending.take("/shared"));
        QTRY_COMPARE(delivered, 2);
        // 交付后没有应用级缓存，再次索取同一地址会重新走网络层。
        resources.loadImage(url("shared"), &page, ready);
        QTRY_COMPARE(paths.count("/shared"), 2);
        QCOMPARE(paths.size(), 6);
        reply(pending.take("/shared"));
        QTRY_COMPARE(delivered, 3);
    }

    void imageLifetime()
    {
        QScrollArea scroller;
        scroller.resize(240, 180);
        auto *content = new QWidget;
        content->resize(200, 1500);
        scroller.setWidget(content);
        QWidget tile(content);
        tile.setGeometry(0, 680, 160, 100);
        QImage image;
        int loaded = 0;
        ViewportImage request(
            &tile,
            [&](const QImage &result, const QByteArray &) {
                ++loaded;
                image = result;
            },
            [&] { image = {}; });
        const QUrl red(imageUrl({20, 10}, Qt::red));
        request.setSource(red);
        scroller.show();
        QTRY_VERIFY(tile.isVisible());
        // 整页快照会绘制视口之外的卡片，不能因此加载离屏资源。
        content->grab();
        QVERIFY(!request.active());
        auto *bar = scroller.verticalScrollBar();
        bar->setValue(630);
        QTRY_COMPARE(loaded, 1);
        QVERIFY(!image.isNull());
        tile.resize(140, 90);
        tile.repaint();
        bar->setValue(800);
        QVERIFY(!image.isNull());
        bar->setValue(630);
        tile.repaint();
        QCOMPARE(loaded, 1);
        bar->setValue(0);
        QTRY_VERIFY(image.isNull());
        QVERIFY(!request.active());
        bar->setValue(630);
        QTRY_COMPARE(loaded, 2);
        content->hide();
        QVERIFY(image.isNull());
        content->show();
        tile.grab();
        QVERIFY(request.active());
        // data: 回复可能已就绪但尚未派发。换源时撤销旧订阅，不得用旧图覆盖新图。
        request.setSource(QUrl(imageUrl({5, 6}, Qt::blue)));
        QTRY_COMPARE(loaded, 3);
        QCOMPARE(image.size(), QSize(5, 6));
        request.setSource(QUrl("data:image/png;base64,YmFk"));
        QTRY_COMPARE(loaded, 4);
        QVERIFY(image.isNull());
        tile.repaint();
        QCoreApplication::processEvents();
        QCOMPARE(loaded, 4);
    }

    void scrollingImageGrid()
    {
        QSet<int> held;
        QScrollArea scroller;
        scroller.resize(350, 180);
        auto *content = new QWidget;
        content->resize(300, 3000);
        scroller.setWidget(content);
        const QUrl source(imageUrl({10, 10}, Qt::blue));
        for (int i = 0; i < 90; ++i)
        {
            auto *tile = new QWidget(content);
            tile->setGeometry(i % 3 * 100, i / 3 * 100, 100, 100);
            auto *loader = new ViewportImage(
                tile, [&, i](const QImage &, const QByteArray &) { held.insert(i); }, [&, i] { held.remove(i); });
            loader->setSource(source);
        }
        scroller.show();
        QTRY_COMPARE(held.size(), 6);
        auto *bar = scroller.verticalScrollBar();
        // 三列共享相同图片地址。往返跨越多屏后仅保留当前两行，不丢失或累积订阅。
        for (int round = 0; round < 2; ++round)
        {
            for (int y: {600, 1200, 1800, 2400, 1800, 1200, 600, 0})
            {
                bar->setValue(y);
                QSet<int> expected;
                for (int i = 0; i < 6; ++i)
                    expected.insert(y / 100 * 3 + i);
                QTRY_COMPARE(held, expected);
            }
        }
        scroller.hide();
        QVERIFY(held.isEmpty());
    }

    void preferences()
    {
        auto &settings = DisplaySettings::instance();
        QSignalSpy changed(&settings, &DisplaySettings::changed);
        QSignalSpy grid(&settings, &DisplaySettings::gridChanged);
        QSignalSpy texture(&settings, &DisplaySettings::textureChanged);
        auto options = settings.defaults();
        settings.apply(options);
        QCOMPARE(changed.count(), 0);
        options.grid = !options.grid;
        settings.apply(options);
        settings.apply(options);
        QCOMPARE(grid.count(), 1);
        QCOMPARE(grid.first().first().toBool(), options.grid);
        QCOMPARE(texture.count(), 0);
        ++options.textureScale;
        settings.apply(options);
        QCOMPARE(texture.count(), 1);
        QCOMPARE(changed.count(), 2);
        settings.reset();
        QCOMPARE(changed.count(), 3);
        QCOMPARE(texture.count(), 2);
        QCOMPARE(grid.count(), 2);
        QVERIFY(!settings.modified());
    }

    void sidebarActions()
    {
        const QList<Home::TaxonomyItem> series{{"a", "Alpha", 1}, {"b", "Beta", 2}};
        DirectoryCard card(DirectoryCard::Kind::Series, series, 1, nullptr);
        card.show();
        QSignalSpy selected(&card, &DirectoryCard::itemActivated);
        QSignalSpy all(&card, &DirectoryCard::viewAllRequested);
        QVERIFY(!button(&card, "Beta"));
        auto *first = button(&card, "Alpha");
        auto *more = button(&card, "查看全部系列");
        QVERIFY(first && more);
        QTest::keyClick(first, Qt::Key_Return);
        QCOMPARE(selected.size(), 1);
        QCOMPARE(selected.takeFirst().at(0).toString(), "a");
        more->click();
        QCOMPARE(all.size(), 1);

        Home::Announcement data;
        data.id = "welcome";
        data.enabled = true;
        data.text = "Hello";
        AnnouncementCard notice(data, nullptr);
        notice.show();
        QSignalSpy dismissed(&notice, &AnnouncementCard::dismissRequested);
        for (auto *action: notice.findChildren<QAbstractButton *>())
            if (action->accessibleName() == "关闭公告")
                action->click();
        QTRY_VERIFY(notice.isHidden());
        QCOMPARE(dismissed.size(), 1);
        QCOMPARE(dismissed.takeFirst().at(0).toString(), data.id);
    }

    void musicProgress()
    {
        const QDir audio("run/server/www/assets/music");
        const auto source = [&](const QString &file) {
            return QUrl::fromLocalFile(audio.absoluteFilePath(file)).toString();
        };
        Home::Music music;
        music.enabled = true;
        music.defaultVolume = 0;
        music.tracks = {{"daybreak", "Daybreak", {}, {}, 36, source("daybreak.mp3")},
                        {"moonlit", "Moonlit", {}, {}, -1, source("moonlit.mp3")}};
        MusicPlayerCard card(music);
        card.resize(300, card.sizeHint().height());
        card.show();
        auto *player = card.findChild<MusicPlayer *>();
        auto *progress = slider(&card, "播放进度");
        auto *volume = slider(&card, "音量");
        auto *play = button(&card, "播放");
        auto *next = button(&card, "下一首");
        auto *previous = button(&card, "上一首");
        auto *list = button(&card, "播放列表");
        QVERIFY(player && progress && volume && play && next && previous && list);
        QCOMPARE(volume->value(), 0);
        QCOMPARE(progress->maximum(), 36);
        list->click();
        auto *current = button(&card, "Daybreak");
        QVERIFY(current && current->isChecked() && button(&card, "Moonlit"));
        list->click();
        QVERIFY(!current->isVisible());
        QTest::mousePress(progress, Qt::LeftButton, {}, QPoint(progress->width() / 4, progress->height() / 2));
        QVERIFY(progress->isSliderDown() && qAbs(progress->sliderPosition() - 9) <= 1);
        QCOMPARE(player->position(), 0); // 拖动时只预览，松开才向播放器提交位置。
        QTest::mouseRelease(progress, Qt::LeftButton, {}, progress->rect().center());
        QVERIFY(!progress->isSliderDown() && qAbs(progress->value() - 18) <= 1);
        const int middle = progress->value();
        QTest::keyClick(progress, Qt::Key_Right);
        QCOMPARE(progress->value(), middle + 1);
        QCOMPARE(player->position(), middle + 1);
        if (QMediaDevices::defaultAudioOutput().isNull())
            QSKIP("没有默认音频输出设备，跳过实际播放");

        // 只比较已播放区间的中段，避免把滑块前移当作波浪动画。
        const QRect segment(progress->width() / 8, 0, progress->width() / 4, progress->height());
        const auto frame = [&] { return progress->grab(segment).toImage(); };
        const auto flat = frame();
        auto &settings = DisplaySettings::instance();
        auto options = settings.options();
        options.reduceMotion = false;
        settings.apply(options);
        play->click();
        QTRY_COMPARE(player->state(), MusicPlayer::State::Playing);
        QTRY_COMPARE(play->accessibleName(), "暂停");
        QTRY_VERIFY(progress->value() > middle + 1);
        QTest::qWait(550); // 等振幅展开，单独验证波形持续流动。
        const auto wave = frame();
        QVERIFY(wave != flat);
        QTRY_VERIFY(frame() != wave);
        play->click();
        QTRY_COMPARE(player->state(), MusicPlayer::State::Paused);
        QTRY_COMPARE(play->accessibleName(), "播放");
        const int paused = progress->value();
        QTRY_COMPARE(frame(), flat);
        QTest::qWait(80);
        QCOMPARE(frame(), flat);
        QCOMPARE(progress->value(), paused);

        settings.reset();
        play->click();
        QTRY_VERIFY(progress->value() > paused);
        const auto reduced = frame();
        QTest::qWait(80);
        QCOMPARE(frame(), reduced);
        next->click();
        QTRY_COMPARE(player->index(), 1);
        QTRY_COMPARE(progress->maximum(), 31); // 第二首没有预设时长，等待解码器回报。
        QTRY_COMPARE(player->state(), MusicPlayer::State::Playing);
        previous->click();
        QTRY_COMPARE(player->index(), 0);
        QTRY_COMPARE(player->state(), MusicPlayer::State::Playing);
        player->seek(35);
        QTRY_COMPARE(player->index(), 1);
        QTRY_COMPARE(player->state(), MusicPlayer::State::Playing);
        QCOMPARE(volume->value(), 0);
        play->click();
    }

    void tagWrapping()
    {
        const QList<Home::TaxonomyItem> tags{{"a", "Accessibility", 1}, {"b", "Collapse", 2}};
        TagCloud cloud(tags, TagCloud::Style::Index, UiMetrics::Viewport::NormalRem, nullptr);
        cloud.resize(600, 100);
        cloud.show();
        auto *first = button(&cloud, tags.first().name);
        auto *last = button(&cloud, tags.last().name);
        QVERIFY(first && last);
        QCOMPARE(first->height(), UiMetrics::TagChip::Height);
        QCOMPARE(last->y(), first->y());
        cloud.resize(qMax(first->width(), last->width()), cloud.height());
        QTRY_VERIFY(last->y() > first->geometry().bottom());
        QTRY_COMPARE(last->geometry().bottom() + 1, last->parentWidget()->height());
        cloud.resize(600, cloud.height());
        QTRY_COMPARE(last->parentWidget()->height(), first->height());
    }

    void archiveGroups()
    {
        Home::HomeData data;
        Home::PostSummary post;
        post.id = "one";
        post.title = "First post";
        post.seriesId = "demo";
        data.posts.append(post);
        data.series.append({"demo", "Demo", 1});
        data.archive.years.append({"2026", {post.id}});
        QWidget footer;
        TransitionStackedWidget pages;
        pages.addWidget(new QWidget(&pages));
        auto *page = new ArchivePage(data, &footer, &pages);
        pages.addWidget(page);
        pages.resize(800, 600);
        pages.show();
        using View = ArchivePage::View;
        connect(page, &ArchivePage::navigationRequested, page, &ArchivePage::navigate);
        page->navigate(View::All);
        QTRY_VERIFY(button(page, "2026"));
        auto *year = button(page, "2026");
        QTRY_VERIFY(button(page, post.title));
        const int expanded = year->parentWidget()->height();
        QTest::keyClick(year, Qt::Key_Return);
        QTRY_VERIFY(year->parentWidget()->height() < expanded);
        auto *row = button(page, post.title);
        QVERIFY(row && !row->isEnabled());
        year->click();
        QTRY_COMPARE(year->parentWidget()->height(), expanded);
        page->navigate(View::SeriesIndex);
        QTRY_VERIFY(button(page, "Demo"));
        button(page, "Demo")->click();
        QTRY_VERIFY(button(page, "系列"));
        auto *crumb = button(page, "系列");
        for (auto *sibling: crumb->parentWidget()->findChildren<QWidget *>(Qt::FindDirectChildrenOnly))
            if (sibling != crumb)
                QVERIFY(sibling->x() > crumb->geometry().right());
        QSignalSpy selected(page, &ArchivePage::postRequested);
        QVERIFY(button(page, post.title));
        button(page, post.title)->click();
        QCOMPARE(selected.size(), 1);
        QCOMPARE(selected.takeFirst().at(0).toString(), post.id);
    }

    void friendLinks()
    {
        const SiteLinks links(Home::HomeData{});
        const QUrl base("https://example.org/blog/");
        const auto target = links.resolve(QUrl("/friends/?tag=Blog"), base);
        QCOMPARE(target.kind, SiteLinks::Kind::Friends);
        QCOMPARE(target.url, QUrl("https://example.org/blog/friends/?tag=Blog"));
        QCOMPARE(links.resolve(QUrl("https://example.org/blog/friends"), base).kind, SiteLinks::Kind::Friends);
        QCOMPARE(links.resolve(QUrl("https://other.org/blog/friends/"), base).kind, SiteLinks::Kind::External);
        QCOMPARE(links.resolve(QUrl("https://example.org/friends/"), base).kind, SiteLinks::Kind::External);
    }

    void collectionAddresses()
    {
        const QUrl base("https://example.org/blog/");
        const QUrl entry("https://example.org/blog/index.html?source=test&post=old#heading");
        const SiteLinks links(Home::HomeData{});
        const QString query = "C++ & Qt + 50% / 中文#";
        for (const auto &route: Site::Collections)
        {
            const Site::CollectionState state{route.searchable ? query : QString(), route.filterKey ? "test" : "",
                                              route.paginated ? 3 : 1,
                                              route.detailKey ? "Photo_1" : ""};
            const auto page = route.location(state);
            const auto shared = Site::browserLocation(entry, page);
            QCOMPARE(shared.path(), entry.path());
            QVERIFY(!shared.hasFragment());
            QCOMPARE(QUrlQuery(shared).queryItemValue("source"), "test");
            QVERIFY(!QUrlQuery(shared).hasQueryItem("post"));
            QVERIFY(Site::hasCollection(QUrlQuery(shared)));
            const auto resolved = links.resolve(shared, base);
            QCOMPARE(resolved.kind, route.kind);
            QVERIFY(route.read(resolved.url, {"test"}) == state);
            QCOMPARE(Site::browserLocation(shared, page), shared);
            QCOMPARE(Site::browserLocation(shared, QUrl("/")), QUrl("https://example.org/blog/index.html?source=test"));
        }
        const auto switched = Site::browserLocation(QUrl("https://example.org/blog/?anime=1&status=watching&page=2"),
                                                    Site::Compass.location({{}, "tools"}));
        QCOMPARE(switched, QUrl("https://example.org/blog/?compass=1&group=tools"));
        QCOMPARE(Site::browserLocation(entry, QUrl("/archive/")), entry);
        QVERIFY(Site::Moments.read(QUrl("?tag=unknown&page=5"), {}).selection.isEmpty());
        QCOMPARE(Site::Moments.read(QUrl("?page=5"), {}).page, 1);
    }

    void moreRoutes()
    {
        const QUrl base("https://example.org/blog/");
        Home::HomeData data;
        const SiteLinks links(data);
        data.timeline.enabled = data.projects.enabled = data.devices.enabled = false;
        data.games.enabled = data.skills.enabled = data.about.enabled = false;
        const SiteLinks disabled(data);
        for (const auto &route: {Site::Timeline, Site::Projects, Site::Devices, Site::Games, Site::Skills, Site::About})
        {
            const auto url = route.location({});
            QCOMPARE(links.resolve(url, base).kind, route.kind);
            QCOMPARE(disabled.resolve(url, base).kind, Site::Kind::Ignore);
            QCOMPARE(disabled.resolve(Site::browserLocation(base, url), base).kind, Site::Kind::Ignore);
        }
        const QUrl entry("https://example.org/blog/?projects=1&q=Qt&category=desktop&ref=menu");
        QCOMPARE(Site::browserLocation(entry, Site::About.location({})), QUrl("https://example.org/blog/?ref=menu&about=1"));
        QCOMPARE(Site::Skills.read(entry, {}).query, QString());
        QCOMPARE(Site::Skills.read(entry, {}).selection, "desktop");
    }

    void showcaseFilters()
    {
        QWidget footer;
        TransitionStackedWidget pages;
        pages.addWidget(new QWidget(&pages));
        Home::Projects data;
        data.title = "项目";
        data.categories = {{"app", "应用"}, {"web", "网站"}};
        Home::Project app;
        app.title = "Desktop";
        app.category = "app";
        app.technologies = {"C++", "Qt"};
        Home::Project web;
        web.title = "Blog";
        web.category = "web";
        web.phase = "building";
        data.items = {app, web};
        auto *page = new ShowcasePage(data, &footer, &pages);
        pages.addWidget(page);
        pages.resize(760, 980);
        page->applyLayout(ResponsiveLayout::forWidth(1200));
        pages.show();
        page->navigate(QUrl("/projects/?category=app&q=c%2B%2B"));
        QTRY_VERIFY(button(page, "应用"));
        auto *count = page->findChild<QLabel *>("projectsCount");
        auto *search = page->findChild<QLineEdit *>("projectsSearch");
        QVERIFY(count && search);
        QCOMPARE(count->text(), "1 个项目");
        QCOMPARE(search->text(), "c++");
        button(page, "网站")->click();
        QCOMPARE(count->text(), "0 个项目");
        QVERIFY(page->findChild<QLabel *>("projectsEmpty")->isVisible());
        search->selectAll();
        QTest::keyClicks(search, "BUILD");
        QCOMPARE(count->text(), "1 个项目");
        page->applyLayout(ResponsiveLayout::forWidth(390));
        QCOMPARE(page->findChild<QLineEdit *>("projectsSearch"), search);
        QCOMPARE(search->text(), "BUILD");
        QTRY_VERIFY(button(page, "网站") && button(page, "网站")->isChecked());
        QCOMPARE(QUrlQuery(page->location()).queryItemValue("category"), "web");
        QCOMPARE(QUrlQuery(page->location()).queryItemValue("q"), "BUILD");
    }

    void categoryOnlyPages()
    {
        QWidget footer;
        TransitionStackedWidget pages;
        pages.addWidget(new QWidget(&pages));
        auto skills = CollectionData::skills(QJsonDocument::fromJson(R"({
            "categories":[{"key":"app","label":"App"},{"key":"web","label":"Web"}],
            "items":[{"name":"C++","category":"app","level":"expert","icon":"simple-icons:cplusplus"},
                     {"name":"CSS","category":"web","level":"intermediate"}]
        })").object());
        QCOMPARE(skills.items.first().icon, UiMetrics::IconKind::Cpp);
        auto *page = new ShowcasePage(skills, &footer, &pages);
        pages.addWidget(page);
        pages.resize(750, 950);
        pages.show();
        page->navigate(QUrl("/skills/?category=app"));
        QTRY_VERIFY(button(page, "App"));
        QVERIFY(!page->findChild<QLineEdit *>());
        auto *count = page->findChild<QLabel *>("skillsCount");
        QCOMPARE(count->text(), "1 项技能");
        QCOMPARE(page->findChild<QProgressBar *>()->value(), 4);
        button(page, "App")->click();
        QCOMPARE(count->text(), "2 项技能");
        auto timeline = CollectionData::timeline(QJsonDocument::fromJson(R"({
            "categories":[{"key":"release","label":"Release"},{"key":"update","label":"Update"}],
            "items":[{"title":"v2","category":"release","date":"2026","links":[{"label":"Docs","url":"/about/"}]},
                     {"title":"v1","category":"update","date":"2025"}]
        })").object());
        auto *events = new TimelinePage(timeline, &footer, &pages);
        pages.addWidget(events);
        events->navigate(QUrl("/timeline/?category=release"));
        QTRY_VERIFY(button(events, "Docs"));
        QVERIFY(!events->findChild<QLineEdit *>());
        QSignalSpy opened(events, &SectionPage::linkRequested);
        button(events, "Docs")->click();
        QCOMPARE(opened.size(), 1);
        QCOMPARE(opened.first().first().toUrl(), QUrl("/about/"));
        QCOMPARE(events->findChild<QLabel *>("timelineCount")->text(), "1 个节点");
        button(events, "Release")->click();
        QCOMPARE(events->findChild<QLabel *>("timelineCount")->text(), "2 个节点");
    }

    void aboutBody()
    {
        QWidget footer;
        TransitionStackedWidget pages;
        pages.addWidget(new QWidget(&pages));
        auto *page = new AboutPage(QJsonDocument::fromJson(R"([
            {"type":"heading","id":"intro","level":1,"spans":[{"text":"Intro"}]}
        ])").array(), &footer, &pages);
        pages.addWidget(page);
        pages.resize(700, 900);
        pages.show();
        QVERIFY(!page->findChild<Markdown::View *>());
        page->navigate(QUrl("/about/"));
        QTRY_VERIFY(page->findChild<Markdown::View *>());
        auto *body = page->findChild<Markdown::View *>();
        QSignalSpy links(page, &SectionPage::linkRequested);
        QSignalSpy anchors(page, &SectionPage::scrollToPositionRequested);
        emit body->linkActivated("#intro");
        QTRY_COMPARE(anchors.size(), 1);
        QVERIFY(links.isEmpty());
        emit body->linkActivated("/projects/");
        QTRY_COMPARE(links.size(), 1);
        QCOMPARE(links.first().first().toUrl(), QUrl("/projects/"));
        page->applyLayout(ResponsiveLayout::forWidth(390));
        QCOMPARE(page->findChild<Markdown::View *>(), body);
    }

    void collectionSearchLayout()
    {
        Home::Friends data;
        data.title = "友链";
        data.pageSize = 2;
        data.items = {{"Example", "Theme", "one.test", {}, QUrl("https://one.test/"), {"Blog"}}};
        QWidget footer;
        TransitionStackedWidget pages;
        pages.addWidget(new QWidget(&pages));
        auto *page = new FriendsPage(data, &footer, &pages);
        pages.addWidget(page);
        pages.resize(760, 900);
        page->applyLayout(ResponsiveLayout::forWidth(1200));
        pages.show();
        page->navigate(QUrl("/friends/"));
        QTRY_VERIFY(button(page, "Example"));
        QPointer<QLineEdit> search = page->findChild<QLineEdit *>("friendsSearch");
        QVERIFY(search);
        search->setFocus();
        QTRY_VERIFY(search->hasFocus());
        QTest::keyClicks(search, "Example");
        search->setSelection(1, 2);
        const auto url = page->location();
        QSignalSpy changed(page, &CollectionPage::locationChanged);
        page->applyLayout(ResponsiveLayout::forWidth(450));
        QVERIFY(search && search->hasFocus());
        QCOMPARE(search->selectedText(), "xa");
        QVERIFY(search->isUndoAvailable());
        QCOMPARE(page->location(), url);
        QCOMPARE(changed.size(), 0);

        pages.setCurrentIndex(0);
        QTRY_VERIFY(page->isHidden());
        QPointer<QLabel> count = page->findChild<QLabel *>("friendsCount");
        page->applyLayout(ResponsiveLayout::forWidth(1200));
        QVERIFY(count);
        page->navigate(url);
        QTRY_VERIFY(!count && button(page, "Example"));
        QVERIFY(search);
        QCOMPARE(search->text(), "Example");
        QCOMPARE(search->font().pixelSize(), ResponsiveLayout::forWidth(1200).rootFontSize());
        QCOMPARE(changed.size(), 0);
    }

    void friends()
    {
        Home::Friends data;
        data.title = "友链";
        data.pageSize = 2;
        data.tags = {"Blog", "C++", "Framework"};
        data.items = {{"Mizuki", "Theme", "one.test", {}, QUrl("https://one.test/"), {"Blog"}},
                      {"Astro", "Web", "two.test", {}, QUrl("https://two.test/"), {"Framework"}},
                      {"Tools", "C++ & Qt", "three.test", {}, QUrl("https://three.test/"), {"C++"}}};
        QWidget footer;
        TransitionStackedWidget pages;
        pages.addWidget(new QWidget(&pages));
        auto *page = new FriendsPage(data, &footer, &pages);
        pages.addWidget(page);
        pages.resize(760, 800);
        page->applyLayout(ResponsiveLayout::forWidth(1200));
        pages.show();
        page->navigate(QUrl("/friends/"));
        QTRY_VERIFY(button(page, "Mizuki") && button(page, "Astro"));
        auto *first = button(page, "Mizuki");
        auto *second = button(page, "Astro");
        QTRY_VERIFY(second->x() > first->geometry().right());
        QCOMPARE(second->y(), first->y());
        QSignalSpy opened(page, &FriendsPage::linkRequested);
        QTest::keyClick(first, Qt::Key_Return);
        QCOMPARE(opened.size(), 1);
        QCOMPARE(opened.first().first().toUrl(), data.items.first().url);

        auto *pager = page->findChild<Pagination *>();
        auto *search = page->findChild<QLineEdit *>("friendsSearch");
        auto *empty = page->findChild<QLabel *>("friendsEmpty");
        QVERIFY(pager && pager->isVisible() && search && empty);
        QCOMPARE(pager->accessibleName(), QStringLiteral("友链分页"));
        auto *next = pager->findChild<QAbstractButton *>("nextPage");
        QVERIFY(next && next->isEnabled());
        next->click();
        QTRY_VERIFY(button(page, "Tools") && !button(page, "Mizuki"));
        QCOMPARE(QUrlQuery(page->location()).queryItemValue("page"), "2");
        QTest::keyClicks(search, "Astro Web");
        QTRY_VERIFY(empty->isVisible());
        for (const auto *field: {"ASTRO", "Web", "two.test", "Framework"})
        {
            search->selectAll();
            QTest::keyClicks(search, field);
            QTRY_VERIFY(button(page, "Astro") && !button(page, "Mizuki") && !button(page, "Tools"));
        }
        QCOMPARE(pager->currentPage(), 1);
        QVERIFY(!pager->isVisible());
        QVERIFY(button(page, "Blog") && button(page, "Framework"));
        button(page, "Blog")->click();
        QTRY_VERIFY(empty->isVisible());
        button(page, "Framework")->click();
        QTRY_VERIFY(button(page, "Astro") && !empty->isVisible());
        button(page, "Framework")->click();
        QVERIFY(!QUrlQuery(page->location()).hasQueryItem("tag"));

        const SiteLinks links(Home::HomeData{});
        const QUrl base("https://example.org/");
        const auto deep = links.resolve(QUrl("?friends&q=C%2B%2B+%26+Qt&tag=C%2B%2B"), base);
        QCOMPARE(deep.kind, SiteLinks::Kind::Friends);
        page->navigate(deep.url);
        QTRY_VERIFY(button(page, "Tools"));
        QCOMPARE(search->text(), "C++ & Qt");
        const QUrlQuery restored(links.resolve(page->location(), base).url);
        QCOMPARE(restored.queryItemValue("tag", QUrl::FullyDecoded), "C++");
        QCOMPARE(restored.queryItemValue("q", QUrl::FullyDecoded), "C++ & Qt");
        pages.setCurrentIndex(0);
        pages.resize(320, 900);
        page->applyLayout(ResponsiveLayout::forWidth(320));
        page->navigate(QUrl("/friends/"));
        QTRY_VERIFY(button(page, "Mizuki") && button(page, "Astro"));
        first = button(page, "Mizuki");
        second = button(page, "Astro");
        QTRY_VERIFY(second->y() > first->geometry().bottom());
        QCOMPARE(first->x(), second->x());
        QCOMPARE(pages.width(), 320);
        for (auto *card: {first, second})
            QVERIFY(pages.rect().contains(QRect(card->mapTo(&pages, QPoint()), card->size())));
    }

    void moments()
    {
        const SiteLinks links(Home::HomeData{});
        const QUrl base("https://example.org/blog/");
        const auto target = links.resolve(QUrl("/moments/?tag=Life"), base);
        QCOMPARE(target.kind, SiteLinks::Kind::Moments);
        QCOMPARE(target.url, QUrl("https://example.org/blog/moments/?tag=Life"));
        QCOMPARE(links.resolve(QUrl("https://other.org/blog/moments/"), base).kind, SiteLinks::Kind::External);
        QCOMPARE(links.resolve(QUrl("https://example.org/moments/"), base).kind, SiteLinks::Kind::External);

        Home::Moments data;
        data.title = "动态";
        data.pageSize = 2;
        data.tags = {"Life", "C++"};
        Home::Moment post;
        post.publishedAt = QDateTime::fromString("2026-01-01T12:30:00Z", Qt::ISODate);
        for (const auto &text: QStringList{"Coffee", "Hiking", "C++ & Qt"})
        {
            post.id = QString::number(data.items.size() + 1);
            post.pinned = data.items.isEmpty();
            post.tags = {text.contains("Qt") ? "C++" : "Life"};
            post.text = text;
            post.blocks = {QJsonObject{{"type", "paragraph"}, {"spans", QJsonArray{QJsonObject{{"text", text}}}}}};
            data.items.append(post);
        }
        data.items.last().location = "Tokyo";
        QWidget footer;
        TransitionStackedWidget pages;
        pages.addWidget(new QWidget(&pages));
        auto *page = new MomentsPage(data, {}, &footer, &pages);
        pages.addWidget(page);
        pages.resize(760, 900);
        page->applyLayout(ResponsiveLayout::forWidth(1200));
        pages.show();
        page->navigate(QUrl("/moments/"));
        auto visible = [page](const QString &id) {
            auto *card = page->findChild<MomentCard *>("moment-" + id);
            return card && card->isVisible();
        };
        QTRY_VERIFY(visible("1") && visible("2"));
        QCOMPARE(page->findChildren<MomentCard *>().size(), 2);
        QVERIFY(page->findChild<MomentCard *>("moment-1")->findChild<Markdown::View *>());
        auto *more = page->findChild<QAbstractButton *>("momentsMore");
        auto *search = page->findChild<QLineEdit *>("momentsSearch");
        auto *empty = page->findChild<QWidget *>("momentsEmpty");
        QVERIFY(more && more->isVisible() && search && empty);
        more->click();
        QTRY_VERIFY(visible("1") && visible("2") && visible("3") && !more->isVisible());
        QTest::keyClicks(search, "life");
        QTRY_VERIFY(visible("1") && visible("2") && !visible("3"));
        for (const auto *term: {"tokyo", "QT"})
        {
            search->selectAll();
            QTest::keyClicks(search, term);
            QTRY_VERIFY(!visible("1") && !visible("2") && visible("3"));
        }
        QCOMPARE(QUrlQuery(page->location()).queryItemValue("q"), "QT");
        QVERIFY(button(page, "Life") && button(page, "C++"));
        button(page, "Life")->click();
        QTRY_VERIFY(empty->isVisible() && !visible("3"));
        button(page, "Life")->click();
        QTRY_VERIFY(!empty->isVisible() && visible("3"));
        QVERIFY(!QUrlQuery(page->location()).hasQueryItem("tag"));

        const auto deep = links.resolve(QUrl("?moments=1&q=C%2B%2B+%26+Qt&tag=C%2B%2B"), base);
        QCOMPARE(deep.kind, SiteLinks::Kind::Moments);
        page->navigate(deep.url);
        QTRY_COMPARE(search->text(), "C++ & Qt");
        QVERIFY(visible("3") && button(page, "C++") && button(page, "C++")->isChecked());
        const QUrlQuery restored(links.resolve(page->location(), base).url);
        QCOMPARE(restored.queryItemValue("tag", QUrl::FullyDecoded), "C++");
        QCOMPARE(restored.queryItemValue("q", QUrl::FullyDecoded), "C++ & Qt");
        pages.resize(320, 900);
        page->applyLayout(ResponsiveLayout::forWidth(320));
        page->navigate(QUrl("/moments/"));
        QTRY_VERIFY(visible("1") && visible("2") && !visible("3"));
        QCOMPARE(pages.width(), 320);
        auto *card = page->findChild<MomentCard *>("moment-1");
        QTRY_VERIFY(pages.rect().contains(QRect(card->mapTo(&pages, QPoint()), card->size())));
    }

    void momentPreviewLayout()
    {
        Home::Moments data;
        data.title = "动态";
        data.pageSize = 1;
        Home::Moment item;
        item.id = "demo";
        const auto image = imageUrl({32, 32}, Qt::blue);
        item.images = {{image, image, "A", {32, 32}}, {image, image, "B", {32, 32}}};
        data.items.append(item);
        QWidget footer;
        TransitionStackedWidget pages;
        pages.addWidget(new QWidget(&pages));
        auto *page = new MomentsPage(data, {}, &footer, &pages);
        pages.addWidget(page);
        pages.resize(800, 960);
        page->applyLayout(ResponsiveLayout::forWidth(1200));
        pages.show();
        page->navigate(QUrl("/moments/"));
        QTRY_COMPARE(page->findChildren<QAbstractButton *>("momentTile").size(), 2);
        page->findChildren<QAbstractButton *>("momentTile").last()->click();
        QPointer<QAbstractButton> stage = page->findChild<QAbstractButton *>("momentStage");
        QVERIFY(stage && stage->isVisible());
        QCOMPARE(stage->toolTip(), "B");
        pages.resize(390, 960);
        page->applyLayout(ResponsiveLayout::forWidth(390));
        QTRY_VERIFY(stage && stage->isVisible() && stage->width() < 390);
        QCOMPARE(stage->toolTip(), "B");
        stage->click();
        QPointer<Markdown::Lightbox> box = pages.findChild<Markdown::Lightbox *>();
        QVERIFY(box && box->isVisible());
        pages.resize(800, 960);
        page->applyLayout(ResponsiveLayout::forWidth(1200));
        QTRY_VERIFY(box && box->isVisible() && stage && stage->width() > 390);
        QCOMPARE(box->accessibleName(), "B");
        QTest::keyClick(box, Qt::Key_Escape);
        QTRY_VERIFY(!box);
        QVERIFY(stage->isVisible());
    }

    void momentGrid()
    {
        const auto image = imageUrl({32, 32}, Qt::blue);
        for (int count: {1, 2, 3, 4})
        {
            QWidget window;
            window.resize(640, 640);
            MomentGallery gallery(QVector<Home::Photo>(count, {image, image, "图", {32, 32}}),
                                  MarkdownHost::style(ResponsiveLayout::forWidth(1200)), &window);
            gallery.resize(480, 1);
            window.show();
            const auto tiles = gallery.findChildren<QAbstractButton *>("momentTile");
            QCOMPARE(tiles.size(), count);
            for (auto *tile: tiles)
                QVERIFY(gallery.rect().contains(tile->geometry()));
            if (count == 1)
            {
                QCOMPARE(tiles[0]->size(), QSize(480, 360));
                QTest::mouseClick(tiles[0], Qt::LeftButton);
                QPointer<Markdown::Lightbox> box = window.findChild<Markdown::Lightbox *>();
                QVERIFY(box && box->isVisible());
                QTest::keyClick(box, Qt::Key_Escape);
                QTRY_VERIFY(!box);
                continue;
            }
            QVERIFY(tiles[1]->x() > tiles[0]->geometry().right());
            if (count == 3)
            {
                QCOMPARE(tiles[1]->x(), tiles[2]->x());
                QCOMPARE(tiles[0]->geometry().bottom(), tiles[2]->geometry().bottom());
                QVERIFY(tiles[0]->width() > tiles[1]->width());
            }
            else
            {
                QCOMPARE(tiles[0]->width(), tiles[0]->height());
                if (count == 4)
                    QVERIFY(tiles[2]->y() > tiles[0]->geometry().bottom());
            }
        }
    }

    void momentViewer()
    {
        const auto thumb = imageUrl({24, 24}, Qt::gray);
        QVector<Home::Photo> images;
        for (int i = 0; i < 7; ++i)
        {
            const QSize size = i % 2 ? QSize(80, 40) : QSize(40, 80);
            images.append({imageUrl(size, QColor::fromHsv(i * 40, 255, 255)), thumb, QString::number(i), size});
        }
        QSignalSpy ready(&AppResources::instance(), &AppResources::imageReady);
        QWidget window;
        window.resize(700, 640);
        MomentGallery gallery(images, MarkdownHost::style(ResponsiveLayout::forWidth(1200)), &window);
        gallery.resize(640, 1);
        window.show();
        const auto tiles = gallery.findChildren<QAbstractButton *>("momentTile");
        QCOMPARE(tiles.size(), 6);
        QTRY_COMPARE(ready.size(), 6);
        for (const auto &args: ready)
        {
            QCOMPARE(args.at(1).toUrl(), QUrl(thumb));
            QVERIFY(!args.at(2).value<QImage>().isNull());
        }
        QTest::keyClick(tiles[1], Qt::Key_Return);
        auto *stage = gallery.findChild<QAbstractButton *>("momentStage");
        auto *prev = gallery.findChild<QAbstractButton *>("momentPrevious");
        auto *next = gallery.findChild<QAbstractButton *>("momentNext");
        const auto thumbs = gallery.findChildren<QAbstractButton *>("momentThumb");
        QVERIFY(stage && stage->isVisible() && prev && next);
        QCOMPARE(thumbs.size(), 7);
        QCOMPARE(window.focusWidget(), &gallery);
        QVERIFY(!window.findChild<Markdown::Lightbox *>());
        const auto frame = stage->geometry();
        const int height = gallery.height();
        QTest::keyClick(&gallery, Qt::Key_Home);
        QVERIFY(!prev->isEnabled() && next->isEnabled());
        QTest::keyClick(&gallery, Qt::Key_End);
        QVERIFY(prev->isEnabled() && !next->isEnabled());
        QCOMPARE(stage->geometry(), frame);
        QCOMPARE(gallery.height(), height);
        thumbs[1]->click();
        QTRY_VERIFY(std::any_of(ready.cbegin(), ready.cend(),
                                [&](const auto &args) { return args.at(1).toUrl() == QUrl(images[1].url); }));
        QCOMPARE(stage->geometry(), frame);
        QCOMPARE(gallery.height(), height);
        QTest::mouseClick(stage, Qt::LeftButton);
        QPointer<Markdown::Lightbox> box = window.findChild<Markdown::Lightbox *>();
        QVERIFY(box && box->isVisible());
        QCOMPARE(box->accessibleName(), "1");
        QSignalSpy requested(box, &Markdown::Lightbox::imageRequested);
        QTest::keyClick(box, Qt::Key_Right);
        QCOMPARE(box->accessibleName(), "2");
        // 浏览第三张只需原图本身，灯箱底栏复用已加载的网格缩略图。
        QTRY_VERIFY(std::any_of(ready.cbegin(), ready.cend(),
                                [&](const auto &args) { return args.at(1).toUrl() == QUrl(images[2].url); }));
        QCOMPARE(requested.size(), 1);
        QCOMPARE(QUrl(requested.first().first().toString()), QUrl(images[2].url));
        QVERIFY(std::none_of(ready.cbegin(), ready.cend(),
                             [&](const auto &args) { return args.at(1).toUrl() == QUrl(images[0].url); }));
        QTest::keyClick(box, Qt::Key_Escape);
        QTRY_VERIFY(!box);
        gallery.resize(240, height);
        QTest::keyClick(stage, Qt::Key_End);
        QVERIFY(thumbs.last()->isVisible() && gallery.rect().contains(thumbs.last()->geometry()));
        QTest::keyClick(&gallery, Qt::Key_Left);
        QVERIFY(next->isEnabled());
        QTest::keyClick(&gallery, Qt::Key_Right);
        QVERIFY(!next->isEnabled());
        QTest::keyClick(&gallery, Qt::Key_Escape);
        QVERIFY(stage->isHidden());
        QCOMPARE(window.focusWidget(), tiles[1]);
    }

    void albumDetails()
    {
        const QJsonObject photo{{"url", "photo.jpg"}, {"thumbnail", "thumb.webp"}, {"width", 90}, {"height", 60}};
        QJsonObject data{{"id", "trip"}, {"layout", "masonry"}, {"columns", 4}, {"photos", QJsonArray{photo}}};
        QVERIFY(!GalleryData::detail("other", data));
        const auto parsed = GalleryData::detail("trip", data);
        QVERIFY(parsed && parsed->masonry);
        QCOMPARE(parsed->columns, 4);
        QCOMPARE(parsed->photos.size(), 1);
        QCOMPARE(parsed->photos.first().thumbnail, "thumb.webp");
        QCOMPARE(parsed->photos.first().size, QSize(90, 60));
        data["protected"] = true;
        const auto locked = GalleryData::detail("trip", data);
        QVERIFY(locked && locked->album.isProtected && locked->photos.isEmpty());
        data["protected"] = false;
        data.remove("photos");
        QVERIFY(!GalleryData::detail("trip", data));
        data["photos"] = QJsonArray{};
        const auto empty = GalleryData::detail("trip", data);
        QVERIFY(empty && empty->photos.isEmpty());
    }

    void albumLinks()
    {
        Home::HomeData data;
        const QUrl base("https://example.org/blog/");
        const SiteLinks links(data);
        QCOMPARE(links.resolve(QUrl("/albums/"), base).kind, SiteLinks::Kind::Albums);
        // 详情可以直达未列入索引的相册。路径 ID 优先，保持大小写并保留列表筛选。
        for (const auto *link: {"/albums/Hidden_1-X/?album=other&q=C%2B%2B+%26+Qt&tag=C%2B%2B",
                                "?albums=1&album=Hidden_1-X&q=C%2B%2B+%26+Qt&tag=C%2B%2B"})
        {
            const auto target = links.resolve(QUrl(link), base);
            QCOMPARE(target.kind, SiteLinks::Kind::Albums);
            const QUrlQuery params(target.url);
            QCOMPARE(params.allQueryItemValues("album"), QStringList{"Hidden_1-X"});
            QCOMPARE(params.queryItemValue("q", QUrl::FullyDecoded), "C++ & Qt");
            QCOMPARE(params.queryItemValue("tag", QUrl::FullyDecoded), "C++");
        }
        for (const auto *link: {"/albums/a/b/", "/albums/_bad/", "/albums/a.json", "/albums/a%5Cb/",
                                "?albums=1&album=..%2Fsecret", "?albums=1&album=a%252Fb", "?albums=1&album="})
            QCOMPARE(links.resolve(QUrl(link), base).kind, SiteLinks::Kind::Ignore);
        QCOMPARE(links.resolve(QUrl("https://other.org/albums/a/"), base).kind, SiteLinks::Kind::External);
        data.albums.enabled = false;
        const SiteLinks disabled(data);
        for (const auto *link: {"/albums/", "/albums/a/", "?albums=1&album=a"})
            QCOMPARE(disabled.resolve(QUrl(link), base).kind, SiteLinks::Kind::Ignore);
    }

    void albums()
    {
        QWidget footer;
        TransitionStackedWidget pages;
        pages.addWidget(new QWidget(&pages));
        auto *page = new AlbumsPage(albumsData(), &footer, &pages);
        pages.addWidget(page);
        pages.resize(760, 1200);
        page->applyLayout(ResponsiveLayout::forWidth(1200));
        pages.show();
        page->navigate(QUrl("/albums/"));
        QTRY_VERIFY(button(page, "Orbit") && button(page, "巷口") && button(page, "随拍"));
        auto *search = page->findChild<QLineEdit *>("albumsSearch");
        auto *count = page->findChild<QLabel *>("albumsCount");
        auto *empty = page->findChild<QLabel *>("albumsEmpty");
        auto *street = button(page, "街景");
        auto *cpp = button(page, "C++");
        QVERIFY(search && count && empty && street && cpp);
        QCOMPARE(count->text(), "3 个相册");
        for (const auto *term: {"ORBIT", "orbit c++", "qt", "tokyo", "events"})
        {
            search->selectAll();
            QTest::keyClicks(search, term);
            QTRY_VERIFY(button(page, "Orbit") && !button(page, "巷口") && count->text() == "1 个相册");
        }
        street->click();
        QTRY_VERIFY(empty->isVisible() && !button(page, "Orbit"));
        QCOMPARE(empty->text(), "没有符合条件的相册");
        street->click();
        QVERIFY(!QUrlQuery(page->location()).hasQueryItem("tag"));

        const SiteLinks links(Home::HomeData{});
        const QUrl base("https://example.org/blog/");
        page->navigate(links.resolve(QUrl("?albums=1&q=C%2B%2B+%26+Qt&tag=C%2B%2B&page=2"), base).url);
        QTRY_VERIFY(cpp->isChecked() && search->text() == "C++ & Qt" && !empty->isVisible());
        auto *card = button(page, "Orbit");
        QVERIFY(card);
        QSignalSpy opened(page, &AlbumsPage::linkRequested);
        QTest::keyClick(card, Qt::Key_Return);
        QCOMPARE(opened.size(), 1);
        const auto target = links.resolve(opened.first().first().toUrl(), base);
        QCOMPARE(target.kind, SiteLinks::Kind::Albums);
        const QUrlQuery params(target.url);
        QCOMPARE(params.queryItemValue("album"), "Qt_6-8");
        QCOMPARE(params.queryItemValue("q", QUrl::FullyDecoded), "C++ & Qt");
        QCOMPARE(params.queryItemValue("tag", QUrl::FullyDecoded), "C++");
        QVERIFY(!params.hasQueryItem("page"));
        page->navigate(QUrl("/albums/?tag=unknown"));
        QTRY_VERIFY(!cpp->isChecked() && search->text().isEmpty() && count->text() == "3 个相册");
    }

    void albumsLayout()
    {
        QWidget footer;
        TransitionStackedWidget pages;
        pages.addWidget(new QWidget(&pages));
        auto *page = new AlbumsPage(albumsData(), &footer, &pages);
        pages.addWidget(page);
        pages.resize(760, 2200);
        page->applyLayout(ResponsiveLayout::forWidth(1200));
        pages.show();
        page->navigate(QUrl("/albums/"));
        for (int width: {1200, 1199, 640, 639, 320, 1200})
        {
            pages.resize(qMin(width, 760), 2200);
            page->applyLayout(ResponsiveLayout::forWidth(width));
            const auto cards = page->findChildren<QAbstractButton *>("albumCard");
            QCOMPARE(cards.size(), 3);
            // 跨过字号断点时，Qt 在下一轮事件循环显示新面板并分配实际宽度。
            QTRY_VERIFY(cards.first()->isVisible() && cards.first()->parentWidget()->width() > pages.width() / 2);
            const int columns = width >= 1200 ? 3 : width >= 640 ? 2 : 1;
            QTRY_COMPARE(
                std::count_if(cards.begin(), cards.end(), [&](auto *card) { return card->y() == cards.first()->y(); }),
                columns);
            QCOMPARE(pages.width(), qMin(width, 760));
            for (auto *card: cards)
            {
                QVERIFY(card->isVisible());
                QVERIFY(pages.rect().contains(QRect(card->mapTo(&pages, QPoint()), card->size())));
                for (auto *other: cards)
                    if (other != card)
                        QVERIFY(!card->geometry().intersects(other->geometry()));
            }
        }
        auto *blank = new AlbumsPage({}, &footer, &pages);
        pages.addWidget(blank);
        blank->applyLayout(ResponsiveLayout::forWidth(320));
        blank->navigate(QUrl("/albums/"));
        QTRY_COMPARE(pages.currentWidget(), blank);
        auto *empty = blank->findChild<QLabel *>("albumsEmpty");
        auto *search = blank->findChild<QLineEdit *>("albumsSearch");
        QVERIFY(empty && empty->isVisible());
        QVERIFY(!search || !search->isVisible());
    }

    void albumGallery()
    {
        const auto thumb = imageUrl({18, 18}, Qt::gray);
        const QVector<Home::Photo> photos{{imageUrl({80, 40}, Qt::red), thumb, "横图", {80, 40}},
                                                {imageUrl({40, 80}, Qt::green), thumb, "竖图", {40, 80}},
                                                {imageUrl({40, 40}, Qt::blue), thumb, "方图", {40, 40}}};
        QWidget window;
        window.resize(720, 640);
        window.show();
        for (int viewport: {480, 479})
        {
            AlbumGallery grid(photos, false, 3, ResponsiveLayout::forWidth(viewport), &window);
            grid.resize(420, 1);
            grid.show();
            const auto tiles = grid.findChildren<QAbstractButton *>("albumPhoto");
            QCOMPARE(tiles.size(), 3);
            QVERIFY(tiles.first()->accessibleName().contains("横图"));
            QCOMPARE(tiles[0]->size(), tiles[1]->size());
            QVERIFY(tiles[1]->x() > tiles[0]->geometry().right());
            if (viewport == 480)
                QVERIFY(tiles[2]->x() > tiles[1]->geometry().right());
            else
                QVERIFY(tiles[2]->y() > tiles[0]->geometry().bottom());
            for (auto *tile: tiles)
                QVERIFY(grid.rect().contains(tile->geometry()));
        }

        // 两列瀑布流按图片方向排列，灯箱顺序与可见顺序一致。
        QSignalSpy ready(&AppResources::instance(), &AppResources::imageReady);
        AlbumGallery gallery(photos, true, 3, ResponsiveLayout::forWidth(1200), &window);
        gallery.resize(500, 1);
        gallery.show();
        const auto tiles = gallery.findChildren<QAbstractButton *>("albumPhoto");
        QCOMPARE(tiles.size(), 3);
        QCOMPARE(tiles[0]->height(), tiles[0]->width() * 2);
        QCOMPARE(tiles[1]->height(), tiles[1]->width());
        QCOMPARE(tiles[2]->height() * 2, tiles[2]->width());
        QVERIFY(tiles[1]->x() > tiles[0]->geometry().right());
        QCOMPARE(tiles[2]->x(), tiles[1]->x());
        QVERIFY(tiles[2]->y() > tiles[1]->geometry().bottom());
        QTRY_COMPARE(ready.size(), 3);
        for (const auto &args: ready)
            QCOMPARE(args.at(1).toUrl(), QUrl(thumb));
        QTest::keyClick(tiles[0], Qt::Key_Return);
        QPointer<Markdown::Lightbox> box = window.findChild<Markdown::Lightbox *>();
        QVERIFY(box && box->isVisible());
        QCOMPARE(box->accessibleName(), "竖图");
        QSignalSpy requested(box, &Markdown::Lightbox::imageRequested);
        QTest::keyClick(box, Qt::Key_Right);
        QCOMPARE(box->accessibleName(), "方图");
        QCOMPARE(requested.size(), 1);
        QCOMPARE(QUrl(requested.first().first().toString()), QUrl(photos[2].url));
        gallery.hide();
        QTRY_VERIFY(!box);
        gallery.resize(400, 1);
        gallery.show();
        for (int i = 1; i < tiles.size(); ++i)
            QVERIFY(tiles[i]->y() > tiles[i - 1]->geometry().bottom());
        QCOMPARE(gallery.height(), tiles.last()->geometry().bottom() + 1);
    }

    void animeLinks()
    {
        Home::HomeData data;
        const SiteLinks links(data);
        const QUrl base("https://example.org/blog/");
        const auto target = links.resolve(QUrl("/anime/?status=onHold"), base);
        QCOMPARE(target.kind, SiteLinks::Kind::Anime);
        QCOMPARE(target.url, QUrl("https://example.org/blog/anime/?status=onHold"));
        QCOMPARE(links.resolve(QUrl("https://other.org/blog/anime/"), base).kind, SiteLinks::Kind::External);
        QCOMPARE(links.resolve(QUrl("https://example.org/anime/"), base).kind, SiteLinks::Kind::External);
        data.anime.enabled = false;
        const SiteLinks disabled(data);
        QCOMPARE(disabled.resolve(QUrl("/anime/"), base).kind, SiteLinks::Kind::Ignore);
        QCOMPARE(disabled.resolve(QUrl("?anime=1"), base).kind, SiteLinks::Kind::Ignore);
    }

    void anime()
    {
        auto data = animeData();
        data.pageSize = 2;
        QWidget footer;
        TransitionStackedWidget pages;
        pages.addWidget(new QWidget(&pages));
        auto *page = new AnimePage(data, &footer, &pages);
        pages.addWidget(page);
        pages.resize(760, 1000);
        page->applyLayout(ResponsiveLayout::forWidth(1200));
        pages.show();
        page->navigate(QUrl("/anime/"));
        auto visible = [page](const QString &title) -> AnimeCard * {
            for (auto *card: page->findChildren<AnimeCard *>())
                if (card->isVisible() && card->accessibleName() == title)
                    return card;
            return nullptr;
        };
        QTRY_VERIFY(visible("Series 1") && visible("Orbit"));
        auto *first = visible("Series 1");
        auto *second = visible("Orbit");
        QVERIFY(!first->accessibleDescription().contains("12/12"));
        QVERIFY(second->accessibleDescription().contains("8/12"));
        auto *link = first->findChild<QAbstractButton *>("animeCover");
        auto *plain = second->findChild<QAbstractButton *>("animeCover");
        QVERIFY(link && link->isEnabled() && plain && !plain->isEnabled());
        QSignalSpy opened(page, &AnimePage::linkRequested);
        plain->click();
        QCOMPARE(opened.size(), 0);
        QTest::keyClick(link, Qt::Key_Return);
        QCOMPARE(opened.size(), 1);
        QCOMPARE(opened.first().first().toUrl(), data.items.first().url);

        auto *pager = page->findChild<Pagination *>();
        auto *search = page->findChild<QLineEdit *>("animeSearch");
        auto *empty = page->findChild<QLabel *>("animeEmpty");
        QVERIFY(pager && pager->isVisible() && search && empty);
        QCOMPARE(pager->totalPages(), 3);
        auto *next = pager->findChild<QAbstractButton *>("nextPage");
        QVERIFY(next && next->isEnabled());
        next->click();
        QTRY_VERIFY(visible("Series 3") && visible("Series 4") && !visible("Orbit"));
        QCOMPARE(QUrlQuery(page->location()).queryItemValue("page"), "2");
        for (const auto *term: {"ORBIT", "C++", "2024", "moon", "sci-fi"})
        {
            search->selectAll();
            QTest::keyClicks(search, term);
            QTRY_VERIFY(visible("Orbit") && !visible("Series 1") && !visible("Series 3"));
        }
        QCOMPARE(pager->currentPage(), 1);
        QVERIFY(!pager->isVisible());
        auto *done = button(page, "看完");
        auto *watching = button(page, "在看");
        QVERIFY(done && watching && button(page, "想看") && button(page, "搁置") && button(page, "弃番"));
        const int width = done->width();
        QTest::keyClick(done, Qt::Key_Space);
        QTRY_VERIFY(done->isChecked() && empty->isVisible() && !visible("Orbit"));
        QCOMPARE(done->width(), width);
        QCOMPARE(QUrlQuery(page->location()).queryItemValue("status"), "completed");
        watching->click();
        QTRY_VERIFY(visible("Orbit") && !done->isChecked() && !empty->isVisible());
        watching->click();
        QVERIFY(!QUrlQuery(page->location()).hasQueryItem("status"));

        const SiteLinks links(Home::HomeData{});
        const QUrl base("https://example.org/blog/");
        const auto deep = links.resolve(QUrl("?anime=1&status=watching&q=C%2B%2B+%26+Qt&page=99"), base);
        QCOMPARE(deep.kind, SiteLinks::Kind::Anime);
        page->navigate(deep.url);
        QTRY_VERIFY(visible("Orbit") && watching->isChecked());
        QCOMPARE(search->text(), "C++ & Qt");
        const QUrlQuery restored(links.resolve(page->location(), base).url);
        QCOMPARE(restored.queryItemValue("q", QUrl::FullyDecoded), "C++ & Qt");
        QCOMPARE(restored.queryItemValue("status"), "watching");
        QVERIFY(!restored.hasQueryItem("page") && !restored.hasQueryItem("tag"));
        page->navigate(QUrl("/anime/?status=unknown"));
        QTRY_VERIFY(empty->isVisible() && !pager->isVisible());
    }

    void animeEmptyAndSingleStatus()
    {
        auto data = animeData();
        QWidget footer;
        TransitionStackedWidget pages;
        pages.addWidget(new QWidget(&pages));
        pages.resize(600, 900);
        pages.show();
        for (int count: {1, 0})
        {
            data.tags.resize(count);
            data.items.resize(count);
            auto *page = new AnimePage(data, &footer, &pages);
            pages.addWidget(page);
            page->applyLayout(ResponsiveLayout::forWidth(640));
            page->navigate(QUrl("/anime/"));
            QTRY_COMPARE(pages.currentWidget(), page);
            auto *search = page->findChild<QLineEdit *>("animeSearch");
            auto *empty = page->findChild<QLabel *>("animeEmpty");
            QCOMPARE(bool(search && search->isVisible()), count > 0);
            QCOMPARE(bool(empty && empty->isVisible()), count == 0);
            QVERIFY(!button(page, "看完"));
            QCOMPARE(page->findChildren<AnimeCard *>().size(), count);
        }
    }

    void animeProgress()
    {
        QWidget viewport;
        AnimeCard card(animeData().items[1], 16, &viewport);
        viewport.resize(280, card.heightForWidth(280));
        card.resize(viewport.size());
        viewport.show();
        auto *wave = card.findChild<QAbstractAnimation *>(Qt::FindDirectChildrenOnly);
        QVERIFY(wave);
        const auto frame = [&] { return card.grab().toImage(); };
        const auto initial = frame();
        QVERIFY(wave->state() != QAbstractAnimation::Running);
        auto &settings = DisplaySettings::instance();
        auto options = settings.options();
        options.reduceMotion = false;
        settings.apply(options);
        QTRY_COMPARE(wave->state(), QAbstractAnimation::Running);
        QTRY_VERIFY(frame() != initial);

        // 一个周期后必须无缝回到原图，两个布局都要有实际的像素变化。
        for (bool list: {false, true})
        {
            card.setListMode(list);
            wave->setCurrentTime(0);
            const auto first = frame();
            wave->setCurrentTime(250);
            QVERIFY(frame() != first);
            wave->setCurrentTime(1000);
            QCOMPARE(frame(), first);
        }
        card.move(0, 1 - card.height());
        QTRY_COMPARE(wave->state(), QAbstractAnimation::Paused);
        card.move(0, 0);
        QTRY_COMPARE(wave->state(), QAbstractAnimation::Running);
        card.hide();
        QCOMPARE(wave->state(), QAbstractAnimation::Paused);
        card.show();
        QTRY_COMPARE(wave->state(), QAbstractAnimation::Running);
        for (int watched: {10, 95})
        {
            auto item = animeData().items[1];
            item.watched = watched;
            item.total = 100;
            AnimeCard edge(item, 16, &viewport);
            edge.resize(viewport.size());
            edge.show();
            edge.grab();
            auto *motion = edge.findChild<QAbstractAnimation *>(Qt::FindDirectChildrenOnly);
            QVERIFY(!motion || motion->state() != QAbstractAnimation::Running);
        }
        settings.reset();
        QCOMPARE(wave->state(), QAbstractAnimation::Paused);
        const auto still = frame();
        QTest::qWait(60);
        QCOMPARE(frame(), still);
    }

    void animeLayout()
    {
        QWidget footer;
        TransitionStackedWidget pages;
        pages.addWidget(new QWidget(&pages));
        auto *page = new AnimePage(animeData(), &footer, &pages);
        pages.addWidget(page);
        pages.resize(800, 2200);
        page->applyLayout(ResponsiveLayout::forWidth(1440));
        pages.show();
        page->navigate(QUrl("/anime/"));
        auto columns = [page] {
            const auto cards = page->findChildren<AnimeCard *>();
            return std::count_if(cards.begin(), cards.end(),
                                 [&](auto *card) { return card->isVisible() && card->y() == cards.first()->y(); });
        };
        QTRY_COMPARE(columns(), 4);
        auto *list = page->findChild<QAbstractButton *>("animeListMode");
        QVERIFY(list && list->isVisible());
        const auto initial = DisplaySettings::instance().options().grid;
        list->click();
        QTRY_COMPARE(columns(), 2);
        QVERIFY(list->isChecked());
        QCOMPARE(DisplaySettings::instance().options().grid, initial);
        page->applyLayout(ResponsiveLayout::forWidth(1407));
        QTRY_COMPARE(columns(), 1);
        // 切换窄屏时重建控件，仍然保留番剧页独立的列表偏好。
        pages.resize(320, 2200);
        page->applyLayout(ResponsiveLayout::forWidth(320));
        QTRY_COMPARE(columns(), 1);
        auto *grid = page->findChild<QAbstractButton *>("animeGridMode");
        QVERIFY(grid && grid->isVisible());
        grid->click();
        QTRY_COMPARE(columns(), 2);
        QVERIFY(grid->isChecked());
        QCOMPARE(pages.width(), 320);
        for (auto *widget: page->findChildren<QWidget *>())
            if (widget->isVisible() && (qobject_cast<AnimeCard *>(widget) || qobject_cast<QAbstractButton *>(widget)))
                QVERIFY(pages.rect().contains(QRect(widget->mapTo(&pages, QPoint()), widget->size())));
        // 番剧网格使用参考页 640px 断点，不能沿用横幅的 480px 断点。
        pages.resize(639, 2200);
        page->applyLayout(ResponsiveLayout::forWidth(639));
        QTRY_COMPARE(columns(), 2);
        pages.resize(640, 2200);
        page->applyLayout(ResponsiveLayout::forWidth(640));
        QTRY_COMPARE(columns(), 3);
        page->applyLayout(ResponsiveLayout::forWidth(1024));
        QTRY_COMPARE(columns(), 4);
    }

    void compassLinks()
    {
        Home::HomeData data;
        const QUrl base("https://example.org/blog/");
        const SiteLinks links(data);
        const auto target = links.resolve(QUrl("/compass/?group=dev"), base);
        QCOMPARE(target.kind, SiteLinks::Kind::Compass);
        QCOMPARE(target.url, QUrl("https://example.org/blog/compass/?group=dev"));
        QCOMPARE(links.resolve(QUrl("https://other.org/blog/compass/"), base).kind, SiteLinks::Kind::External);
        data.compass.enabled = false;
        const SiteLinks disabled(data);
        QCOMPARE(disabled.resolve(QUrl("/compass/"), base).kind, SiteLinks::Kind::Ignore);
        QCOMPARE(disabled.resolve(QUrl("?compass=1"), base).kind, SiteLinks::Kind::Ignore);
        QCOMPARE(disabled.resolve(QUrl("/anime/"), base).kind, SiteLinks::Kind::Anime);
    }

    void compass()
    {
        const auto data = compassData();
        QWidget footer;
        TransitionStackedWidget pages;
        pages.addWidget(new QWidget(&pages));
        auto *page = new CompassPage(data, &footer, &pages);
        pages.addWidget(page);
        pages.resize(760, 1000);
        page->applyLayout(ResponsiveLayout::forWidth(1200));
        pages.show();
        page->navigate(QUrl("/compass/"));
        auto tile = [page](const QString &label) -> QAbstractButton * {
            for (auto *entry: page->findChildren<QAbstractButton *>("compassTile"))
                if (entry->isVisible() && entry->accessibleName() == label)
                    return entry;
            return nullptr;
        };
        QTRY_VERIFY(tile("Orbit") && tile("Color"));
        auto *search = page->findChild<QLineEdit *>("compassSearch");
        auto *count = page->findChild<QLabel *>("compassCount");
        auto *empty = page->findChild<QLabel *>("compassEmpty");
        auto *dev = button(page, "开发");
        auto *art = button(page, "设计");
        QVERIFY(search && count && empty && dev && art);
        QCOMPARE(count->text(), "4 个站点");
        QSignalSpy opened(page, &CompassPage::linkRequested);
        QTest::mouseClick(tile("Orbit"), Qt::LeftButton);
        QTest::keyClick(tile("Color"), Qt::Key_Return);
        QCOMPARE(opened.size(), 2);
        QCOMPARE(opened[0].first().toUrl(), data.groups[0].entries[0].url);
        QCOMPARE(opened[1].first().toUrl(), data.groups[1].entries[0].url);

        for (const auto *term: {"ORBIT", "orbit c++", "C++", "www.guide"})
        {
            search->selectAll();
            QTest::keyClicks(search, term);
            QTRY_VERIFY(tile("Orbit") && !tile("Color") && count->text() == "1 个站点");
        }
        art->click();
        QTRY_VERIFY(empty->isVisible() && !tile("Orbit"));
        QCOMPARE(empty->text(), "没有符合条件的站点");
        QCOMPARE(QUrlQuery(page->location()).queryItemValue("group"), "art");
        dev->click();
        QTRY_VERIFY(tile("Orbit") && !art->isChecked() && !empty->isVisible());
        dev->click();
        QVERIFY(!QUrlQuery(page->location()).hasQueryItem("group"));

        const SiteLinks links(Home::HomeData{});
        const QUrl base("https://example.org/blog/");
        const auto deep = links.resolve(QUrl("?compass=1&group=dev&q=C%2B%2B+%26+Qt&page=2"), base);
        QCOMPARE(deep.kind, SiteLinks::Kind::Compass);
        page->navigate(deep.url);
        QTRY_VERIFY(dev->isChecked() && tile("Orbit") && search->text() == "C++ & Qt");
        const QUrlQuery restored(links.resolve(page->location(), base).url);
        QCOMPARE(restored.queryItemValue("group"), "dev");
        QCOMPARE(restored.queryItemValue("q", QUrl::FullyDecoded), "C++ & Qt");
        QVERIFY(!restored.hasQueryItem("page"));
        page->navigate(QUrl("/compass/?group=unknown"));
        QTRY_VERIFY(empty->isVisible() && count->text() == "0 个站点");
    }

    void compassLayout()
    {
        auto data = compassData();
        data.groups.resize(1);
        QWidget footer;
        TransitionStackedWidget pages;
        pages.addWidget(new QWidget(&pages));
        auto *page = new CompassPage(data, &footer, &pages);
        pages.addWidget(page);
        pages.resize(640, 1500);
        page->applyLayout(ResponsiveLayout::forWidth(640));
        pages.show();
        page->navigate(QUrl("/compass/"));
        for (int width: {640, 639, 320})
        {
            pages.resize(width, 1500);
            page->applyLayout(ResponsiveLayout::forWidth(width));
            const auto tiles = page->findChildren<QAbstractButton *>("compassTile");
            QCOMPARE(tiles.size(), 3);
            QVERIFY(!button(page, "开发"));
            QTRY_VERIFY(tiles[1]->x() > tiles[0]->geometry().right());
            if (width == 640)
                QTRY_VERIFY(tiles[2]->x() > tiles[1]->geometry().right());
            else
                QTRY_VERIFY(tiles[2]->y() > tiles[0]->geometry().bottom());
            QCOMPARE(pages.width(), width);
            for (auto *entry: tiles)
                QVERIFY(pages.rect().contains(QRect(entry->mapTo(&pages, QPoint()), entry->size())));
        }
        auto *blank = new CompassPage({}, &footer, &pages);
        pages.addWidget(blank);
        blank->applyLayout(ResponsiveLayout::forWidth(320));
        blank->navigate(QUrl("/compass/"));
        QTRY_COMPARE(pages.currentWidget(), blank);
        auto *empty = blank->findChild<QLabel *>("compassEmpty");
        auto *search = blank->findChild<QLineEdit *>("compassSearch");
        QVERIFY(empty && empty->isVisible() && empty->text() == "暂无数据");
        QVERIFY(!search || !search->isVisible());
    }

    void navigationSubmenu_data()
    {
        QTest::addColumn<int>("height");
        QTest::addColumn<int>("rows");
        QTest::newRow("desktop") << 900 << 7;
        QTest::newRow("short") << 260 << 4;
    }

    void navigationSubmenu()
    {
        QFETCH(int, height);
        QFETCH(int, rows);
        QWidget viewport;
        viewport.resize(1320, height);
        const auto data = navigationData();
        TopBar bar(data, &viewport);
        bar.setActiveLink(QUrl("/projects/"));
        bar.applyLayout(ResponsiveLayout::forWidth(viewport.width()));
        viewport.show();
        QVERIFY(QTest::qWaitForWindowActive(&viewport));
        auto *trigger = button(&bar, "更多");
        QVERIFY(trigger);
        trigger->click();
        QVERIFY(trigger->isChecked());
        auto *panel = viewport.findChild<QWidget *>("topBarPanel");
        QVERIFY(panel && panel->isVisible());
        QVERIFY(!panel->findChild<QAbstractScrollArea *>());
        QVERIFY(viewport.rect().contains(panel->geometry()));
        QCOMPARE(panel->pos(), trigger->geometry().bottomLeft() + QPoint(0, 5));
        QCOMPARE(panel->height(), rows * 44 + 16);
        const auto &links = data.links.last().children;
        if (rows == links.size())
            QCOMPARE(panel->width(), 192);
        for (int i = 0; i < links.size(); ++i)
        {
            auto *item = button(panel, links[i].label);
            QVERIFY(item);
            QVERIFY(panel->rect().contains(item->geometry()));
            QCOMPARE(item->height(), 44);
            QCOMPARE(item->y(), 8 + i % rows * 44);
            if (rows == links.size())
                QCOMPARE(item->geometry().right(), panel->rect().right() - 8);
        }
        QTest::keyClick(trigger, Qt::Key_End);
        QCOMPARE(QApplication::focusWidget(), button(panel, "GitHub"));
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
        QVERIFY(!trigger->isChecked());
        QVERIFY(!panel->isVisible());
    }

    void drawerOverlaysScrollBar()
    {
        QWidget viewport;
        viewport.resize(390, 375);
        TopBar bar(navigationData(), &viewport);
        bar.applyLayout(ResponsiveLayout::forWidth(viewport.width()));
        viewport.show();
        QVERIFY(QTest::qWaitForWindowActive(&viewport));
        auto *trigger = button(&bar, "菜单");
        QVERIFY(trigger);
        trigger->click();
        auto *drawer = viewport.findChild<NavigationDrawer *>();
        QVERIFY(drawer);
        auto *area = drawer->findChild<QScrollArea *>();
        auto *close = button(drawer, "关闭导航");
        auto *more = button(drawer, "更多");
        QVERIFY(area && close && more);
        more->click();
        auto *scroll = area->verticalScrollBar();
        QTRY_VERIFY(scroll->isVisible() && scroll->maximum() > 0);
        QCOMPARE(area->viewport()->width(), drawer->width());
        QCOMPARE(area->widget()->width(), drawer->width());
        QCOMPARE(close->mapTo(drawer, QPoint(close->width(), 0)).x(), drawer->width() - 8);
        QCOMPARE(scroll->mapTo(drawer, QPoint(scroll->width(), 0)).x(), drawer->width());
        QCOMPARE(scroll->mapTo(drawer, QPoint()).x(), drawer->width() - 8);
        scroll->setValue(scroll->maximum());
        auto *last = button(drawer, "GitHub");
        QVERIFY(last);
        QVERIFY(area->viewport()->rect().contains(QRect(last->mapTo(area->viewport(), QPoint()), last->size())));
    }

    void panel_data()
    {
        QTest::addColumn<QSize>("size");
        QTest::newRow("desktop") << QSize(1440, 900);
        QTest::newRow("tablet") << QSize(640, 540);
        QTest::newRow("mobile") << QSize(390, 844);
        QTest::newRow("short") << QSize(320, 600);
    }

    void panel()
    {
        QFETCH(QSize, size);
        QWidget viewport;
        viewport.resize(size);
        Home::TopBar data;
        data.title = "Shirone";
        data.settings = "显示设置";
        data.theme = "主题";
        TopBar bar(data, &viewport);
        bar.applyLayout(ResponsiveLayout::forWidth(size.width()));
        viewport.show();
        QVERIFY(QTest::qWaitForWindowActive(&viewport));
        auto *trigger = button(&bar, "显示设置");
        QVERIFY(trigger);
        QTest::mouseClick(trigger, Qt::LeftButton);
        auto *panel = viewport.findChild<DisplayPanel *>();
        QVERIFY(panel && panel->isVisible());
        QTRY_VERIFY(panel->hasFocus());
        QVERIFY(viewport.rect().contains(panel->geometry()));
        const bool sheet = size.width() < 640;
        QCOMPARE(panel->sheet(), sheet);
        if (sheet)
        {
            QCOMPARE(panel->width(), size.width());
            QCOMPARE(panel->geometry().bottom(), viewport.rect().bottom());
        }
        else
            QVERIFY(panel->y() >= bar.height());

        auto *reset = button(panel, "恢复默认");
        auto *color = button(panel, "配色");
        auto *hue = slider(panel, "主题色");
        QVERIFY(reset && !reset->isEnabled() && color && hue);
        auto &settings = DisplaySettings::instance();
        QTest::keyClick(hue, Qt::Key_Left);
        QCOMPARE(settings.options().hue, settings.defaults().hue - 1);
        QTest::mouseDClick(hue, Qt::LeftButton);
        QCOMPARE(settings.options().hue, settings.defaults().hue);
        QTest::keyClick(color, Qt::Key_Right);
        QCOMPARE(panel->tab(), 1);
        auto *texture = button(panel, "流光等高线");
        QVERIFY(texture);
        texture->click();
        QCOMPARE(settings.options().texture, "topography");
        auto *scale = slider(panel, "纹理尺寸");
        auto *opacity = slider(panel, "纹理浓度");
        QVERIFY(scale && opacity);
        QTest::keyClick(scale, Qt::Key_End);
        QCOMPARE(settings.options().textureScale, 8.);
        QTest::mouseDClick(scale, Qt::LeftButton);
        QCOMPARE(settings.options().textureScale, 1.3);
        QTest::keyClick(opacity, Qt::Key_Home);
        QCOMPARE(settings.options().textureOpacity, .05);
        QTest::keyClick(opacity, Qt::Key_End);
        QCOMPARE(settings.options().textureOpacity, .25);
        auto *none = button(panel, "无纹理");
        QVERIFY(none);
        none->click();
        QVERIFY(!scale->isVisible() && !opacity->isVisible());
        auto *layout = button(panel, "布局");
        QVERIFY(layout);
        layout->click();
        auto *grid = button(panel, "网格");
        QVERIFY(grid);
        grid->click();
        QVERIFY(settings.options().grid && reset->isEnabled());
        reset->click();
        QVERIFY(panel->confirmation());
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
        QVERIFY(!panel->confirmation() && settings.modified() && panel->isVisible());
        reset->click();
        QVERIFY(panel->confirmation());
        auto *confirm = button(panel->confirmation(), "重置");
        QVERIFY(confirm);
        confirm->click();
        QVERIFY(!settings.modified() && !reset->isEnabled());
        QTest::keyClick(panel, Qt::Key_Escape);
        QTRY_VERIFY(trigger->hasFocus());
    }

    void pager()
    {
        Pagination pager;
        pager.resize(680, 48);
        pager.setPage(-5, 12);
        QCOMPARE(pager.currentPage(), 1);
        auto *prev = pager.findChild<QAbstractButton *>("previousPage");
        auto *next = pager.findChild<QAbstractButton *>("nextPage");
        QVERIFY(prev && !prev->isEnabled() && next && next->isEnabled());
        QTRY_VERIFY(button(&pager, "1"));
        QSignalSpy requested(&pager, &Pagination::pageRequested);
        QTest::mouseClick(next, Qt::LeftButton);
        QCOMPARE(requested.count(), 1);
        QCOMPARE(requested.first().first().toInt(), 2);
        pager.resize(320, 48);
        QTRY_VERIFY(button(&pager, "1/12"));
        pager.setPage(55, 12);
        QCOMPARE(pager.currentPage(), 12);
        QVERIFY(prev->isEnabled() && !next->isEnabled());
        pager.setPage(1, 0);
        QCOMPARE(pager.totalPages(), 0);
        QVERIFY(pager.isHidden());
    }

    void texture()
    {
        QWidget page;
        page.resize(420, 330);
        PageTexture texture(&page);
        auto &settings = DisplaySettings::instance();
        const auto render = [&](QString preset, qreal scale) {
            auto options = settings.options();
            options.texture = preset;
            options.textureScale = scale;
            settings.apply(options);
            QImage image(page.size() * page.devicePixelRatioF(), QImage::Format_RGB32);
            image.setDevicePixelRatio(page.devicePixelRatioF());
            QPainter painter(&image);
            texture.paint(painter, page.rect());
            painter.end();
            return image;
        };
        const auto plain = render("none", 1);
        for (const auto &name: {"topography", "geometric", "cyber-dots", "starlight", "sakura"})
        {
            const auto small = render(name, .5);
            QVERIFY(small != plain);
            const auto large = render(name, 8);
            QVERIFY(small != large);
            QCOMPARE(render(name, .5), small);
        }
    }
};

QTEST_MAIN(DisplayTests)
#include "DisplayTests.moc"
