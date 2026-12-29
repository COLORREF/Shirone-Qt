#pragma once
#include "Style.h"
#include <QTreeWidget>

namespace Markdown
{
    // 原生树管理折叠、键盘焦点和滚动，文件树与代码导航只在行样式和选择行为上有区别。
    class TreeNavigation final : public QTreeWidget
    {
        Q_OBJECT
    public:
        TreeNavigation(const QJsonObject &block, const Style &style, QWidget *parent);
        int measure(int width);

    signals:
        void fileSelected(int index);

    private:
        void drawRow(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
        void keyPressEvent(QKeyEvent *event) override;
        void mouseMoveEvent(QMouseEvent *event) override;
        void activate(QTreeWidgetItem *item);
        const Style &_style;
        const bool _code;
        QList<QTreeWidgetItem *> _visibleFiles;
        QTreeWidgetItem *_active = nullptr;
    };
} // namespace Markdown
