#include "Document.h"
#include "CodeBlock.h"
#include "Gallery.h"
#include "Mdx/Atom.h"
#include "View.h"
#include <QAbstractButton>
#include <QClipboard>
#include <QtTest>

using namespace Markdown;

namespace
{
    void prepare(View &view)
    {
        Style style;
        style.reduceMotion = true;
        style.icon = [](QPainter &, Icon, const QRectF &, QColor) {};
        style.prose = style.text = style.heading = Qt::black;
        view.setStyle(style);
        view.resize(440, 300);
    }

    QString copy(QWidget &view)
    {
        QApplication::clipboard()->clear();
        QTest::keySequence(&view, QKeySequence::SelectAll);
        QTest::keySequence(&view, QKeySequence::Copy);
        return QApplication::clipboard()->text();
    }

    QJsonObject read(const QString &path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            return {};
        return QJsonDocument::fromJson(file.readAll()).object();
    }
} // namespace

class Contract : public QObject
{
    Q_OBJECT
private slots:
    void documents();
    void unknown();
    void invalid();
    void runtimeGuards();
    void diagramFallback();
    void limits();
    void nestedFallback();
    void grid();
};

void Contract::documents()
{
    QDir dir("run/server/www/config/articles");
    const auto files = dir.entryList({"post-*.json"}, QDir::Files);
    QVERIFY(files.size() >= 19);
    View view;
    prepare(view);
    for (const auto &name: files)
    {
        auto article = read(dir.filePath(name));
        auto expected = article.value("blocks").toArray();
        QVERIFY2(!expected.isEmpty(), qPrintable(name));
        if (auto cover = article.value("cover").toObject(); !cover.isEmpty())
        {
            cover.insert("type", "image");
            expected.prepend(cover);
        }
        article.remove("schemaVersion");
        const Document legacy(article);
        QVERIFY2(legacy.isValid(), qPrintable(name));
        QCOMPARE(legacy.blocks().size(), expected.size());
        for (int i = 0; i < expected.size(); ++i)
            QVERIFY2(legacy.blocks().at(i) == expected.at(i), qPrintable(name + " #" + QString::number(i)));
        article.insert("schemaVersion", 1);
        QCOMPARE(Document(article).blocks(), expected);
        view.setDocument(legacy);
        QVERIFY2(view.height() > 0, qPrintable(name));
        for (const QJsonValue item: expected)
            if (item["type"] == "heading")
                QVERIFY2(view.anchorY(item["id"].toString()) >= 0, qPrintable(name));
    }
}

void Contract::unknown()
{
    const auto article = QJsonDocument::fromJson(R"json({"blocks":[
        {"type":"heading","id":"begin","level":2,"spans":[{"text":"Before"}]},
        {"type":"future","fallbackText":"**visible**","spans":[{"text":"private"}]},
        {"type":"list","items":[{"blocks":[{"type":"future","blocks":[{"type":"rule"}]}]}]},
        {"type":"paragraph","spans":[{"type":"future","fallbackText":"inline","text":"private"},{"text":"After"}]}
    ]})json")
                             .object();
    View view;
    prepare(view);
    view.setBlocks(article["blocks"].toArray());
    QCOMPARE(copy(view), QString("Before\n**visible**\n〔此处内容暂时无法显示〕\ninlineAfter\n"));
    QCOMPARE(view.anchorY("begin"), 0);
    auto newer = article;
    newer.insert("schemaVersion", 2);
    newer.insert("fallbackText", "plain text");
    view.setDocument(Document(newer));
    QCOMPARE(copy(view), QString("正文格式不受支持，请升级阅读器。\nplain text\n"));
    QCOMPARE(view.anchorY("begin"), -1);
    QVERIFY(!Document(QJsonObject{}).isValid());
}

void Contract::invalid()
{
    const Document doc(QJsonDocument::fromJson(R"json({"blocks":[
        {"type":"paragraph","spans":[{"text":"Safe","href":"javascript:run()"},{"text":"Audio","audio":true,"href":"file:/tmp/a"}]},
        {"type":"image","url":"../private","alt":"Image"},
        {"type":"diagram","url":"file:/x","fallback":{"type":"code","lines":[{"spans":[{"text":"Mermaid"}]}]}},
        {"type":"table","rows":[],"fallbackText":"Table"},
        {"type":"equation","text":"LaTeX","mask":"broken"},
        {"type":"video","provider":"youtube","src":"https://other.example/","href":"https://youtube.com","fallbackText":"Video"},
        {"type":"paragraph","spans":[{"text":"After"}]}
    ]})json")
                           .object());
    // 加载时不改写协议树。地址和图表回退由实际使用它们的阅读器处理。
    QCOMPARE(doc.blocks().at(2)["type"].toString(), "diagram");
    const auto spans = doc.blocks().first()["spans"].toArray();
    QVERIFY(!displaySpan(spans.at(0).toObject()).contains("href"));
    QVERIFY(!displaySpan(spans.at(1).toObject()).contains("audio"));
    View view;
    prepare(view);
    QSignalSpy videos(&view, &View::videoCardCreated);
    QSignalSpy diagrams(&view, &View::diagramRequested);
    view.setPlatformVideoEmbedding(true);
    view.setDocument(doc);
    QCOMPARE(videos.size(), 0);
    QCOMPARE(diagrams.size(), 0);
    QVERIFY(view.findChild<CodeBlock *>());
    QCOMPARE(copy(view), QString("SafeAudio\nImage\nTable\nLaTeX\nVideo\nAfter\n"));
}

void Contract::runtimeGuards()
{
    const auto blocks = QJsonDocument::fromJson(R"json([
        {"type":"tabs","items":[]},
        {"type":"tabs","items":[
            {"title":"A","open":true,"blocks":[{"type":"paragraph","spans":[{"text":"First tab"}]}]},
            {"title":"B","open":true,"blocks":[{"type":"paragraph","spans":[{"text":"Second tab"}]}]}
        ]},
        {"type":"code","collapse":[[-2,0],[1,30000]],"lines":[{"spans":[{"text":"safe"}]}]},
        {"type":"table","rows":[[[{"text":"Left"}],[{"text":"Right"}]],[]],"fallbackText":"Short row"},
        {"type":"table","rows":[[[]],[[],[]]],"fallbackText":"Long row"},
        {"type":"grid","columns":0,"images":[{"url":"a.png"}]},
        {"type":"collapse","items":[{"title":"Part","type":"heading","level":4,"blocks":[]}]},
        {"type":"paragraph","spans":[{"text":"After"}]}
    ])json").array();
    View view;
    prepare(view);
    view.setBlocks(blocks);
    view.show();
    view.resize(320, view.height());
    const auto text = copy(view);
    QVERIFY(text.contains("First tab") && !text.contains("Second tab"));
    QVERIFY(text.contains("Short row") && text.contains("Long row"));
    QVERIFY(text.endsWith("After\n"));
    QVERIFY(safeUrl("file:///tmp/image", Resource::Image).isEmpty());
    QVERIFY(safeUrl("https://example.org/a", Resource::Diagram).isEmpty());
    QVERIFY(safeUrl("/%2e%2e/audio", Resource::Media).isEmpty());
    QCOMPARE(safeUrl("/clip.mp4", Resource::Media), QString("/clip.mp4"));
}

void Contract::limits()
{
    QJsonObject nested{{"type", "rule"}};
    for (int i = 0; i < 80; ++i)
        nested = {{"type", "quote"}, {"blocks", QJsonArray{nested}}};
    View view;
    prepare(view);
    view.setBlocks({nested, QJsonObject{{"type", "future"}, {"fallbackText", "After"}}});
    QCOMPARE(copy(view), QString("〔此处内容超出阅读器限制〕\nAfter\n"));
    QJsonArray items;
    for (int i = 0; i < 8200; ++i)
        items.append(QJsonObject{});
    view.setBlocks({QJsonObject{{"type", "tabs"}, {"items", items}}});
    QCOMPARE(copy(view), QString("〔此处内容超出阅读器限制〕\n"));
}

void Contract::diagramFallback()
{
    View view;
    prepare(view);
    view.setBlocks(QJsonDocument::fromJson(R"json([
        {"type":"diagram","url":"chart.json","width":10,"height":10,
         "fallback":{"type":"future","fallbackText":"Public","lines":[{"spans":[{"text":"Private"}]}]}}
    ])json").array());
    QVERIFY(!view.findChild<CodeBlock *>());
    view.setDiagram("chart.json", {});
    auto *code = view.findChild<CodeBlock *>();
    QVERIFY(code);
    QCOMPARE(copy(*code), QString("Public"));
}

void Contract::nestedFallback()
{
    const Document doc(QJsonDocument::fromJson(R"json({"blocks":[
        {"type":"collapse","items":[{"title":"Read","blocks":[{"type":"unknown","fallbackText":"Recovered"}]}]},
        {"type":"mdx","root":{"kind":"FutureComponent","text":"private","fallbackText":"Button text"}},
        {"type":"grid","columns":2,"images":[{"url":"a.png","alt":"A"},{"url":"file:/no","alt":"Missing"}]}
    ]})json")
                           .object());
    View view;
    prepare(view);
    QSignalSpy images(&view, &View::imageRequested);
    view.setDocument(doc);
    view.show();
    QCOMPARE(copy(view), QString("Read\n"));
    auto *button = view.findChild<QAbstractButton *>(Qt::FindDirectChildrenOnly);
    QVERIFY(button && button->isVisible());
    QTest::keyClick(button, Qt::Key_Space);
    QCOMPARE(copy(view), QString("Read\nRecovered\n"));
    auto *component = view.findChild<Mdx::Atom *>();
    QVERIFY(component);
    QCOMPARE(component->accessibleName(), QString("Button text"));
    auto *gallery = view.findChild<Gallery *>();
    QVERIFY(gallery && gallery->isVisible());
    const auto photos = gallery->photos();
    QCOMPARE(photos.size(), 2);
    QCOMPARE(photos[0].url, "a.png");
    QCOMPARE(photos[1].url, "");
    QCOMPARE(photos[1].caption, "Missing");
    QTRY_COMPARE(images.size(), 1);
    QCOMPARE(images.first().first().toString(), "a.png");
}

void Contract::grid()
{
    const auto raw = read("run/server/tests/fixtures/grid.json");
    const Document doc(raw);
    QCOMPARE(doc.blocks().size(), 4);
    View view;
    prepare(view);
    view.setDocument(doc);
    view.show();
    const auto galleries = view.findChildren<Gallery *>();
    QCOMPARE(galleries.size(), 3);
    for (const auto *gallery: galleries)
        QVERIFY(gallery->isVisible());
    QCOMPARE(galleries[0]->accessibleName(), "A");
    QVERIFY(galleries[0]->geometry().bottom() < view.blockTop(1));
    QCOMPARE(copy(view), QString("说明\n"));
    QVERIFY(view.blockTop(1) < galleries[1]->y());
    QCOMPARE(galleries[1]->accessibleName(), "B");
    QVERIFY(!galleries[0]->isGrid() && !galleries[1]->isGrid() && galleries[2]->isGrid());
    const auto photos = galleries[2]->photos();
    QCOMPARE(photos.size(), 2);
    QCOMPARE(photos[0].caption, "C");
    QCOMPARE(photos[1].caption, "D");
}

QTEST_MAIN(Contract)
#include "Contract.moc"
