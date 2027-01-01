#include "Layout.h"
#include "Document.h"
#include "InlineButton.h"
#include "MediaControls.h"
#include "NotePopup.h"
#include <QTimer>
#include "CodeBlock.h"
#include "TreeBlock.h"
#include "Mdx/Block.h"
#include "Gallery.h"
#include "Diagram.h"
#include "Table.h"
#include "RepositoryCard.h"
#include "VideoCard.h"
#include "VideoLinkCard.h"
#include <QMetaMethod>
#include <QPainter>
#include <QRegularExpression>
#include <QLabel>
#include <QScrollArea>
#include <QScrollBar>
#include <algorithm>

namespace Markdown
{
    using namespace Metrics;

    // 平台地址会交给播放器或系统浏览器。只在创建可点击控件前检查实际目标。
    static bool canPlay(const QJsonObject &data)
    {
        const auto provider = data.value("provider").toString();
        const auto src = data.value("src").toString();
        const auto href = data.value("href").toString();
        if (safeUrl(src, Resource::Media).isEmpty() || safeUrl(href, Resource::Media).isEmpty())
            return false;
        if (provider == "artplayer")
            return src == href;
        if (provider == "youtube")
            return src.startsWith("https://www.youtube-nocookie.com/embed/") &&
                   href.startsWith("https://www.youtube.com/watch?");
        if (provider == "bilibili")
            return src.startsWith("https://player.bilibili.com/player.html?") &&
                   href.startsWith("https://www.bilibili.com/video/");
        return provider == "acfun" && src.startsWith("https://www.acfun.cn/player/") &&
               href.startsWith("https://www.acfun.cn/v/");
    }

    static bool safeRepositoryPath(const QString &repo)
    {
        // repo 会直接拼进 GitHub API 路径，只允许两个普通路径段。
        static const QRegularExpression path(R"(^(?!\.{1,2}/)[\w.-]+/(?!\.{1,2}$)[\w.-]+\z)");
        return repo.size() <= 4096 && path.match(repo).hasMatch();
    }

    static bool fitsTable(const QJsonArray &rows)
    {
        const auto width = rows.at(0).toArray().size();
        return width > 0 && width <= 128 && rows.size() <= 2048 && width * rows.size() <= 16384 &&
               std::all_of(rows.begin(), rows.end(), [width](const QJsonValue &row) {
                   return row.toArray().size() == width;
               });
    }

    void View::Layout::prepareSpans(Node &node)
    {
        const auto original = node.data.value("spans").toArray();
        const auto spans = displaySpans(original);
        if (spans != original)
            node.data.insert("spans", spans);
        node.items.create(spans, style, view);
        for (int i = 0; i < spans.size(); ++i)
        {
            const auto span = spans.at(i).toObject();
            if (auto *image = node.items.images.value(i))
                connectGallery(image);
            auto *control = node.items.controls.value(i);
            if (const auto note = span["note"].toObject(); !note.isEmpty())
            {
                auto *button = new NoteButton(view, style, note["label"].toString());
                button->hide();
                QObject::connect(button, &QAbstractButton::clicked, view, [this, button, note] {
                    auto *popup = NotePopup::open(button, button->rect(), note, style);
                    QObject::connect(popup, &NotePopup::linkActivated, view, &View::linkActivated);
                });
                if (control)
                    control->addContent(button);
                node.buttons.append(button);
                continue;
            }
            if (!span["audio"].toBool())
                continue;
            const auto url = span["href"].toString();
            auto *button = new MediaButton(view, style, Icon::Volume, View::tr("播放语音"));
            button->setAccessibleDescription(span["text"].toString());
            button->hide();
            QObject::connect(button, &QAbstractButton::clicked, view,
                             [this, url] { emit view->audioRequested(url); });
            speakers.insert(url, button);
            if (control)
                control->addContent(button);
            node.buttons.append(button);
        }
    }

    QList<View::Layout::Node> View::Layout::parse(const QJsonArray &blocks)
    {
        QList<Node> nodes;
        QString heading;
        for (const auto &value: blocks)
        {
            auto &node = nodes.emplaceBack();
            node.data = value.toObject();
            const auto type = node.data.value("type").toString();
            if (type == "paragraph" || type == "heading" || type == "admonition")
                prepareSpans(node);
            if (type == "quote" || type == "admonition" || type == "field" || type == "field-group")
            {
                node.children = parse(node.data.value("blocks").toArray());
                node.selected = node.data.value("open").toBool();
            }
            else if (type == "heading")
            {
                heading.clear();
                for (const auto &span: node.data["spans"].toArray())
                    heading += span.toObject()["text"].toString();
                // 仅提供可分享地址的宿主才有复制按钮，局部锚点仍可用于脚注和站内跳转。
                if (const auto id = node.data["id"].toString();
                    !id.isEmpty() && view->isSignalConnected(QMetaMethod::fromSignal(&View::anchorCopyRequested)))
                {
                    const auto label = View::tr("复制章节链接");
                    auto *copy = new MediaButton(view, style, Icon::Link, label);
                    copy->setAccessibleDescription(heading);
                    QObject::connect(copy, &QAbstractButton::clicked, view, [this, copy, id, label] {
                        emit view->anchorCopyRequested(id);
                        copy->setAction(Icon::Check, View::tr("已复制"));
                        QTimer::singleShot(1500, copy, [copy, label] { copy->setAction(Icon::Link, label); });
                    });
                    node.widget = copy;
                }
            }
            else if (type == "diagram")
            {
                auto *diagram = new Diagram(node.data, heading, view);
                QObject::connect(diagram, &Diagram::requested, view, &View::diagramRequested);
                QObject::connect(diagram, &Diagram::heightChanged, view, [this] { reflow(); });
                node.widget = diagram;
            }
            else if (type == "code")
            {
                auto *code = new CodeBlock(node.data, view);
                code->setStyle(style);
                QObject::connect(code, &CodeBlock::heightChanged, view, [this] { reflow(); });
                node.widget = code;
            }
            else if (type == "mdx")
            {
                auto *block = Mdx::createBlock(node.data["root"].toObject(), view);
                QObject::connect(block, &Mdx::Atom::heightChanged, view, [this] { reflow(); });
                QObject::connect(block, &Mdx::Atom::linkActivated, view, &View::linkActivated);
                node.widget = block;
            }
            else if (type == "file-tree" || type == "code-tree")
            {
                auto *tree = new TreeBlock(node.data, style, view);
                QObject::connect(tree, &TreeBlock::heightChanged, view, [this] { reflow(); });
                node.widget = tree;
            }
            else if (type == "equation" && !node.data.value("mask").toString().startsWith("iVBORw0KGgo"))
            {
                const auto source = node.data.value("text").toString();
                node.data = textBlock(source.isEmpty() ? fallbackText(node.data) : source);
            }
            else if (type == "equation")
            {
                auto *area = new QScrollArea(view);
                area->setFrameShape(QFrame::NoFrame);
                area->setAlignment(Qt::AlignCenter);
                area->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
                area->viewport()->setAutoFillBackground(false);
                auto *label = new QLabel;
                area->setWidget(label);
                label->setAutoFillBackground(false);
                label->setAccessibleName(node.data["text"].toString());
                node.widget = area;
            }
            else if (type == "video" && !canPlay(node.data))
                node.data = textBlock(fallbackText(node.data));
            else if (type == "video" && node.data["provider"] != "artplayer" && !embedPlatformVideos)
            {
                auto *link = new VideoLinkCard(node.data, style, view);
                QObject::connect(link, &VideoLinkCard::imageRequested, view, &View::imageRequested);
                QObject::connect(link, &QAbstractButton::clicked, view,
                                 [this, url = node.data["href"].toString()] { emit view->linkActivated(url); });
                node.widget = link;
            }
            else if (type == "video")
            {
                auto *card = new VideoCard(node.data, style, view);
                QObject::connect(card, &VideoButton::imageRequested, view, &View::imageRequested);
                emit view->videoCardCreated(node.data, card);
                QObject::connect(card, &VideoCard::sourceRequested, view,
                                 [this, url = node.data["href"].toString()] { emit view->linkActivated(url); });
                QObject::connect(card, &QAbstractButton::clicked, view, [this, card, data = node.data] {
                    emit view->playbackStopped();
                    emit view->videoRequested(data, card);
                });
                node.widget = card;
            }
            else if (type == "github" && safeRepositoryPath(node.data.value("repo").toString()))
            {
                auto *card = new RepositoryCard(node.data["repo"].toString(), style, view);
                QObject::connect(card, &RepositoryCard::requested, view, &View::repositoryRequested);
                QObject::connect(card, &RepositoryCard::imageRequested, view, &View::imageRequested);
                QObject::connect(card, &QAbstractButton::clicked, view,
                                 [this, card] { emit view->linkActivated("https://github.com/" + card->repo()); });
                node.widget = card;
            }
            else if (type == "table" && fitsTable(node.data.value("rows").toArray()))
            {
                auto *table = new Table(node.data, view);
                QObject::connect(table, &Table::linkActivated, view, &View::linkActivated);
                QObject::connect(table, &Table::imageRequested, view, &View::imageRequested);
                QObject::connect(table, &Table::heightChanged, view, [this] { reflow(); });
                node.widget = table;
            }
            else if (type == "image" && safeUrl(node.data.value("url").toString(), Resource::Image).isEmpty())
            {
                const auto alt = node.data.value("alt").toString();
                node.data = textBlock(alt.isEmpty() ? fallbackText(node.data) : alt);
            }
            else if (type == "image" || type == "grid")
            {
                auto *gallery = new Gallery(node.data, view);
                connectGallery(gallery);
                node.widget = gallery;
            }
            else if (type == "list" || type == "tabs" || type == "collapse")
            {
                // 结构项只提供标题与正文，不能按独立块分派控件。
                bool selected = false;
                for (const QJsonValue entry: node.data.value("items").toArray())
                {
                    auto &item = node.children.emplaceBack();
                    item.data = entry.toObject();
                    if (item.data.contains("type") && !(type == "collapse" && entry["type"] == "admonition"))
                    {
                        const auto text = fallbackText(item.data);
                        item.data = {{"title", text}};
                        if (type == "list")
                            item.children = parse({textBlock(text)});
                        continue;
                    }
                    item.children = parse(entry["blocks"].toArray());
                    item.selected = entry["open"].toBool();
                    if (type == "collapse")
                        prepareSpans(item);
                    if (type == "tabs" && item.selected && !selected)
                    {
                        node.selected = node.children.size() - 1;
                        selected = true;
                    }
                }
            }
            else if (type != "paragraph" && type != "anchor" && type != "rule")
                node.data = textBlock(fallbackText(node.data));
            if (node.widget)
                node.widget->hide();
        }
        return nodes;
    }

    void View::Layout::connectGallery(Gallery *gallery)
    {
        if (!gallery->isGrid())
            articleImages.append(gallery);
        QObject::connect(gallery, &Gallery::activated, view,
                         [this, gallery](int index) { preview(gallery, index); });
        QObject::connect(gallery, &Gallery::linkActivated, view, &View::linkActivated);
        QObject::connect(gallery, &Gallery::imageRequested, view, &View::imageRequested);
        QObject::connect(gallery, &Gallery::heightChanged, view, [this] { reflow(); });
    }

    void View::Layout::reflow()
    {
        auto previous = std::move(visible);
        anchors.clear();
        blockTops.clear();
        paragraphs.clear();
        plainText.clear();
        decorations.clear();
        hover = -1;
        const int bottom = qCeil(flow(roots, 0, 0, view->width()));
        for (auto *widget: previous)
            if (!visible.contains(widget))
                widget->hide();
        if (view->height() != bottom)
            view->setFixedHeight(bottom);
        view->update();
        emit view->layoutChanged();
    }

    int View::Layout::embed(Node &node, int x, int y, int width)
    {
        int height;
        if (auto *area = qobject_cast<QScrollArea *>(node.widget))
        {
            auto *label = qobject_cast<QLabel *>(area->widget());
            auto pixmap = QPixmap::fromImage(formulaImage(node.data, style.text));
            if (pixmap.isNull())
            {
                // PNG 文件头正常也可能解码失败，LaTeX 源文始终按纯文本显示。
                label->setTextFormat(Qt::PlainText);
                label->setText(label->accessibleName().isEmpty() ? View::tr("〔公式无法显示〕") : label->accessibleName());
            }
            else
            {
                pixmap.setDevicePixelRatio(32. / style.rem);
                label->setPixmap(pixmap);
            }
            label->adjustSize();
            height = label->height();
            if (label->width() > width)
                height += area->horizontalScrollBar()->sizeHint().height();
        }
        else if (auto *table = qobject_cast<Table *>(node.widget))
        {
            height = table->arrange(width, style);
            table->collectAnchors(anchors, y);
        }
        else if (auto *diagram = qobject_cast<Diagram *>(node.widget))
            height = diagram->arrange(width, style);
        else if (auto *gallery = qobject_cast<Gallery *>(node.widget))
            height = gallery->arrange(width, style);
        else
            height = node.widget->heightForWidth(width);
        node.widget->setGeometry(x, y, width, height);
        node.widget->show();
        visible.insert(node.widget);
        return y + height;
    }

    qreal View::Layout::paragraph(const Node &node, int x, qreal top, int width)
    {
        const int y = qRound(top);
        const auto &data = node.data;
        const auto id = data["id"].toString();
        if (!id.isEmpty())
            anchors.insert(id, y);
        const int level = data["type"] == "heading" ? qBound(0, data["level"].toInt(), 6) : 0;
        auto *anchor = level ? static_cast<MediaButton *>(node.widget) : nullptr;
        InlineText text(data["spans"].toArray(), style, level, false, false, anchor, &node.items);
        text.layout(width);
        text.collectAnchors(anchors, y);
        const auto frames = text.buttonFrames();
        for (int i = 0; i < node.buttons.size(); ++i)
        {
            auto *button = node.buttons[i];
            button->setGeometry(frames[i].translated(x, y));
            button->show();
            visible.insert(button);
        }
        text.place({x, y}, style);
        for (auto *gallery: node.items.images)
            visible.insert(gallery);
        for (auto *button: node.items.buttons)
            visible.insert(button);
        if (anchor)
        {
            anchor->setGeometry(frames.last().translated(x, y));
            anchor->setRevealed(false);
            anchor->show();
            visible.insert(anchor);
        }
        const auto ink = data["kind"] == "details" ? style.text : level ? style.headingInk() : style.bodyInk();
        paragraphs.append({{x, y, width, text.height()}, text, ink, int(plainText.size()), anchor});
        plainText += text.string() + '\n';
        return top + text.preciseHeight();
    }

    qreal View::Layout::flow(QList<Node> &nodes, int x, qreal position, int width, bool compact)
    {
        width = qMax(1, width);
        // 相邻块只保留较大外边距，容器首尾不额外留白。
        qreal previous = -1;
        bool followsHeading = false;
        bool previousField = false;
        for (auto &node: nodes)
        {
            const auto &data = node.data;
            const auto type = data["type"].toString();
            if (type == "anchor")
            {
                if (&nodes == &roots)
                    blockTops.append(qRound(position));
                anchors.insert(data["id"].toString(), qRound(position));
                continue;
            }
            qreal before = Gap, after = Gap;
            if (type == "paragraph" || type == "list")
                before = after = style.body.gap ? style.body.gap : compact ? Medium : ParagraphGap * style.rem;
            if (type == "heading")
                after = Small;
            if (type == "video" || type == "diagram" || type == "grid" || type == "admonition" || type == "collapse" ||
                type == "file-tree" || type == "code-tree" || data["steps"].toBool())
                before = after = Large;
            if (type == "quote")
                before = after = qRound(1.6 * style.rem);
            if (type == "image")
                before = after = data["title"].toString().isEmpty() ? 2 * style.rem : Large;
            auto *block = qobject_cast<Mdx::Atom *>(node.widget);
            if (block)
            {
                before = block->marginTop * style.rem;
                after = block->marginBottom * style.rem;
            }
            if (type == "rule")
                before = after = 3 * style.rem;
            // prose 的 h2/h3/h4 + * 消除下一块的上外边距，保留标题自身的下外边距。
            if (followsHeading && (type == "paragraph" || type == "list" || type == "mdx"))
                before = 0;
            if (previous >= 0)
                position += qMax(previous, before);
            previous = after;
            const int level = data["level"].toInt();
            followsHeading = type == "heading" && level >= 2 && level <= 4;
            // 保留小数行高和间距，直到设置 QWidget 几何位置才对齐到像素。
            const int top = qRound(position);
            if (&nodes == &roots)
                blockTops.append(top);

            if (block)
            {
                const qreal height = block->measure(width, style).height();
                block->setGeometry(x, top, width, qRound(height));
                position += height;
                block->show();
                visible.insert(block);
                previousField = false;
                continue;
            }
            if (type == "paragraph" || type == "heading" || type == "list")
            {
                position = type == "list" ? list(node, x, position, width) : paragraph(node, x, position, width);
                previousField = false;
                continue;
            }
            int y = top;
            if (type == "tabs")
                y = tabs(node, x, y, width);
            else if (type == "admonition")
                y = admonition(node, x, y, width);
            else if (node.widget)
                y = embed(node, x, y, width);
            else if (type == "collapse")
                y = collapse(node, x, y, width);
            else if (type == "field-group")
                y = fieldGroup(node, x, y, width);
            else if (type == "field")
                y = field(node, x, y, width, previousField);
            else if (type == "rule")
            {
                const QRect line(x, y++, width, 1);
                decorations.append({line, [this, line](QPainter &p) { p.fillRect(line, style.outline); }});
            }
            else if (type == "quote")
            {
                const int indent = qRound(1.25 * style.rem) + Bar;
                const int bottom = qRound(flow(node.children, x + indent, y, width - indent));
                const QRect bar(x, y, Bar, bottom - y);
                decorations.append({bar, [this, bar](QPainter &p) {
                                        p.setPen(Qt::NoPen);
                                        p.setBrush(style.primary);
                                        p.drawRoundedRect(bar, Bar / 2, Bar / 2);
                                    }});
                y = bottom;
            }
            position += y - top;
            previousField = type == "field";
        }
        return position;
    }
} // namespace Markdown
