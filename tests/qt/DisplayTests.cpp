#include "Core/DisplaySettings/DisplaySettings.h"
#include "Widgets/AnnouncementCard/AnnouncementCard.h"
#include "Widgets/ArchivePage/ArchivePage.h"
#include "Widgets/CardControls/CardFlow.h"
#include "Widgets/DisplayPanel/DisplayPanel.h"
#include "Widgets/PageTexture/PageTexture.h"
#include "Widgets/Pagination/Pagination.h"
#include "Widgets/TopBar/TopBar.h"

#include <QAbstractButton>
#include <QPainter>
#include <QSlider>
#include <QtTest>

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
