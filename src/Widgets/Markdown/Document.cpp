#include "Document.h"
#include <QCoreApplication>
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
                if (object.contains("type") || object.contains("audio") || object.contains("abbr") ||
                    object.contains("spoilerId") || object.contains("spoiler") || object.contains("note"))
                    --nodes;
                for (const auto key: {"items", "options", "collapse", "children"})
                    nodes -= object[key].toArray().size();
                for (const auto key: {"blocks", "images"})
                    for (const QJsonValue child: object[key].toArray())
                        if (child["type"].isUndefined())
                            --nodes;
                return nodes >= 0 && children(object, depth);
            }
        };
    } // namespace

    QString fallbackText(const QJsonObject &node)
    {
        // 未知节点只允许读取明确公开的纯文本。
        const auto text = node["fallbackText"].toString().left(4096);
        return text.trimmed().isEmpty() ? QCoreApplication::translate("Markdown", "〔此处内容暂时无法显示〕") : text;
    }

    QJsonObject textBlock(const QString &text)
    {
        return {{"type", "paragraph"}, {"spans", QJsonArray{QJsonObject{{"text", text}}}}};
    }

    QString safeUrl(const QString &text, Resource purpose)
    {
        if (text.isEmpty() || text.size() > 4096 || text.contains('\\') || text.startsWith("//"))
            return {};
        const QUrl url(text, QUrl::StrictMode);
        if (!url.isValid() || !url.userInfo().isEmpty())
            return {};
        if (url.isRelative())
        {
            const auto path = url.path();
            if (!url.authority().isEmpty() || path.startsWith("//") || path.contains('\\'))
                return {};
            if (purpose != Resource::Link && (path.isEmpty() || path.split('/').contains("..")))
                return {};
            return purpose == Resource::Media && !text.startsWith('/') ? QString() : text;
        }
        if (purpose == Resource::Link && url.scheme() == "mailto")
            return text;
        if (purpose == Resource::Diagram || url.host().isEmpty())
            return {};
        return url.scheme() == "https" || (purpose != Resource::Media && url.scheme() == "http") ? text : QString();
    }

    QJsonObject displaySpan(QJsonObject span)
    {
        const auto type = span.value("type");
        if (!type.isUndefined() && type != "image" && type != "equation")
            return {{"text", fallbackText(span)}};
        if (type == "image" && safeUrl(span.value("url").toString(), Resource::Image).isEmpty())
        {
            const auto alt = span.value("alt").toString();
            return {{"text", alt.isEmpty() ? fallbackText(span) : alt}};
        }
        const bool audio = span.value("audio").toBool();
        if ((audio || span.contains("href")) &&
            safeUrl(span.value("href").toString(), audio ? Resource::Media : Resource::Link).isEmpty())
        {
            span.remove("href");
            span.remove("audio");
        }
        return span;
    }

    QJsonArray displaySpans(QJsonArray spans)
    {
        for (int i = 0; i < spans.size(); ++i)
        {
            const auto raw = spans.at(i).toObject();
            const auto content = displaySpan(raw);
            if (content != raw)
                spans[i] = content;
        }
        return spans;
    }

    Document::Document(const QJsonObject &article)
    {
        const auto version = article["schemaVersion"];
        if (!version.isUndefined() && version.toInt() != 1)
        {
            _blocks.append(textBlock(QCoreApplication::translate("Markdown", "正文格式不受支持，请升级阅读器。")));
            if (!article["fallbackText"].toString().trimmed().isEmpty())
                _blocks.append(textBlock(fallbackText(article)));
            return;
        }
        if (!article["blocks"].isArray())
        {
            _valid = false;
            return;
        }

        Budget budget;
        const auto limit = textBlock(QCoreApplication::translate("Markdown", "〔此处内容超出阅读器限制〕"));
        auto append = [&](const QJsonValue &value) {
            _blocks.append(budget.accepts(value) ? value : QJsonValue(limit));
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
                _blocks.append(limit);
                break;
            }
            append(value);
        }
    }
} // namespace Markdown
