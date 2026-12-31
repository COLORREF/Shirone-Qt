#include "Core/AppResources/AppResources.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "Widgets/AnnouncementCard/AnnouncementCard.h"
#include "Widgets/ArchivePage/ArchivePage.h"
#include "Widgets/CardControls/CardFlow.h"
#include "Widgets/DisplayPanel/DisplayPanel.h"
#include "Widgets/FriendsPage/FriendsPage.h"
#include "Widgets/Markdown/Lightbox.h"
#include "Widgets/Markdown/View.h"
#include "Widgets/MomentsPage/MomentCard.h"
#include "Widgets/MomentsPage/MomentGallery.h"
#include "Widgets/MomentsPage/MomentsPage.h"
#include "Widgets/PageTexture/PageTexture.h"
#include "Widgets/Pagination/Pagination.h"
#include "Widgets/TopBar/TopBar.h"
#include "index/SiteLinks.h"

#include <QAbstractButton>
#include <QBuffer>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QSlider>
#include <QUrlQuery>
#include <QtTest>
#include <algorithm>

namespace
{
    QAbstractButton *button(QWidget *parent, const QString &label)
    {
        for (auto *item: parent->findChildren<QAbstractButton *>())
            if (item->text() == label && item->isVisible())
                return item;
        return nullptr;
    }

    QSlider *slider(DisplayPanel *panel, const QString &label)
    {
        for (auto *item: panel->findChildren<QSlider *>())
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
        auto *next = pager->findChild<QAbstractButton *>("nextPage");
        QVERIFY(next && next->isEnabled());
        next->click();
        QTRY_VERIFY(button(page, "Tools") && !button(page, "Mizuki"));
        QCOMPARE(QUrlQuery(page->location()).queryItemValue("page"), "2");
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

    void momentGrid()
    {
        const auto image = imageUrl({32, 32}, Qt::blue);
        for (int count: {1, 2, 3, 4})
        {
            QWidget window;
            window.resize(640, 640);
            MomentGallery gallery(QVector<Home::MomentImage>(count, {image, image, "图", {32, 32}}), 16, &window);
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
        QVector<Home::MomentImage> images;
        for (int i = 0; i < 7; ++i)
        {
            const QSize size = i % 2 ? QSize(80, 40) : QSize(40, 80);
            images.append({imageUrl(size, QColor::fromHsv(i * 40, 255, 255)), thumb, QString::number(i), size});
        }
        QSignalSpy ready(&AppResources::instance(), &AppResources::imageReady);
        QWidget window;
        window.resize(700, 640);
        MomentGallery gallery(images, 16, &window);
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
