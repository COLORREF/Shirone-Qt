#pragma once

#include "../Style.h"
#include <QJsonObject>
#include <QWidget>

namespace Markdown::Mdx
{
    // 正文重排只更新主题和可用宽度。控件实例保留输入内容、选中项与焦点。
    class Atom : public QWidget
    {
        Q_OBJECT
    public:
        explicit Atom(QWidget *parent) :
            QWidget(parent)
        {}
        virtual QSizeF measure(int available, const Style &style) = 0;
        // 外边距以 rem 表示。普通文档流合并相邻外边距，弹性盒按顺序累加。
        qreal marginTop = 0, marginBottom = 0;

    signals:
        void heightChanged();
        void linkActivated(const QString &href);
    };
} // namespace Markdown::Mdx
