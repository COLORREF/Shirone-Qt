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

            bool children(const auto &container, int depth)
            {
                for (const QJsonValue item: container)
                    if (!accepts(item, depth + 1))
                        return false;
                return true;
            }

            bool accepts(const QJsonValue &value, int depth = 0)
            {
                if (depth > 64 || --values < 0)
                    return false;
                if (value.isArray())
                    return children(value.toArray(), depth);
                if (!value.isObject())
                {
                    const auto n = value.toStringView().size();
                    if (n > 512 * 1024 || n > characters)
                        return false;
                    characters -= n;
                    return true;
                }
                const auto object = value.toObject();
                // 按会实例化控件的记录扣减预算。结构项没有 type，损坏的空项也不能无限展开。
                if (object.contains("type") || object.contains("kind") || object.contains("audio") ||
                    object.contains("abbr") || object.contains("spoilerId") || object.contains("spoiler") ||
                    object.contains("note"))
                    --nodes;
                for (const auto key: {"items", "options", "collapse"})
                    nodes -= object[key].toArray().size();
                return nodes >= 0 && children(object, depth);
            }
        };

        QJsonArray decodeArray(QJsonArray values, auto decode)
        {
            for (auto value: values)
                value = decode(value.toObject());
            return values;
        }

        // 可选字段保留缺省状态。返回值表示解码后是否有内容，必填项据此决定是否降级。
        bool decodeField(QJsonObject &data, const QString &key, auto decode)
        {
            if (!data.contains(key))
                return false;
            auto values = decodeArray(data.value(key).toArray(), decode);
            data.insert(key, values);
            return !values.isEmpty();
        }

        void limitInteger(QJsonObject &data, const QString &key, int maximum)
        {
            const int n = data.value(key).toInt();
            if (n < 0 || n > maximum)
                data.remove(key);
        }

        QString fallback(const QJsonObject &node, const QString &preferred = {})
        {
            if (!preferred.isEmpty())
                return preferred;
            // 不从未知结构推断可公开的字段，尤其不要拼接脚本、来源、属性或嵌套内容。
            const auto text = node["fallbackText"].toString().left(4096);
            return text.trimmed().isEmpty() ? QCoreApplication::translate("Markdown", "〔此处内容暂时无法显示〕")
                                            : text;
        }

        QJsonArray plain(const QString &text)
        {
            return {QJsonObject{{"text", text}}};
        }

        QJsonObject paragraph(const QString &text)
        {
            return {{"type", "paragraph"}, {"spans", plain(text)}};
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

        QJsonObject image(QJsonObject data)
        {
            // 保留坏图所在的位置和说明，不连带隐藏同一组的其他图片。
            if (data.contains("type") && data.value("type") != "image")
                return {{"url", ""}, {"alt", fallback(data)}};
            if (!allowed(data.value("url").toString(), Purpose::Image))
                return {
                    {"url", ""}, {"alt", fallback(data, data.value("alt").toString())}, {"title", data.value("title")}};
            if (data.contains("darkUrl") && !allowed(data.value("darkUrl").toString(), Purpose::Image))
                data.remove("darkUrl");
            checkLink(data);
            // 图片不能通过 columns 走图组构造路径。
            data.remove("columns");
            data.remove("aspect");
            for (const auto key: {"width", "height", "display_width", "display_height"})
                limitInteger(data, key, 32768);
            limitInteger(data, "percent", 100);
            return data;
        }

        bool validMask(const QString &mask)
        {
            if (!mask.startsWith("iVBORw0KGgo"))
                return false;
            QBuffer buffer;
            buffer.setData(QByteArray::fromBase64(mask.toLatin1()));
            buffer.open(QIODevice::ReadOnly);
            const auto size = QImageReader(&buffer, "PNG").size();
            return !size.isEmpty() && qint64(size.width()) * size.height() <= 4 * 1024 * 1024;
        }

        bool checkMask(QJsonObject &data, const QString &key)
        {
            if (!data.contains(key))
                return false;
            if (validMask(data.value(key).toString()))
                return true;
            data.remove(key);
            return false;
        }

        QJsonObject block(QJsonObject data);

        QJsonObject span(QJsonObject data)
        {
            const auto type = data.value("type");
            if (type == "image")
            {
                data = image(data);
                if (data.value("url") == "")
                    return {{"text", data.value("alt")}};
            }
            else if ((!type.isUndefined() && type != "equation") ||
                     (!data.value("text").isString() && !data.value("note").isObject()))
                return {{"text", fallback(data)}};
            else
                checkLink(data);
            if (auto note = data.value("note").toObject(); !note.isEmpty())
            {
                if (type == "image" || !decodeField(note, "blocks", block))
                    return {{"text", fallback(data)}};
                data.insert("note", note);
            }
            checkMask(data, "mask");
            checkMask(data, "whiteInk");
            limitInteger(data, "listDepth", 8);
            return data;
        }

        QJsonValue tableCell(const QJsonValue &cell)
        {
            // 合并格占位为 null，普通格可直接是行内数组，也可附带表头和跨行列信息。
            if (cell.isNull())
                return cell;
            if (cell.isArray())
                return decodeArray(cell.toArray(), span);
            auto data = cell.toObject();
            if (!data.value("spans").isArray())
                return plain(fallback(data));
            decodeField(data, "spans", span);
            return data;
        }

        bool table(QJsonObject &data)
        {
            auto rows = data.value("rows").toArray();
            if (rows.isEmpty() || rows.size() > 2048)
                return false;
            const int width = rows.first().toArray().size();
            if (!width || width > 128 || rows.size() * width > 16384)
                return false;
            for (auto row: rows)
            {
                auto cells = row.toArray();
                if (cells.size() != width)
                    return false;
                for (auto cell: cells)
                    cell = tableCell(cell);
                row = cells;
            }
            data.insert("rows", rows);
            return true;
        }

        bool code(const QJsonObject &data)
        {
            const auto lines = data["lines"].toArray();
            const int start = data["start"].toInt();
            if (lines.isEmpty() || start < 0 || start > 1000000000)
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
            const auto unavailable = [&] { return QJsonObject{{"kind", "span"}, {"text", fallback(node)}}; };
            if (kind == "Card" || kind == "div" || kind == "span" || kind == "p")
            {
                if (node.value("children").toArray().isEmpty())
                    return node.value("text").toString().isEmpty() ? unavailable() : node;
                decodeField(node, "children", atom);
                return node;
            }
            if (!leaves.contains(kind) || !node.value("children").toArray().isEmpty())
                return unavailable();
            auto props = node.value("props").toObject();
            if (kind == "Button" && node.value("text").toString().trimmed().isEmpty() &&
                props.value("label").toString().trimmed().isEmpty())
                return unavailable();
            if (kind == "Chips" || kind == "SegmentedButton")
            {
                const auto choices = props.value(kind == "Chips" ? "items" : "options").toArray();
                if (choices.isEmpty() || choices.size() > 256)
                    return unavailable();
                for (const QJsonValue choice: choices)
                    if (choice["label"].toString().trimmed().isEmpty())
                        return unavailable();
            }
            if (kind == "Skeleton")
            {
                static const QRegularExpression length(R"(^[0-9]{1,4}(?:\.[0-9]+)?(?:px|rem|%)$)");
                for (const auto key: {"width", "height", "radius"})
                {
                    const auto size = props.value(key);
                    if (size.isString() && !length.match(size.toString()).hasMatch())
                        return unavailable();
                    if (size.isDouble() && (size.toDouble() < 0 || size.toDouble() > 10000))
                        return unavailable();
                }
            }
            if (kind == "Slider")
                for (const auto key: {"min", "max", "value", "step"})
                    if (qAbs(props.value(key).toDouble()) > 1000000)
                        return unavailable();
            if (kind == "LoadingIndicator")
            {
                const int size = props.value("size").toInt(1);
                if (size < 1 || size > 1024)
                    return unavailable();
            }
            checkLink(props);
            if (node.contains("props"))
                node.insert("props", props);
            return node;
        }

        QJsonObject item(QJsonObject data, const QString &type)
        {
            // 列表项、选项卡与折叠项是结构记录，不按独立块分派控件。
            if (data.contains("type") && !(type == "collapse" && data.value("type") == "admonition"))
                data = {{"fallbackText", fallback(data)}};
            data.remove("level");
            const bool hasSpans = decodeField(data, "spans", span);
            if (type != "list")
            {
                if (data.value("title").toString().trimmed().isEmpty())
                    data.insert("title", fallback(data));
                if (!hasSpans)
                    data.insert("spans", plain(data.value("title").toString()));
            }
            if (!decodeField(data, "blocks", block))
                data.insert("blocks", QJsonArray{paragraph(fallback(data))});
            return data;
        }

        QJsonObject block(QJsonObject data)
        {
            const auto type = data.value("type").toString();
            const auto unavailable = [&] { return paragraph(fallback(data)); };
            if (type != "heading")
                data.remove("level");
            const bool text = type == "paragraph" || type == "heading";
            if (!text && type != "admonition")
                data.remove("spans");
            else if (!decodeField(data, "spans", span) && text)
                return unavailable();
            if (type == "quote" || type == "admonition" || type == "field-group" || type == "field")
            {
                if (!data.value("blocks").isArray())
                    return unavailable();
                decodeField(data, "blocks", block);
                return data;
            }
            data.remove("blocks");
            if (text)
            {
                const int level = data.value("level").toInt();
                if (type == "heading" && (level < 1 || level > 6 || data.value("id").toString().isEmpty()))
                {
                    data.insert("type", "paragraph");
                    data.remove("level");
                }
                return data;
            }
            if (type == "list" || type == "tabs" || type == "collapse")
            {
                if (!decodeField(data, "items", [&](const QJsonObject &entry) { return item(entry, type); }))
                    return unavailable();
                if (data.value("start").toInt() > 1000000000)
                    data.remove("start");
            }
            else if (type == "image")
            {
                data = image(data);
                if (data.value("url") == "")
                    return paragraph(data.value("alt").toString());
            }
            else if (type == "grid")
            {
                const int columns = data.value("columns").toInt();
                const double aspect = data.value("aspect").toDouble(1.6);
                if (columns < 1 || columns > 6 || aspect < .01 || aspect > 100 || !decodeField(data, "images", image))
                    return unavailable();
            }
            else if (type == "mdx")
                data.insert("root", atom(data.value("root").toObject()));
            else if (type == "github")
            {
                static const QRegularExpression repository(R"(^[a-zA-Z0-9_.-]+/[a-zA-Z0-9_.-]+$)");
                const auto repo = data.value("repo").toString();
                const auto parts = repo.split('/');
                if (!repository.match(repo).hasMatch() || parts.contains("..") || parts.contains("."))
                    return unavailable();
            }
            else if (type == "video")
                return video(data) ? data : unavailable();
            else if (type == "code")
                return code(data) ? data : unavailable();
            else if (type == "equation")
            {
                if (!checkMask(data, "mask"))
                    return paragraph(fallback(data, data.value("text").toString()));
                checkMask(data, "whiteInk");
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
                    const QJsonArray lines{QJsonObject{{"spans", plain(fallback(data))}}};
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
                limitInteger(data, "selected", files.size() - 1);
                const auto height = data.value("height").toDouble(1);
                if (height <= 0 || height > 10000)
                    data.remove("height");
            }
            else if (type == "table")
                return table(data) ? data : unavailable();
            else if (type != "rule" && (type != "anchor" || data.value("id").toString().isEmpty()))
                return unavailable();
            return data;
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
