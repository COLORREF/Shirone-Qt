#include "CodeBlock.h"
#include "Diagram.h"
#include "Gallery.h"
#include "InlineText.h"
#include "Lightbox.h"
#include "NotePopup.h"
#include "OptionBar.h"
#include "Table.h"
#include "VideoCard.h"
#include "View.h"
#include "Core/AppResources/AppResources.h"
#include "Widgets/AlbumsPage/AlbumGallery.h"
#include "Widgets/MarkdownHost/MarkdownHost.h"
#include "Widgets/MarkdownHost/PhotoButton.h"
#include "Widgets/MomentsPage/MomentCard.h"
#include "Widgets/MomentsPage/MomentGallery.h"
#include "Widgets/MomentsPage/MomentsPage.h"
#include <QAbstractButton>
#include <QBuffer>
#include <QLineEdit>
#include <QMovie>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QtTest>

using namespace Markdown;

namespace
{
    Style mediaStyle()
    {
        Style s;
        s.reduceMotion = true;
        s.text = s.muted = s.onPrimaryContainer = Qt::white;
        s.lowest = s.high = Qt::black;
        s.primaryContainer = Qt::darkBlue;
        s.icon = [](QPainter &, Icon, const QRectF &, QColor) {};
        return s;
    }

    void click(QWidget *container, const QString &name)
    {
        for (auto *button: container->findChildren<QAbstractButton *>())
            if (button->isVisible() && button->accessibleName() == name)
            {
                QTest::mouseClick(button, Qt::LeftButton);
                return;
            }
        QFAIL(qPrintable(name));
    }

    QJsonObject photo(const QString &name)
    {
        return {{"type", "image"}, {"url", name}, {"alt", name}, {"width", 100}, {"height", 60}};
    }
} // namespace

class MediaTests : public QObject
{
    Q_OBJECT
private slots:
    void markdownTabs();
    void momentAnchors();
    void standaloneDetails();
    void spoilerAbbr();
    void formulaColors();
    void mdxState();
    void tablePreview();
    void retryImages();
    void videoPoster();
    void videoDuration();
    void videoPosterFallback();
    void galleryViewport();
    void galleryOriginalFallback();
    void galleryOriginalReuse();
    void lightboxRequests();
    void animatedImages_data();
    void animatedImages();
    void diagramSessions();
    void photoGroups();
};

void MediaTests::momentAnchors()
{
    Home::Moment item;
    item.blocks = QJsonDocument::fromJson(R"json([
        {"type":"heading","level":2,"id":"title","spans":[{"text":"Title"}]},
        {"type":"paragraph","spans":[{"text":"[1]","href":"#fn-1","id":"fnref-1-1"}]},
        {"type":"paragraph","id":"fn-1","spans":[{"text":"Back","href":"#fnref-1-1"}]}
    ])json").array();
    Home::Moments data;
    for (const auto &id: {"first", "second"})
    {
        item.id = id;
        data.items.append(item);
    }
    QWidget footer;
    TransitionStackedWidget stack;
    stack.addWidget(new QWidget(&stack));
    auto *page = new MomentsPage(data, {}, &footer, &stack);
    stack.addWidget(page);
    stack.resize(640, 900);
    page->navigate(QUrl("/moments/"));
    stack.show();
    auto *card = page->findChild<MomentCard *>("moment-second");
    QVERIFY(card);
    auto *view = card->findChild<View *>();
    QVERIFY(view);
    QTRY_VERIFY(view->isVisible());
    for (const auto *button: view->findChildren<QAbstractButton *>())
        QVERIFY(button->accessibleName() != "复制章节链接");

    QSignalSpy scrolled(page, &MomentsPage::scrollToPositionRequested);
    QSignalSpy linked(page, &CollectionPage::linkRequested);
    for (const auto &id: {"fn-1", "fnref-1-1", "title"})
    {
        const int top = view->anchorY(id);
        QVERIFY(top >= 0);
        emit view->linkActivated("#" + QString(id));
        QTRY_COMPARE(scrolled.size(), 1);
        QCOMPARE(scrolled.takeFirst().first().toInt(), view->mapTo(page, QPoint(0, top)).y());
    }
    emit view->linkActivated("#missing");
    emit view->linkActivated("/posts/example/#title");
    QTRY_COMPARE(linked.size(), 1);
    QCOMPARE(linked.first().first().toUrl(), QUrl("/posts/example/#title"));
    QVERIFY(scrolled.isEmpty());

    View article;
    article.setStyle(mediaStyle());
    QSignalSpy copy(&article, &View::anchorCopyRequested);
    article.setBlocks(item.blocks);
    article.show();
    click(&article, "复制章节链接");
    QCOMPARE(copy.size(), 1);
    QCOMPARE(copy.first().first().toString(), QString("title"));
}

void MediaTests::formulaColors()
{
    // 用黑白两次前景采样检查主题色插值和固定颜色，不依赖排版器的缓存。
    auto sample = [](QColor ink) {
        QImage image(3, 1, QImage::Format_ARGB32);
        image.setPixelColor(0, 0, ink);
        image.setPixelColor(1, 0, Qt::red);
        image.setPixelColor(2, 0, Qt::blue);
        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        return QString::fromLatin1(buffer.data().toBase64());
    };
    const QJsonObject span{{"mask", sample(Qt::black)}, {"whiteInk", sample(Qt::white)}};
    for (const auto ink: {Qt::black, Qt::green, Qt::white})
    {
        const auto image = formulaImage(span, ink);
        QCOMPARE(image.size(), QSize(3, 1));
        QCOMPARE(image.pixelColor(0, 0), QColor(ink));
        QCOMPARE(image.pixelColor(1, 0), QColor(Qt::red));
        QCOMPARE(image.pixelColor(2, 0), QColor(Qt::blue));
    }
    QVERIFY(formulaImage({{"mask", "broken"}}, Qt::black).isNull());
}

void MediaTests::mdxState()
{
    View view;
    auto style = mediaStyle();
    view.setStyle(style);
    view.setBlocks(QJsonDocument::fromJson(R"json([
        {"type":"mdx","root":{"kind":"div","class":"flex flex-col","children":[
            {"kind":"TextField","props":{"label":"Name"}},
            {"kind":"Slider","props":{"value":60,"min":0,"max":100,"step":1}}
        ]}}
    ])json").array());
    view.show();
    QPointer<QLineEdit> edit = view.findChild<QLineEdit *>();
    QPointer<QSlider> slider = view.findChild<QSlider *>();
    QVERIFY(edit && slider);
    QTest::keyClick(slider, Qt::Key_Right);
    QTest::keyClicks(edit, "Shirone");
    for (int width: {320, 827, 390})
    {
        style.compact = width < 768;
        style.rem = style.compact ? 14 : 16;
        style.dark = !style.dark;
        view.resize(width, view.height());
        view.setStyle(style);
        QVERIFY(edit && slider && edit->isVisible() && slider->isVisible());
        QCOMPARE(edit->text(), QString("Shirone"));
        QCOMPARE(slider->value(), 61);
    }
    view.setBlocks({});
    QVERIFY(!edit && !slider);
}

void MediaTests::tablePreview()
{
    QWidget window;
    window.resize(810, 460);
    View view(&window);
    view.resize(340, 100);
    view.setStyle(mediaStyle());
    QJsonArray rows;
    const QJsonArray link{QJsonObject{{"text", "Guide"}, {"href", "#guide"}}};
    const QJsonArray longText{QJsonObject{{"text", QString("Long text ").repeated(24)}}};
    for (int i = 0; i < 45; ++i)
        rows.append(QJsonArray{link, longText});
    view.setBlocks({QJsonObject{{"type", "table"}, {"rows", rows}, {"align", QJsonArray{"left", "center"}}}});
    window.show();
    auto *table = view.findChild<Table *>();
    QVERIFY(table);
    auto *scroll = table->findChild<QScrollBar *>();
    QVERIFY(scroll && scroll->maximum() > 0);
    scroll->setValue(45);
    const int initial = scroll->value();
    click(table, "放大表格");
    QPointer<QScrollArea> preview = window.findChild<QScrollArea *>();
    QVERIFY(preview && preview->isVisible());
    QTRY_VERIFY(preview->verticalScrollBar()->maximum() > 0);
    QTest::keyClick(preview, Qt::Key_PageDown);
    QTRY_VERIFY(preview->verticalScrollBar()->value() > 0);
    QTest::keyClick(preview, Qt::Key_Escape);
    QTRY_VERIFY(!preview);
    QCOMPARE(scroll->value(), initial);
    click(table, "放大表格");
    preview = window.findChild<QScrollArea *>();
    QVERIFY(preview);
    view.setBlocks({});
    QTRY_VERIFY(!preview);
}

void MediaTests::spoilerAbbr()
{
    View view;
    view.setStyle(mediaStyle());
    view.resize(120, 400);
    view.setBlocks(QJsonDocument::fromJson(R"json([
        {"type":"paragraph","spans":[{"spoilerId":1,"text":"mixed text "},
            {"spoilerId":1,"text":"strong content","bold":true},
            {"text":" API","abbr":true,"tooltip":"App Interface"}]}
    ])json").array());
    view.show();
    const auto buttons = view.findChildren<QAbstractButton *>(Qt::FindDirectChildrenOnly);
    QCOMPARE(buttons.size(), 2);
    auto *spoiler = buttons.first();
    QVERIFY(!spoiler->isChecked());
    QTest::keyClick(spoiler, Qt::Key_Space);
    view.resize(325, 400);
    QVERIFY(spoiler->isChecked());
    QTest::keyClick(spoiler, Qt::Key_Space);
    QVERIFY(!spoiler->isChecked());
    QTest::keyClick(buttons.last(), Qt::Key_Return);
    QTRY_VERIFY(view.findChild<NotePopup *>());
    view.setBlocks({});
    QTRY_VERIFY(!view.findChild<NotePopup *>());
}

void MediaTests::standaloneDetails()
{
    View view;
    view.resize(320, 100);
    view.setStyle(mediaStyle());
    QJsonArray spans{QJsonObject{{"text", "Bold"}, {"bold", true}}, QJsonObject{{"text", "abc"}, {"code", true}}};
    QJsonObject body{{"type", "paragraph"}, {"spans", spans}, {"id", "inner"}};
    QJsonObject panel{{"type", "admonition"}, {"kind", "details"}, {"title", "Bold abc"}, {"spans", spans},
                      {"blocks", QJsonArray{body}}};
    view.setBlocks({panel});
    view.show();
    const int closed = view.height();
    auto *header = view.findChild<QAbstractButton *>();
    QVERIFY(header && header->isVisible() && !header->isChecked());
    QCOMPARE(header->accessibleName(), QString("Bold abc"));
    QVERIFY(header->focusPolicy() & Qt::TabFocus);
    QTest::keyClick(header, Qt::Key_Return);
    QVERIFY(header->isChecked() && view.height() > closed);
    QTest::keyClick(header, Qt::Key_Space);
    QVERIFY(!header->isChecked());
    QCOMPARE(view.height(), closed);
    QTest::mouseClick(header, Qt::LeftButton);
    QVERIFY(header->isChecked() && view.height() > closed);
    auto s = mediaStyle();
    s.dark = true;
    s.rem = 20;
    view.setStyle(s);
    view.resize(146, 100);
    QVERIFY(header->isChecked());
}

void MediaTests::markdownTabs()
{
    View view;
    view.resize(222, 100);
    view.setStyle(mediaStyle());
    QJsonArray items;
    for (int i = 0; i < 5; ++i)
        items.append(QJsonObject{{"title", QString("Long option %1").arg(i)}, {"value", QString::number(i)},
                                 {"blocks", QJsonArray{QJsonObject{{"type", "rule"}}}}});
    // 不指定同步组，避免读写用户的持久化偏好。
    view.setBlocks({QJsonObject{{"type", "tabs"}, {"items", items}}});
    view.show();
    auto *bar = view.findChild<OptionBar *>();
    QVERIFY(bar);
    const auto tabs = bar->findChildren<QAbstractButton *>();
    QCOMPARE(tabs.size(), items.size());
    QVERIFY(tabs.first()->isChecked());
    QTest::keyClick(tabs.first(), Qt::Key_End);
    QVERIFY(tabs.last()->isChecked());
    QTest::keyClick(tabs.last(), Qt::Key_Right);
    QVERIFY(tabs.first()->isChecked());
    QTest::keyClick(tabs.first(), Qt::Key_Left);
    QVERIFY(tabs.last()->isChecked());
    QTest::keyClick(tabs.last(), Qt::Key_Home);
    QVERIFY(tabs.first()->isChecked());
    view.resize(1200, 100);
    QTRY_COMPARE(bar->horizontalScrollBar()->maximum(), 0);
}

void MediaTests::videoPoster()
{
    QScrollArea scroller;
    scroller.resize(420, 300);
    auto *view = new View;
    view->resize(360, 100);
    auto style = mediaStyle();
    style.highest = Qt::black;
    style.primary = Qt::yellow;
    view->setStyle(style);
    const auto url = QStringLiteral("Images/video-posters/demo.webp");
    QJsonObject video{{"type", "video"},     {"provider", "artplayer"}, {"src", "/demo.mp4"},
                      {"href", "/demo.mp4"}, {"title", "Demo"},         {"poster", url}};
    auto other = video;
    other.remove("poster");
    view->setBlocks({video, other, other, other, other});
    auto *card = view->findChild<VideoCard *>();
    QVERIFY(card);
    QSignalSpy played(view, &View::videoRequested);
    QStringList requests;
    QPointer<QObject> pending;
    connect(view, &View::imageRequested, view, [&](const QString &source, QObject *request) {
        requests.append(source);
        pending = request;
    });
    scroller.setWidget(view);
    scroller.show();
    QTRY_COMPARE(requests, QStringList{url});
    QVERIFY(pending);
    QVERIFY(played.isEmpty());
    const auto stage = card->stageRect();
    const auto pixel = [card](QPoint point) {
        const auto image = card->grab().toImage();
        return image.pixelColor(point * image.devicePixelRatio());
    };
    const QPoint inside(stage.center().x(), stage.height() / 4);
    QImage poster(80, 120, QImage::Format_RGB32);
    poster.fill(Qt::red);
    view->setImage("other.webp", poster);
    QCOMPARE(pixel(inside), QColor(Qt::black));
    view->setImage(url, poster);
    QCOMPARE(card->stageRect(), stage);
    QVERIFY(pixel(inside).red() > 180);
    // 竖屏封面不拉伸，正中仍是播放按钮。
    QCOMPARE(pixel({24, stage.center().y()}), QColor(Qt::black));
    QCOMPARE(pixel(stage.center()), QColor(Qt::yellow));
    card->click();
    QCOMPARE(played.size(), 1);
    QCOMPARE(played.first().first().toJsonObject(), video);
    auto *bar = scroller.verticalScrollBar();
    bar->setValue(bar->maximum());
    QTRY_VERIFY(!pending);
    card->grab();
    QCoreApplication::processEvents();
    QCOMPARE(requests.size(), 1);
    bar->setValue(0);
    QTRY_COMPARE(requests, QStringList({url, url}));
    QVERIFY(pending);
    view->setImage(url, {});
    QCOMPARE(pixel(inside), QColor(Qt::black));
    QCoreApplication::processEvents();
    QCOMPARE(requests.size(), 2);
    card->click();
    QCOMPARE(played.size(), 2);
    view->hide();
    QVERIFY(!pending);
}

void MediaTests::videoDuration()
{
    auto style = mediaStyle();
    style.high = style.highest = Qt::red;
    QJsonObject data{{"provider", "artplayer"}, {"title", "Demo"}};
    VideoCard original(data, style, nullptr);
    QVERIFY(original.accessibleDescription().isEmpty());
    data["duration_seconds"] = 6;
    VideoCard shortClip(data, style, nullptr);
    QCOMPARE(shortClip.accessibleDescription(), QStringLiteral("时长 00:06"));
    data["duration_seconds"] = 3723;
    VideoCard longClip(data, style, nullptr);
    QCOMPARE(longClip.accessibleDescription(), QStringLiteral("时长 1:02:03"));
    for (const int width: {360, 80})
    {
        original.resize(width, original.heightForWidth(width));
        shortClip.resize(width, shortClip.heightForWidth(width));
        QCOMPARE(shortClip.stageRect(), original.stageRect());
        const auto stage = original.stageRect();
        const auto corner = QRect(stage.center() + QPoint(32, 0), stage.bottomRight());
        const auto before = original.grab(stage).toImage();
        const auto after = shortClip.grab(stage).toImage();
        if (width == 80)
            QCOMPARE(after, before);
        else
        {
            QVERIFY(after != before);
            QCOMPARE(shortClip.grab(stage.adjusted(0, 0, 0, -corner.height())).toImage(),
                     original.grab(stage.adjusted(0, 0, 0, -corner.height())).toImage());
            QVERIFY(shortClip.grab(corner).toImage() != original.grab(corner).toImage());
        }
    }
}

void MediaTests::videoPosterFallback()
{
    View view;
    view.resize(480, 100);
    view.setStyle(mediaStyle());
    const QJsonObject direct{{"type", "video"},
                             {"provider", "artplayer"},
                             {"src", "/demo.mp4"},
                             {"href", "/demo.mp4"},
                             {"poster", "../private.png"}};
    const QJsonObject platform{{"type", "video"},
                               {"provider", "youtube"},
                               {"src", "https://www.youtube-nocookie.com/embed/example"},
                               {"href", "https://www.youtube.com/watch?v=example"},
                               {"poster", "ignored.webp"},
                               {"logo_url", "logo.png"}};
    QSignalSpy requests(&view, &View::imageRequested);
    view.setPlatformVideoEmbedding(true);
    view.setBlocks({direct, platform});
    view.show();
    QTRY_VERIFY(view.isVisible());
    QCOMPARE(view.findChildren<VideoCard *>().size(), 2);
    view.grab();
    QCoreApplication::processEvents();
    QVERIFY(requests.isEmpty());
    view.setPlatformVideoEmbedding(false);
    view.setBlocks({platform});
    QTRY_COMPARE(requests.size(), 1);
    QCOMPARE(requests.first().first().toString(), "logo.png");
}

void MediaTests::galleryViewport()
{
    QScrollArea scroller;
    scroller.resize(280, 180);
    auto *view = new View;
    view->resize(220, 100);
    view->setStyle(mediaStyle());
    QJsonArray items;
    for (int i = 0; i < 25; ++i)
        items.append(photo(QString::number(i)));
    view->setBlocks({QJsonObject{{"type", "grid"}, {"columns", 1}, {"images", items}, {"aspect", 1}}});
    auto *gallery = view->findChild<Gallery *>();
    QVERIFY(gallery);
    QStringList requests;
    QPointer<QObject> first;
    connect(view, &View::imageRequested, view, [&](const QString &url, QObject *request) {
        requests.append(url);
        if (url == "0")
            first = request;
        QImage image(32, 32, QImage::Format_RGB32);
        image.fill(Qt::red);
        view->setImage(url, image);
    });
    scroller.setWidget(view);
    scroller.show();
    QTRY_COMPARE(requests, QStringList{"0"});
    QVERIFY(first);
    gallery->grab();
    QCoreApplication::processEvents();
    QCOMPARE(requests.size(), 1);
    auto *bar = scroller.verticalScrollBar();
    bar->setValue(bar->maximum());
    QTRY_VERIFY(requests.contains("24"));
    QVERIFY(!first);
    QVERIFY(gallery->photos().first().image.isNull());
    bar->setValue(0);
    QTRY_COMPARE(requests.count("0"), 2);
    QVERIFY(gallery->photos().last().image.isNull());
    view->hide();
    QVERIFY(!first);
    QVERIFY(gallery->photos().first().image.isNull());
}

void MediaTests::galleryOriginalFallback()
{
    QImage source(1280, 640, QImage::Format_RGB32);
    source.fill(Qt::blue);
    QBuffer buffer;
    QVERIFY(buffer.open(QIODevice::WriteOnly));
    QVERIFY(source.save(&buffer, "PNG"));
    const auto url = "data:image/png;base64," + QString::fromLatin1(buffer.data().toBase64());
    const QVector<Home::Photo> photos{{url, url, "First", {}}, {url, {}, "Second", {}}};
    QWidget window;
    window.resize(640, 640);
    MomentGallery moments(photos, MarkdownHost::style(ResponsiveLayout::forWidth(1200)), &window);
    moments.resize(480, 1);
    window.show();
    const auto tiles = moments.findChildren<PhotoButton *>("momentTile");
    QCOMPARE(tiles.size(), 2);
    for (auto *tile: tiles)
        QTRY_COMPARE(tile->image().size(), QSize(640, 320));
    tiles.first()->click();
    auto *stage = moments.findChild<PhotoButton *>("momentStage");
    QVERIFY(stage);
    QTRY_COMPARE(stage->image().size(), source.size());
    QTest::keyClick(stage, Qt::Key_Escape);
    QVERIFY(stage->image().isNull());
    moments.hide();
    QVERIFY(tiles.first()->image().isNull());

    AlbumGallery album(photos, false, 2, ResponsiveLayout::forWidth(640), &window);
    album.resize(480, 1);
    album.show();
    const auto entries = album.findChildren<PhotoButton *>("albumPhoto");
    QCOMPARE(entries.size(), 2);
    for (auto *tile: entries)
        QTRY_COMPARE(tile->image().size(), QSize(640, 320));
    QCOMPARE(entries.first()->height(), entries.first()->width() / 2);
    // 缩小后的网格图不能直接充当灯箱原图。
    QSignalSpy ready(&AppResources::instance(), &AppResources::imageReady);
    QTest::keyClick(entries.first(), Qt::Key_Return);
    QPointer<Lightbox> box = window.findChild<Lightbox *>();
    QVERIFY(box && box->isVisible());
    QTRY_COMPARE(ready.size(), 1);
    QCOMPARE(ready.first().at(2).value<QImage>().size(), source.size());
    album.hide();
    QTRY_VERIFY(!box);
    QVERIFY(entries.first()->image().isNull());
}

void MediaTests::galleryOriginalReuse()
{
    QVector<Home::Photo> photos;
    for (const auto color: {Qt::red, Qt::green})
    {
        QImage source(48, 48, QImage::Format_RGB32);
        source.fill(color);
        QBuffer buffer;
        QVERIFY(buffer.open(QIODevice::WriteOnly));
        QVERIFY(source.save(&buffer, "PNG"));
        const auto url = "data:image/png;base64," + QString::fromLatin1(buffer.data().toBase64());
        photos.append({url, url, {}, source.size()});
    }
    QWidget window;
    window.resize(640, 640);
    MomentGallery moments(photos, MarkdownHost::style(ResponsiveLayout::forWidth(1200)), &window);
    moments.resize(480, 1);
    window.show();
    const auto tiles = moments.findChildren<PhotoButton *>("momentTile");
    QCOMPARE(tiles.size(), 2);
    for (auto *tile: tiles)
        QTRY_VERIFY(!tile->image().isNull());
    auto *stage = moments.findChild<PhotoButton *>("momentStage");
    QVERIFY(stage);
    QSignalSpy ready(&AppResources::instance(), &AppResources::imageReady);
    for (auto *tile: tiles)
    {
        tile->click();
        QCOMPARE(stage->image().cacheKey(), tile->image().cacheKey());
        stage->grab();
    }
    QTest::keyClick(stage, Qt::Key_Escape);
    QVERIFY(stage->image().isNull());
    QVERIFY(ready.isEmpty());

    // 打开灯箱时第二张网格图尚未就绪。底栏等待网格回填，不单独请求原图。
    tiles.last()->hide();
    QVERIFY(tiles.last()->image().isNull());
    QPointer<Lightbox> box = tiles.first()->openLightbox(mediaStyle(), tiles, 0);
    const auto secondThumb = [&] {
        const auto sample = box->grab(QRect(box->width() / 2 + 32, box->height() - 56, 8, 8)).toImage();
        return sample.pixelColor(sample.rect().center());
    };
    QVERIFY(secondThumb() != QColor(Qt::green));
    tiles.last()->show();
    tiles.last()->grab();
    QTRY_VERIFY(!tiles.last()->image().isNull());
    QTRY_COMPARE(secondThumb(), QColor(Qt::green));
    QCOMPARE(ready.size(), 1);
    box->close();
    QTRY_VERIFY(!box);
}

void MediaTests::lightboxRequests()
{
    QWidget window;
    window.resize(480, 420);
    window.show();
    QList<Photo> photos;
    for (int i = 0; i < 25; ++i)
        photos.append({QString::number(i), {}, {}, {}});
    auto *box = new Lightbox(&window, mediaStyle(), photos, 0, 0);
    QPointer<QObject> original, thumb;
    QStringList urls;
    connect(box, &Lightbox::imageRequested, box, [&](const QString &url, QObject *request) {
        urls.append(url);
        if (url == "0")
            original = request;
    });
    connect(box, &Lightbox::thumbnailRequested, box, [&](int index, const QString &, QObject *request) {
        if (!index)
            thumb = request;
    });
    box->open();
    QVERIFY(original && thumb);
    QTest::keyClick(box, Qt::Key_Right);
    QVERIFY(!original && thumb);
    QTest::keyClick(box, Qt::Key_Left);
    QVERIFY(original && thumb);
    QTest::keyClick(box, Qt::Key_Left);
    QVERIFY(!original && !thumb);
    QCOMPARE(urls, QStringList({"0", "1", "0", "24"}));
    QTest::keyClick(box, Qt::Key_Right);
    QVERIFY(original && thumb);
    box->close();
    QTRY_VERIFY(!original && !thumb);

    // 静态块的降级条目可能只有说明文字，预取邻图时不能将空地址解析为站点首页。
    photos = {{QStringLiteral("valid"), {}, {}, {}}, {{}, QStringLiteral("Missing"), {}, {}}};
    box = new Lightbox(&window, mediaStyle(), photos, 0, 2);
    QSignalSpy requests(box, &Lightbox::imageRequested);
    box->open();
    QTest::keyClick(box, Qt::Key_Right);
    QCOMPARE(requests.count(), 1);
    QCOMPARE(requests.first().first().toString(), QString("valid"));
    box->close();
}

void MediaTests::retryImages()
{
    View view;
    view.resize(300, 100);
    view.setStyle(mediaStyle());
    QSignalSpy requests(&view, &View::imageRequested);
    view.setBlocks({photo("bad")});
    view.show();
    QTRY_COMPARE(requests.size(), 1);
    auto *gallery = view.findChild<Gallery *>();
    QVERIFY(gallery);
    for (int i = 1; i <= 2; ++i)
    {
        view.setImage("bad", {});
        gallery->repaint();
        QCoreApplication::processEvents();
        QCOMPARE(requests.size(), i);
        click(gallery, "重新加载图片");
        QTRY_COMPARE(requests.size(), i + 1);
    }
    QImage image(100, 60, QImage::Format_RGB32);
    image.fill(Qt::red);
    view.setImage("bad", image);
    QCOMPARE(gallery->photos().first().image, image);
}

void MediaTests::animatedImages_data()
{
    // 红、蓝两帧，32 × 20，每帧 120 毫秒。
    QTest::addColumn<QByteArray>("data");
    QTest::newRow("GIF") << QByteArray::fromBase64(
        "R0lGODlhIAAUAIEAAP8AAAAAAAAAAAAAACH/C05FVFNDQVBFMi4wAwEAAAAh+QQADAAAACwAAAAAIAAUAAAIKwABCBxIsKDBgwgTK"
        "lzIsKHDhxAjSpxIsaLFixgzatzIsaPHjyBDihypMCAAIfkEAQwAAQAsAAAAACAAFACBAAD/AAAAAAAAAAAACCsAAQgcSLCgwYMIEy"
        "pcyLChw4cQI0qcSLGixYsYM2rcyLGjx48gQ4ocqTAgADs=");
    QTest::newRow("WebP") << QByteArray::fromBase64(
        "UklGRoQAAABXRUJQVlA4WAoAAAACAAAAHwAAEwAAQU5JTQYAAAAAAAAAAABBTk1GKAAAAAAAAAAAAB8AABMAAHgAAAJWUDhMDwAA"
        "AC8fwAQABxD9j/4HIqL/AQBBTk1GKAAAAAAAAAAAAB8AABMAAHgAAABWUDhMDwAAAC8fwAQABxDR//4HIqL/AQA=");
}

void MediaTests::animatedImages()
{
    QFETCH(QByteArray, data);
    const auto first = QImage::fromData(data);
    QCOMPARE(first.pixelColor(0, 0), QColor(Qt::red));
    QWidget window;
    window.resize(720, 600);
    View view(&window);
    view.resize(480, 120);
    view.setStyle(mediaStyle());
    connect(&view, &View::imageRequested, &view, [&](const QString &url) {
        view.setImage(url, first, url == "still" ? QByteArray() : data);
    });
    const QJsonObject grid{{"type", "grid"}, {"columns", 2}, {"images", QJsonArray{photo("clip"), photo("still")}}};
    view.setBlocks({photo("cover"), grid});
    window.show();
    const auto galleries = view.findChildren<Gallery *>();
    QCOMPARE(galleries.size(), 2);
    for (auto *gallery: galleries)
    {
        const auto color = [gallery] { return gallery->photos().first().image.pixelColor(0, 0); };
        QTRY_COMPARE(gallery->findChildren<QMovie *>().size(), 1);
        QTRY_COMPARE(color(), QColor(Qt::blue));
        QTRY_COMPARE(color(), QColor(Qt::red));
    }
    view.retainImagesAround(10000, 600);
    QVERIFY(!view.findChild<QMovie *>());
    QVERIFY(galleries[1]->photos().first().animation.isEmpty());
}

void MediaTests::diagramSessions()
{
    View view;
    view.resize(600, 100);
    auto style = mediaStyle();
    view.setStyle(style);
    QSignalSpy requests(&view, &View::diagramRequested);
    view.setBlocks({QJsonObject{{"type", "diagram"}, {"url", "example"}, {"title", "Flow"},
                                {"width", 400}, {"height", 200}}});
    view.show();
    QTRY_COMPARE(requests.count(), 1);
    view.setDiagram("example", R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 400 200">
        <rect x="100" y="50" width="200" height="100" fill="@node@"/></svg>)");
    auto *diagram = view.findChild<Diagram *>();
    QVERIFY(diagram && !diagram->findChild<CodeBlock *>());
    for (const auto color: {Qt::darkBlue, Qt::darkRed})
    {
        style.primaryContainer = color;
        view.setStyle(style);
        const auto frame = diagram->grab().toImage();
        QCOMPARE(frame.pixelColor(frame.rect().center()), QColor(color));
    }
    QCOMPARE(requests.count(), 1);
}

void MediaTests::photoGroups()
{
    QWidget window;
    window.resize(720, 600);
    View view(&window);
    view.resize(480, 100);
    view.setStyle(mediaStyle());
    connect(&view, &View::imageRequested, &view, [&](const QString &url) {
        QImage image(100, 60, QImage::Format_RGB32);
        image.fill(Qt::red);
        view.setImage(url, image);
    });
    const QJsonObject grid{{"type", "grid"}, {"columns", 2}, {"images", QJsonArray{photo("a"), photo("b")}}};
    view.setBlocks({photo("cover"), grid, photo("body")});
    window.show();
    const auto galleries = view.findChildren<Gallery *>();
    QCOMPARE(galleries.size(), 3);
    QTRY_VERIFY(!galleries.last()->photos().first().image.isNull());
    QTest::mouseClick(galleries.last(), Qt::LeftButton);
    QPointer<Lightbox> box = window.findChild<Lightbox *>();
    QVERIFY(box);
    QCOMPARE(box->accessibleName(), "body");
    QTest::keyClick(box, Qt::Key_Right);
    QCOMPARE(box->accessibleName(), "cover");
    QTest::keyClick(box, Qt::Key_Left);
    QCOMPARE(box->accessibleName(), "body");
    QTest::keyClick(box, Qt::Key_Escape);
    QTRY_VERIFY(!box);
    QTest::mouseClick(galleries[1], Qt::LeftButton, {}, QPoint(60, 40));
    box = window.findChild<Lightbox *>();
    QVERIFY(box);
    QCOMPARE(box->accessibleName(), "a");
    click(box, "上一张");
    QCOMPARE(box->accessibleName(), "b");
    click(box, "下一张");
    QCOMPARE(box->accessibleName(), "a");
    view.setBlocks({});
    QTRY_VERIFY(!box);
}

QTEST_MAIN(MediaTests)
#include "MediaTests.moc"
