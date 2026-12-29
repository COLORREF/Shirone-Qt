#pragma once
#include "Style.h"
#include <QPointer>
#include <QWidget>

namespace Markdown
{
    class TreePanel;
    class TreeDialog;

    // 放大时将整个面板移入窗口内的模态层，原位置保留布局高度与阅读锚点。
    class TreeBlock final : public QWidget
    {
        Q_OBJECT
    public:
        TreeBlock(const QJsonObject &block, const Style &style, QWidget *parent);
        void setStyle(const Style &style);
        int heightForWidth(int width) const override;

    signals:
        void heightChanged();

    private:
        void hideEvent(QHideEvent *event) override;
        TreePanel *_panel;
        QPointer<TreeDialog> _dialog;
    };
} // namespace Markdown
