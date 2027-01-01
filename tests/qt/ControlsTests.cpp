#include "Core/DisplaySettings/DisplaySettings.h"
#include "Core/Music/MusicPlayer.h"
#include "Widgets/CardControls/CardGrid.h"
#include "Widgets/CardControls/GridTile.h"
#include "Widgets/CardControls/SegmentedControl.h"
#include "Widgets/MusicPlayerCard/MusicPlayerCard.h"
#include "Widgets/Pagination/Pagination.h"
#include "Widgets/ShowcasePage/ShowcaseCard.h"
#include <QPixmap>
#include <QPointer>
#include <QSlider>
#include <QtTest>

class ControlsTests final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        DisplaySettings::instance().initialize(Home::DisplayOptions{});
    }

    void segments()
    {
        SegmentedControl control("分组", 16, {{"按年份"}, {"按分类"}, {"按标签"}}, 1, nullptr);
        control.resize(420, control.sizeHint().height());
        control.show();
        const auto buttons = control.findChildren<QAbstractButton *>();
        QCOMPARE(buttons.size(), 3);
        QVERIFY(buttons[1]->isChecked());
        QSignalSpy changes(&control, &SegmentedControl::currentChanged);
        QTest::keyClick(buttons[2], Qt::Key_Return);
        QVERIFY(buttons[2]->isChecked() && !buttons[1]->isChecked());
        buttons[2]->click();
        QCOMPARE(changes.size(), 1);
        QCOMPARE(changes.first().first().toInt(), 2);
        QTest::keyClick(buttons[0], Qt::Key_Space);
        QCOMPARE(changes.size(), 2);
        QCOMPARE(changes.last().first().toInt(), 0);
    }

    void unchangedPagination()
    {
        Pagination pager;
        QCOMPARE(pager.accessibleName(), "分页");
        pager.setPage(1, 0);
        QVERIFY(pager.isHidden());
        pager.resize(800, 48);
        pager.setPage(1, 4);
        QPointer<QAbstractButton> first = pager.findChild<QAbstractButton *>("page1");
        QVERIFY(first && first->isChecked());
        QSignalSpy requests(&pager, &Pagination::pageRequested);
        first->click();
        pager.setPage(-1, 4);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(first && first->isChecked());
        QCOMPARE(requests.size(), 0);
        auto *second = pager.findChild<QAbstractButton *>("page2");
        QVERIFY(second);
        second->click();
        QCOMPARE(requests.size(), 1);
        QCOMPARE(requests.first().first().toInt(), 2);
        QVERIFY(first->isChecked() && !second->isChecked());
    }

    void gridFilter()
    {
        struct Tile final : GridTile
        {
            using GridTile::GridTile;
            mutable int measures = 0;
            int paints = 0;
            int heightForWidth(int) const override
            {
                ++measures;
                return 48;
            }
            void paintContent(QPainter &) override
            {
                ++paints;
            }
        };
        QWidget host;
        CardGrid grid(&host, 8, [](int) { return 2; });
        grid.resize(208, 0);
        Tile first("A", 16, &grid), second("B", 16, &grid);
        grid.display({&first, &second});
        host.show();
        QTRY_COMPARE(second.geometry(), QRect(108, 0, 100, 48));
        const int measured = second.measures;
        grid.display({&first, &second});
        QCOMPARE(second.measures, measured);
        // 完成入场后移除第一张，第二张只移动位置，不能重新隐去等待入场。
        for (auto *motion: second.findChildren<QAbstractAnimation *>())
            motion->setCurrentTime(motion->duration());
        grid.display({&second});
        QVERIFY(first.isHidden());
        QCOMPARE(second.geometry(), QRect(0, 0, 100, 48));
        second.paints = 0;
        QVERIFY(!second.grab().isNull());
        QVERIFY(second.paints > 0);
        grid.display({});
        QVERIFY(second.isHidden());
        QCOMPARE(grid.height(), 0);
    }

    void projectActions()
    {
        Home::Project project;
        project.title = "Shirone";
        project.phase = "building";
        project.featured = true;
        project.technologies = {"Qt", "C++", "WebAssembly"};
        project.website = QUrl("https://example.org/");
        project.repository = QUrl("https://example.org/code");
        ShowcaseCard card(project, 16, nullptr);
        QCOMPARE(card.accessibleName(), project.title);
        QVERIFY(card.accessibleDescription().contains("构建中"));
        QVERIFY(!card.findChild<QAbstractButton *>("showcaseCover"));
        card.resize(480, card.heightForWidth(480));
        card.show();
        const auto buttons = card.findChildren<QAbstractButton *>();
        QCOMPARE(buttons.size(), 2);
        QCOMPARE(buttons[0]->text(), "访问项目");
        QCOMPARE(buttons[1]->text(), "查看源码");
        QCOMPARE(buttons[0]->y(), buttons[1]->y());
        QSignalSpy links(&card, &ShowcaseCard::linkRequested);
        QTest::keyClick(buttons[0], Qt::Key_Return);
        buttons[1]->click();
        QCOMPARE(links.size(), 2);
        QCOMPARE(links.first().first().toUrl(), project.website);
        QCOMPARE(links.last().first().toUrl(), project.repository);

        const int narrow = card.heightForWidth(160);
        QVERIFY(narrow > card.height());
        card.resize(160, narrow);
        QVERIFY(buttons[0]->geometry().bottom() < buttons[1]->y());
        QCOMPARE(buttons[0]->geometry().right(), buttons[1]->geometry().right());

        // 只测试封面的链接目标。卡片保持隐藏，不发起图片请求。
        project.coverUrl = "Images/cover.webp";
        ShowcaseCard withCover(project, 16, nullptr);
        auto *cover = withCover.findChild<QAbstractButton *>("showcaseCover");
        QVERIFY(cover && cover->isEnabled());
        QSignalSpy visits(&withCover, &ShowcaseCard::linkRequested);
        cover->click();
        QCOMPARE(visits.size(), 1);
        QCOMPARE(visits.first().first().toUrl(), project.website);
    }

    void deviceAndGameCards()
    {
        Home::Device device;
        device.name = "Laptop";
        device.status = "backup";
        device.specs = "Silver / 64GB / 2TB / 16 inch";
        device.link = QUrl("https://example.org/device");
        ShowcaseCard laptop(device, 14, nullptr);
        QVERIFY(laptop.accessibleDescription().contains("备用设备"));
        QVERIFY(laptop.heightForWidth(200) > laptop.heightForWidth(460));
        auto *details = laptop.findChild<QAbstractButton *>();
        QVERIFY(details);
        QCOMPARE(details->text(), "查看详情");
        QSignalSpy specs(&laptop, &ShowcaseCard::linkRequested);
        details->click();
        QCOMPARE(specs.size(), 1);
        QCOMPARE(specs.first().first().toUrl(), device.link);

        Home::Game game;
        game.name = "Demo";
        game.status = "completed";
        game.rating = 4.5;
        game.hours = 0;
        game.link = QUrl("https://example.org/game");
        ShowcaseCard card(game, 16, nullptr);
        QVERIFY(card.accessibleDescription().contains("已通关"));
        QVERIFY(card.accessibleDescription().contains("4.5"));
        QVERIFY(card.accessibleDescription().contains("0 小时"));
        card.resize(338, card.heightForWidth(338));
        card.show();
        auto *cover = card.findChild<QAbstractButton *>("showcaseCover");
        QVERIFY(cover && !cover->isEnabled());
        QCOMPARE(cover->size(), QSize(320, 180));
        const auto buttons = card.findChildren<QAbstractButton *>();
        QCOMPARE(buttons.size(), 2);
        auto *store = buttons.last();
        QCOMPARE(store->text(), "商店页面");
        const int before = store->mapTo(&card, QPoint()).y();
        card.resize(card.width(), card.height() + 54);
        QCOMPARE(store->mapTo(&card, QPoint()).y(), before + 54);
        QSignalSpy links(&card, &ShowcaseCard::linkRequested);
        QTest::keyClick(store, Qt::Key_Space);
        QCOMPARE(links.size(), 1);
        QCOMPARE(links.first().first().toUrl(), game.link);
    }

    void musicControls()
    {
        Home::Music music;
        music.enabled = true;
        music.defaultVolume = 0;
        music.defaultTrackId = "unknown";
        music.tracks = {{"legacy", "Legacy", {}, {}, 90},
                        {"known", "Known", {}, {}, 36, "assets/music/daybreak.mp3"},
                        {"unknown", "Unknown", {}, {}, -1, "assets/music/moonlit.mp3"}};
        MusicPlayerCard card(music);
        auto *player = card.findChild<MusicPlayer *>();
        const auto action = [&](const QString &name) -> QAbstractButton * {
            for (auto *item: card.findChildren<QAbstractButton *>())
                if (item->accessibleName() == name)
                    return item;
            return nullptr;
        };
        auto *play = action("播放");
        auto *mode = action("顺序播放");
        auto *mute = action("取消静音");
        QSlider *progress = nullptr;
        for (auto *slider: card.findChildren<QSlider *>())
            if (slider->accessibleName() == "播放进度")
                progress = slider;
        QVERIFY(player && play && mode && mute && progress);
        // 没有音源的旧条目不进歌单。时长未知的曲目可以播放，暂不能定位。
        QCOMPARE(player->tracks().size(), 2);
        QCOMPARE(player->index(), 1);
        QVERIFY(play->isEnabled() && !progress->isEnabled());
        QCOMPARE(player->mode(), MusicPlayer::Mode::Sequence);
        mode->click();
        QCOMPARE(player->mode(), MusicPlayer::Mode::RepeatOne);
        mode->click();
        QCOMPARE(player->mode(), MusicPlayer::Mode::Shuffle);
        mode->click();
        QCOMPARE(player->mode(), MusicPlayer::Mode::Sequence);
        player->setVolume(37);
        mute->click();
        QCOMPARE(player->volume(), 0);
        mute->click();
        QCOMPARE(player->volume(), 37);
        QCOMPARE(player->state(), MusicPlayer::State::Paused);
    }
};

QTEST_MAIN(ControlsTests)
#include "ControlsTests.moc"
