#ifndef SHIRONE_QT_MARKDOWN_CODEBLOCK_H
#define SHIRONE_QT_MARKDOWN_CODEBLOCK_H

#include "Style.h"
#include <QHash>
#include <QJsonObject>
#include <QWidget>
#include <memory>

class QAbstractButton;
class QScrollBar;

namespace Markdown
{
    // 输入为静态生成的高亮片段，折叠、复制和横向滚动不需要宿主参与。
    class CodeBlock final : public QWidget
    {
        Q_OBJECT

    public:
        explicit CodeBlock(const QJsonObject &block, QWidget *parent = nullptr, bool embedded = false);
        ~CodeBlock() override;
        void setStyle(const Style &style);
        int heightForWidth(int width) const override;

    signals:
        void heightChanged();

    protected:
        void paintEvent(QPaintEvent *event) override;
        void resizeEvent(QResizeEvent *event) override;
        void enterEvent(QEnterEvent *event) override;
        void leaveEvent(QEvent *event) override;
        void wheelEvent(QWheelEvent *event) override;
        void mousePressEvent(QMouseEvent *event) override;
        void mouseMoveEvent(QMouseEvent *event) override;
        void keyPressEvent(QKeyEvent *event) override;

    private:
        struct Layout;
        const Layout &layoutFor(int width) const;
        void placeControls();
        void toggleFold();
        void drawHeader(QPainter &painter, const Layout &layout) const;
        void drawLines(QPainter &painter, const Layout &layout, const QRect &clip) const;
        int cursorAt(QPoint pos) const;

        struct Section
        {
            int end;
            QAbstractButton *button;
        };

        Style _style;
        const bool _embedded;
        QAbstractButton *_copy;
        QAbstractButton *_toggle = nullptr;
        QHash<int, Section> _sections;
        QScrollBar *_scroll;
        std::unique_ptr<Layout> _layout;
        int _anchor = 0;
        int _cursor = 0;
    };
} // namespace Markdown

#endif
