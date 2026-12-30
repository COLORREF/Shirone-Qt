#pragma once

#include "View.h"
#include "InlineText.h"
#include <QHash>
#include <QJsonObject>
#include <QSet>
#include <QPointer>

class QAbstractButton;

namespace Markdown
{
    class MediaButton;
    class Gallery;
    class Lightbox;
    class NotePopup;

    // 文档节点及子控件跨重排保留，文本位置、装饰和点击区域按当前宽度重新计算。
    class View::Layout
    {
    public:
        explicit Layout(View *owner) :
            view(owner)
        {}
        struct Node
        {
            QJsonObject data;
            QList<Node> children;
            QWidget *widget = nullptr;
            QList<QAbstractButton *> buttons;
            int selected = 0;
            InlineItems items;
        };
        struct Paragraph
        {
            QRect bounds;
            InlineText text;
            QColor color;
            int offset;
            MediaButton *anchor;
        };
        struct Action
        {
            QRect bounds;
            std::function<void()> run;
            QString tooltip{};
        };
        struct Decoration
        {
            QRect bounds;
            std::function<void(QPainter &)> paint;
        };

        QList<Node> parse(const QJsonArray &blocks);
        void reflow();
        bool reveal(Node &node, const QString &id);
        void connectGallery(Gallery *gallery);
        void preview(Gallery *source, int index);
        QList<Gallery *> articleImages;
        QPointer<Lightbox> lightbox;
        QPointer<NotePopup> note;
        qreal flow(QList<Node> &nodes, int x, qreal y, int width, bool compact = false);
        qreal paragraph(const Node &node, int x, qreal y, int width);
        int fieldGroup(Node &node, int x, int y, int width);
        int field(Node &node, int x, int y, int width, bool separated);
        qreal list(Node &node, int x, qreal y, int width);
        int admonition(Node &node, int x, int y, int width);
        int tabs(Node &node, int x, int y, int width);
        int collapse(Node &node, int x, int y, int width);
        int embed(Node &node, int x, int y, int width);
        void hoverAt(QPoint point);
        int cursorAt(QPoint point) const;
        void activate(QPoint point);

        View *view;
        Style style;
        bool embedPlatformVideos = false;
        QList<Node> roots;
        QSet<QWidget *> visible;
        QMultiHash<QString, MediaButton *> speakers;
        QHash<QString, int> anchors;
        QList<int> blockTops;
        QHash<QString, QString> tabValues;
        QList<Paragraph> paragraphs;
        QList<Decoration> decorations;
        QList<Action> actions;
        QString plainText;
        int hover = -1, start = 0, cursor = 0;
        QPoint press;
    };
} // namespace Markdown
