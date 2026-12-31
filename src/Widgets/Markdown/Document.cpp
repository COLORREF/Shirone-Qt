#include "Document.h"
#include <QBuffer>
#include <QCoreApplication>
#include <QImageReader>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>

namespace Markdown
{
    namespace
    {
        // 对已经收到的 JSON 限制渲染成本。在任何控件创建前检查，未知字段也计入预算。
        struct Budget
        {
            int values = 262144;
            qsizetype characters = 4 * 1024 * 1024;
            int nodes = 8192;

            bool accepts(const QJsonValue &value, int depth = 0)
            {
                if (depth > 64 || --values < 0)
                    return false;
                if (value.isObject())
                {
                    const auto object = value.toObject();
                    // 按会实例化控件的记录扣减预算。结构项没有 type，损坏的空项也不能无限展开。
                    if (object.contains("type") || object.contains("kind") || object.contains("audio") ||
                        object.contains("abbr") || object.contains("spoilerId") || object.contains("spoiler") ||
                        object.contains("note"))
                        --nodes;
                    for (const auto key: {"items", "options", "collapse"})
                        nodes -= object[key].toArray().size();
                    if (nodes < 0)
                        return false;
                    for (auto it = object.begin(); it != object.end(); ++it)
                        if (!accepts(it.value(), depth + 1))
                            return false;
                }
                else if (value.isArray())
                {
                    for (const QJsonValue item: value.toArray())
                        if (!accepts(item, depth + 1))
                            return false;
                }
                else if (value.isString())
                {
                    const auto n = value.toStringView().size();
                    if (n > 512 * 1024 || n > characters)
                        return false;
                    characters -= n;
                }
                return true;
            }
        };

        QString fallback(const QJsonObject &node)
        {
            // 不从未知结构推断可公开的字段，尤其不要拼接脚本、来源、属性或嵌套内容。
            const auto text = node["fallbackText"].toString().left(4096);
            return text.trimmed().isEmpty() ? QCoreApplication::translate("Markdown", "〔此处内容暂时无法显示〕")
                                            : text;
        }

        QJsonObject paragraph(const QString &text)
        {
            return {{"type", "paragraph"}, {"spans", QJsonArray{QJsonObject{{"text", text}}}}};
        }

        enum class Purpose
        {
            Link,
            Image,
            Media,
            Diagram
        };

        bool allowed(const QString &text, Purpose purpose)
        {
            if (text.isEmpty() || text.size() > 4096 || text.contains('\\') || text.startsWith("//"))
                return false;
            const QUrl url(text, QUrl::StrictMode);
            if (!url.isValid() || !url.userInfo().isEmpty())
                return false;
            if (url.isRelative())
            {
                const auto path = url.path();
                if (!url.authority().isEmpty() || path.startsWith("//") || path.contains('\\'))
                    return false;
                if (purpose == Purpose::Link)
                    return true;
                return !path.isEmpty() && !path.split('/').contains("..") &&
                       (purpose != Purpose::Media || text.startsWith('/'));
            }
            if (purpose == Purpose::Link && url.scheme() == "mailto")
                return true;
            return purpose != Purpose::Diagram && !url.host().isEmpty() &&
                   (url.scheme() == "https" || (purpose != Purpose::Media && url.scheme() == "http"));
        }

        void checkLink(QJsonObject &data)
        {
            if (data.contains("href") &&
                !allowed(data.value("href").toString(), data.value("audio").toBool() ? Purpose::Media : Purpose::Link))
                data.remove("href");
            if (!data.contains("href"))
                data.remove("audio");
        }

        bool image(QJsonObject &data)
        {
            if (!allowed(data.value("url").toString(), Purpose::Image))
                return false;
            if (data.contains("darkUrl") && !allowed(data.value("darkUrl").toString(), Purpose::Image))
                data.remove("darkUrl");
            checkLink(data);
            // 图片不能通过 columns 走图组构造路径。
            data.remove("columns");
            data.remove("aspect");
            for (const auto key: {"width", "height", "display_width", "display_height"})
            {
                const int n = data.value(key).toInt();
                if (n < 0 || n > 32768)
                    data.remove(key);
            }
            if (const int n = data.value("percent").toInt(); n < 0 || n > 100)
                data.remove("percent");
            return true;
        }

        bool validMask(const QJsonValue &mask)
        {
            if (!mask.toString().startsWith("iVBORw0KGgo"))
                return false;
            QBuffer buffer;
            buffer.setData(QByteArray::fromBase64(mask.toString().toLatin1()));
            buffer.open(QIODevice::ReadOnly);
            const auto size = QImageReader(&buffer, "PNG").size();
            return !size.isEmpty() && qint64(size.width()) * size.height() <= 4 * 1024 * 1024;
        }

        QJsonArray blocks(const QJsonArray &source);

        QJsonArray spans(const QJsonArray &source)
        {
            QJsonArray result;
            for (const auto value: source)
            {
                auto span = value.toObject();
                const auto type = span.value("type");
                if (type == "image")
                {
                    if (!image(span))
                        span = {{"text", span.value("alt").toString().isEmpty() ? fallback(span) : span.value("alt")}};
                }
                else if ((!type.isUndefined() && type != "equation") ||
                         (!span.value("text").isString() && !span.value("note").isObject()))
                    span = {{"text", fallback(span)}};
                checkLink(span);
                if (auto note = span.value("note").toObject(); !note.isEmpty())
                {
                    const auto body = blocks(note.value("blocks").toArray());
                    if (body.isEmpty() || type == "image")
                        span = {{"text", fallback(span)}};
                    else
                    {
                        note.insert("blocks", body);
                        span.insert("note", note);
                    }
                }
                if (span.contains("mask") && !validMask(span.value("mask")))
                    span.remove("mask");
                if (span.contains("whiteInk") && !validMask(span.value("whiteInk")))
                    span.remove("whiteInk");
                if (const int depth = span.value("listDepth").toInt(); depth < 0 || depth > 8)
                    span.remove("listDepth");
                result.append(span);
            }
            return result;
        }

        bool table(QJsonObject &data)
        {
            const auto source = data.value("rows").toArray();
            if (source.isEmpty() || source.size() > 2048)
                return false;
            const int width = source.first().toArray().size();
            if (!width || width > 128 || source.size() * width > 16384)
                return false;
            QJsonArray rows;
            for (const auto row: source)
            {
                const auto cells = row.toArray();
                if (cells.size() != width)
                    return false;
                QJsonArray line;
                for (const QJsonValue cell: cells)
                {
                    if (cell.isNull())
                        line.append(cell);
                    else if (cell.isArray())
                        line.append(spans(cell.toArray()));
                    else if (cell["spans"].isArray())
                    {
                        auto item = cell.toObject();
                        item.insert("spans", spans(cell["spans"].toArray()));
                        line.append(item);
                    }
                    else
                        line.append(QJsonArray{QJsonObject{{"text", fallback(cell.toObject())}}});
                }
                rows.append(line);
            }
            data.insert("rows", rows);
            return true;
        }

        bool code(const QJsonObject &data)
        {
            const auto lines = data["lines"].toArray();
            if (lines.isEmpty() || data["start"].toInt() < 0 || data["start"].toInt() > 1000000000)
                return false;
            for (const QJsonValue line: lines)
            {
                if (!line["spans"].isArray())
                    return false;
                for (const QJsonValue span: line["spans"].toArray())
                    if (!span["text"].isString())
                        return false;
            }
            for (const QJsonValue range: data["collapse"].toArray())
                if (range[0].toInt() < 1 || range[1].toInt() < range[0].toInt() || range[1].toInt() > lines.size())
                    return false;
            return true;
        }

        bool treeItems(const QJsonArray &items, int files)
        {
            for (const QJsonValue item: items)
            {
                if (item["name"].toString().isEmpty())
                    return false;
                if (item["items"].isArray())
                {
                    if (!item["file"].isUndefined() || !treeItems(item["items"].toArray(), files))
                        return false;
                }
                else if (files && (item["file"].toInt(-1) < 0 || item["file"].toInt() >= files))
                    return false;
            }
            return true;
        }

        bool video(QJsonObject &data)
        {
            const auto provider = data.value("provider").toString();
            const auto src = data.value("src").toString();
            const auto href = data.value("href").toString();
            if (!allowed(src, Purpose::Media) || !allowed(href, Purpose::Media))
                return false;
            if (data.contains("logo_url") && !allowed(data.value("logo_url").toString(), Purpose::Image))
                data.remove("logo_url");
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

        QJsonObject atom(QJsonObject node)
        {
            static const QSet<QString> leaves{
                "AccentBar",         "Badge",  "Divider",  "Skeleton",        "LoadingIndicator",
                "ProgressIndicator", "Button", "Chips",    "SegmentedButton", "Switch",
                "Checkbox",          "Slider", "TextField"};
            const auto kind = node.value("kind").toString();
            const QJsonObject text{{"kind", "span"}, {"text", fallback(node)}};
            const auto children = node.value("children").toArray();
            if (kind == "Card" || kind == "div" || kind == "span" || kind == "p")
            {
                if (children.isEmpty())
                    return node.value("text").toString().isEmpty() ? text : node;
                QJsonArray safe;
                for (const auto child: children)
                    safe.append(atom(child.toObject()));
                node.insert("children", safe);
                return node;
            }
            if (!leaves.contains(kind) || !children.isEmpty())
                return text;
            auto props = node.value("props").toObject();
            if (kind == "Button" && node.value("text").toString().trimmed().isEmpty() &&
                props.value("label").toString().trimmed().isEmpty())
                return text;
            if (kind == "Chips" || kind == "SegmentedButton")
            {
                const auto choices = props.value(kind == "Chips" ? "items" : "options").toArray();
                if (choices.isEmpty() || choices.size() > 256)
                    return text;
                for (const QJsonValue choice: choices)
                    if (choice["label"].toString().trimmed().isEmpty())
                        return text;
            }
            if (kind == "Skeleton")
            {
                static const QRegularExpression length(R"(^[0-9]{1,4}(?:\.[0-9]+)?(?:px|rem|%)$)");
                for (const auto key: {"width", "height", "radius"})
                {
                    const auto size = props.value(key);
                    if (size.isString() && !length.match(size.toString()).hasMatch())
                        return text;
                    if (size.isDouble() && (size.toDouble() < 0 || size.toDouble() > 10000))
                        return text;
                }
            }
            if (kind == "Slider")
                for (const auto key: {"min", "max", "value", "step"})
                    if (qAbs(props.value(key).toDouble()) > 1000000)
                        return text;
            if (kind == "LoadingIndicator")
            {
                const int size = props.value("size").toInt(1);
                if (size < 1 || size > 1024)
                    return text;
            }
            checkLink(props);
            if (node.contains("props"))
                node.insert("props", props);
            return node;
        }

        QJsonObject block(QJsonObject data)
        {
            const auto type = data.value("type").toString();
            const auto unavailable = [&] { return paragraph(fallback(data)); };
            if (type != "heading")
                data.remove("level");
            if (type == "paragraph" || type == "heading" || type == "admonition")
            {
                if (data.contains("spans"))
                    data.insert("spans", spans(data.value("spans").toArray()));
                if (type != "admonition" && data.value("spans").toArray().isEmpty())
                    return unavailable();
            }
            else
                data.remove("spans");
            if (type == "quote" || type == "admonition" || type == "field-group" || type == "field")
            {
                if (!data.value("blocks").isArray())
                    return unavailable();
                data.insert("blocks", blocks(data.value("blocks").toArray()));
                return data;
            }
            data.remove("blocks");
            if (type == "heading")
            {
                const int level = data.value("level").toInt();
                if (level < 1 || level > 6 || data.value("id").toString().isEmpty())
                {
                    data.insert("type", "paragraph");
                    data.remove("level");
                }
            }
            else if (type == "list" || type == "tabs" || type == "collapse")
            {
                QJsonArray items;
                for (const auto value: data.value("items").toArray())
                {
                    // 列表项、选项卡与折叠项是结构记录，不按独立块分派控件。
                    auto item = value.toObject();
                    if (item.contains("type") && !(type == "collapse" && item.value("type") == "admonition"))
                        item = {{"fallbackText", fallback(item)}};
                    item.remove("level");
                    if (item.contains("spans"))
                        item.insert("spans", spans(item.value("spans").toArray()));
                    if (type != "list")
                    {
                        if (item.value("title").toString().trimmed().isEmpty())
                            item.insert("title", fallback(item));
                        if (item.value("spans").toArray().isEmpty())
                            item.insert("spans", QJsonArray{QJsonObject{{"text", item.value("title")}}});
                    }
                    auto body = blocks(item.value("blocks").toArray());
                    if (body.isEmpty())
                        body.append(paragraph(fallback(item)));
                    item.insert("blocks", body);
                    items.append(item);
                }
                if (items.isEmpty())
                    return unavailable();
                data.insert("items", items);
                if (data.value("start").toInt() > 1000000000)
                    data.remove("start");
            }
            else if (type == "image")
            {
                if (!image(data))
                {
                    const auto alt = data.value("alt").toString();
                    return alt.isEmpty() ? unavailable() : paragraph(alt);
                }
            }
            else if (type == "grid")
            {
                const int columns = data.value("columns").toInt();
                const double aspect = data.value("aspect").toDouble(1.6);
                QJsonArray images;
                for (const auto entry: data.value("images").toArray())
                {
                    auto tile = entry.toObject();
                    if (tile.contains("type") && tile.value("type") != "image")
                        tile = {{"url", ""}, {"alt", fallback(tile)}};
                    else if (!image(tile))
                    {
                        // 保留坏图所在的位置和说明，不连带隐藏同一组的其他图片。
                        const auto alt = tile.value("alt").toString();
                        tile = {
                            {"url", ""}, {"alt", alt.isEmpty() ? fallback(tile) : alt}, {"title", tile.value("title")}};
                    }
                    images.append(tile);
                }
                if (images.isEmpty() || columns < 1 || columns > 6 || aspect < .01 || aspect > 100)
                    return unavailable();
                data.insert("images", images);
            }
            else if (type == "mdx")
                data.insert("root", atom(data.value("root").toObject()));
            else if (type == "github")
            {
                static const QRegularExpression repository(R"(^[a-zA-Z0-9_.-]+/[a-zA-Z0-9_.-]+$)");
                const auto repo = data.value("repo").toString();
                if (!repository.match(repo).hasMatch() || repo.split('/').contains("..") ||
                    repo.split('/').contains("."))
                    return unavailable();
            }
            else if (type == "video")
            {
                if (!video(data))
                    return unavailable();
            }
            else if (type == "code")
            {
                if (!code(data))
                    return unavailable();
            }
            else if (type == "equation")
            {
                if (!validMask(data.value("mask")))
                {
                    const auto latex = data.value("text").toString();
                    return latex.isEmpty() ? unavailable() : paragraph(latex);
                }
                if (data.contains("whiteInk") && !validMask(data.value("whiteInk")))
                    data.remove("whiteInk");
            }
            else if (type == "diagram")
            {
                const auto source = data.value("fallback").toObject();
                const bool hasCode = source["type"] == "code" && code(source);
                const auto w = data.value("width").toDouble(), h = data.value("height").toDouble();
                if (w <= 0 || h <= 0 || w > 32768 || h > 32768 ||
                    !allowed(data.value("url").toString(), Purpose::Diagram))
                    return hasCode ? block(source) : unavailable();
                if (!hasCode)
                {
                    const QJsonArray line{QJsonObject{{"text", fallback(data)}}};
                    const QJsonArray lines{QJsonObject{{"spans", line}}};
                    data.insert("fallback", QJsonObject{{"type", "code"}, {"lines", lines}, {"numbers", false}});
                }
            }
            else if (type == "file-tree" || type == "code-tree")
            {
                const auto files = data.value("files").toArray();
                const auto items = data.value("items").toArray();
                if (items.isEmpty() || !treeItems(items, files.size()) || (type == "code-tree") != !files.isEmpty())
                    return unavailable();
                for (const auto file: files)
                    if (!code(file.toObject()))
                        return unavailable();
                const int selected = data.value("selected").toInt();
                if (selected < 0 || selected >= files.size())
                    data.remove("selected");
                const auto height = data.value("height").toDouble(1);
                if (height <= 0 || height > 10000)
                    data.remove("height");
            }
            else if (type == "table")
            {
                if (!table(data))
                    return unavailable();
            }
            else if (type != "paragraph" && type != "rule" &&
                     (type != "anchor" || data.value("id").toString().isEmpty()))
                return unavailable();
            return data;
        }

        QJsonArray blocks(const QJsonArray &source)
        {
            QJsonArray result;
            for (const auto value: source)
                result.append(block(value.toObject()));
            return result;
        }
    } // namespace

    Document::Document(const QJsonObject &article)
    {
        const auto version = article["schemaVersion"];
        if (!version.isUndefined() && version.toInt() != 1)
        {
            _blocks.append(paragraph(QCoreApplication::translate("Markdown", "正文格式不受支持，请升级阅读器。")));
            if (!article["fallbackText"].toString().trimmed().isEmpty())
                _blocks.append(paragraph(fallback(article)));
            return;
        }
        if (!article["blocks"].isArray())
        {
            _valid = false;
            return;
        }

        Budget budget;
        const auto limit = [] {
            return paragraph(QCoreApplication::translate("Markdown", "〔此处内容超出阅读器限制〕"));
        };
        auto append = [&](const QJsonValue &value) {
            _blocks.append(budget.accepts(value) ? block(value.toObject()) : limit());
        };
        if (article["cover"].isObject())
        {
            auto cover = article["cover"].toObject();
            cover.insert("type", "image");
            append(cover);
        }
        for (const auto value: article["blocks"].toArray())
        {
            if (_blocks.size() >= 4096 || budget.values <= 0 || budget.nodes <= 0)
            {
                _blocks.append(limit());
                break;
            }
            append(value);
        }
    }
} // namespace Markdown
