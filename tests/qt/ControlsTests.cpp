#include "Core/DisplaySettings/DisplaySettings.h"
#include "Widgets/CardControls/CardGrid.h"
#include "Widgets/CardControls/GridTile.h"
#include "Widgets/CardControls/SegmentedControl.h"
#include "Widgets/MusicPlayerCard/MusicPlayerCard.h"
#include "Widgets/Pagination/Pagination.h"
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

    void previewDuration()
    {
        MusicPlayerCard card;
        QAbstractButton *play = nullptr;
        QSlider *progress = nullptr;
        for (auto *button: card.findChildren<QAbstractButton *>())
            if (button->accessibleName() == "播放")
                play = button;
        for (auto *slider: card.findChildren<QSlider *>())
            if (slider->accessibleName() == "播放进度")
                progress = slider;
        QVERIFY(play && progress);
        for (const int duration: {-1, 0})
        {
            card.setTrack({"Preview", "Artist", 60, {}});
            QVERIFY(play->isEnabled() && progress->isEnabled());
            play->click();
            QVERIFY(play->isChecked());
            card.setTrack({"Unknown", "Artist", duration, {}});
            QVERIFY(!play->isEnabled() && !progress->isEnabled());
            play->click();
            QVERIFY(!play->isChecked());
            QCOMPARE(play->accessibleName(), "播放");
        }
    }
};

QTEST_MAIN(ControlsTests)
#include "ControlsTests.moc"
