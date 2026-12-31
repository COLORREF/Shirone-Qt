#pragma once
#include <QJsonArray>
#include <QJsonObject>

namespace Markdown
{
    // 入口处理协议兼容与局部降级。目录和视图共享同一份已解码的正文。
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
} // namespace Markdown
