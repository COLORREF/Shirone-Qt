#pragma once
#include <QJsonArray>
#include <QJsonObject>

namespace Markdown
{
    // 加载时只处理协议版本、封面与资源预算。目录和视图共享发布的正文块。
    class Document final
    {
    public:
        explicit Document(const QJsonObject &article);
        const QJsonArray &blocks() const
        {
            return _blocks;
        }
        bool isValid() const
        {
            return _valid;
        }

    private:
        QJsonArray _blocks;
        bool _valid = true;
    };

    enum class Resource { Link, Image, Media, Diagram };
    QString safeUrl(const QString &text, Resource purpose = Resource::Link);
    QString fallbackText(const QJsonObject &node);
    QJsonObject textBlock(const QString &text);
    QJsonObject displaySpan(QJsonObject span);
    QJsonArray displaySpans(QJsonArray spans);
} // namespace Markdown
