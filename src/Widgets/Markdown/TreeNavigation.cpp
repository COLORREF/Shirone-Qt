#include "TreeNavigation.h"
#include "TreeStyle.h"
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonObject>
#include <QKeyEvent>
#include <QPainter>
#include <QScroller>

namespace Markdown
{
    using namespace TreeStyle;
    namespace
    {
        struct Symbol
        {
            Icon icon;
            QColor Style::*tone;
        };

        Symbol symbol(const QString &name, bool folder, bool simple)
        {
            constexpr Symbol file{Icon::TreeFile, &Style::muted};
            if (folder)
                return {Icon::TreeFolder, &Style::primary};
            if (simple)
                return file;

            // 参考 file-tree-icons.mjs，先匹配完整文件名，再按扩展名选图标和调色板角色。
            static const QHash<QString, Symbol> exact = {{"package.json", {Icon::Npm, &Style::error}},
                                                         {".gitignore", {Icon::Git, &Style::tertiary}},
                                                         {"dockerfile", {Icon::Docker, &Style::primary}}};
            constexpr Symbol ts{Icon::TypeScript, &Style::primary}, js{Icon::JavaScript, &Style::secondary};
            constexpr Symbol json{Icon::DataObject, &Style::tertiary}, md{Icon::MarkdownFile, &Style::primary};
            constexpr Symbol styl{Icon::Stylus, &Style::tertiary}, html{Icon::Html5, &Style::error};
            constexpr Symbol rust{Icon::Rust, &Style::error}, sh{Icon::Bash, &Style::secondary};
            constexpr Symbol yaml{Icon::Yaml, &Style::error};
            static const QHash<QString, Symbol> extensions = {{"ts", ts},
                                                              {"mts", ts},
                                                              {"cts", ts},
                                                              {"tsx", ts},
                                                              {"js", js},
                                                              {"mjs", js},
                                                              {"cjs", js},
                                                              {"jsx", js},
                                                              {"json", json},
                                                              {"json5", json},
                                                              {"md", md},
                                                              {"mdx", md},
                                                              {"styl", styl},
                                                              {"stylus", styl},
                                                              {"html", html},
                                                              {"htm", html},
                                                              {"rs", rust},
                                                              {"rust", rust},
                                                              {"sh", sh},
                                                              {"bash", sh},
                                                              {"yml", yaml},
                                                              {"yaml", yaml},
                                                              {"svelte", {Icon::Svelte, &Style::error}},
                                                              {"astro", {Icon::Astro, &Style::tertiary}},
                                                              {"vue", {Icon::Vue, &Style::secondary}},
                                                              {"css", {Icon::Css, &Style::primary}},
                                                              {"py", {Icon::Python, &Style::primary}},
                                                              {"go", {Icon::Go, &Style::primary}},
                                                              {"svg", {Icon::Svg, &Style::tertiary}}};
            const auto key = name.toLower();
            if (auto it = exact.constFind(key); it != exact.cend())
                return it.value();
            return key.contains('.') ? extensions.value(key.section('.', -1), file) : file;
        }

        struct Entry final : QTreeWidgetItem
        {
            Entry(QTreeWidgetItem *parent, const QJsonObject &item, int level, bool simple) :
                QTreeWidgetItem(parent, {item["name"].toString()}),
                depth(level),
                file(item["file"].toInt(-1)),
                folder(item.contains("items")),
                bold(folder || item["bold"].toBool()),
                comment(item["comment"].toString()),
                icon(symbol(text(0), folder, simple))
            {
                if (item["status"] == "added")
                    diff = "+";
                else if (item["status"] == "deleted")
                    diff = "-";
                setData(0, Qt::AccessibleDescriptionRole, diff + " " + comment);
            }

            int depth, file;
            bool folder, bold;
            QString comment, diff;
            Symbol icon;
            int indent = 0, commentWidth = 0;

            QFont fontFor(const Style &style, bool code, bool active) const
            {
                QFont font = code && folder ? style.font : style.mono;
                font.setPixelSize(code ? SmallSize : LabelSize);
                font.setWeight(active ? QFont::Bold : bold ? QFont::DemiBold : QFont::Normal);
                font.setUnderline(active);
                font.setStrikeOut(diff == "-");
                return font;
            }
        };

        QFont caption(const Style &style)
        {
            QFont font = style.font;
            font.setPixelSize(SmallSize);
            font.setItalic(true);
            return font;
        }

        int textHeight(const QFont &font, int width, const QString &text)
        {
            return QFontMetrics(font).boundingRect(0, 0, qMax(1, width), 0, Qt::TextWrapAnywhere, text).height();
        }
    } // namespace

    TreeNavigation::TreeNavigation(const QJsonObject &block, const Style &style, QWidget *parent) :
        QTreeWidget(parent),
        _style(style),
        _code(block["type"] == "code-tree")
    {
        setFrameShape(QFrame::NoFrame);
        setRootIsDecorated(false);
        setIndentation(0);
        setHeaderHidden(true);
        header()->setMinimumSectionSize(1);
        setExpandsOnDoubleClick(false);
        setSelectionMode(NoSelection);
        setVerticalScrollMode(ScrollPerPixel);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setMouseTracking(true);
        viewport()->setAttribute(Qt::WA_Hover);
        viewport()->setAutoFillBackground(false);
        if (_code)
            QScroller::grabGesture(viewport(), QScroller::TouchGesture);

        const bool simple = block["icon"] == "simple";
        const auto add = [&](auto &self, QTreeWidgetItem *parent, const QJsonArray &items, int depth) -> void {
            for (const QJsonValue value: items)
            {
                auto *row = new Entry(parent, value.toObject(), depth, simple);
                if (row->file == block["selected"].toInt())
                    _active = row;
                if (row->folder)
                {
                    self(self, row, value["items"].toArray(), depth + 1);
                    row->setExpanded(!value["closed"].toBool());
                }
            }
        };
        add(add, invisibleRootItem(), block["items"].toArray(), 0);
        if (_active)
            setCurrentItem(_active);
        connect(this, &QTreeWidget::itemClicked, this, &TreeNavigation::activate);
    }

    int TreeNavigation::measure(int width)
    {
        const int step = _code ? NavIndent : Indent;
        const int available = width - 2 * (_code ? Padding : Gap) - (_code ? 2 : 3) * (Glyph + Gap);
        const bool comments = !_code && window()->width() >= CommentBreakpoint;
        int height = 0;
        _visibleFiles.clear();
        const auto visit = [&](auto &self, QTreeWidgetItem *parent) -> void {
            for (int i = 0; i < parent->childCount(); ++i)
            {
                auto *item = static_cast<Entry *>(parent->child(i));
                if (item->file >= 0)
                    _visibleFiles.append(item);
                item->indent = qMin(step * item->depth, qMax(0, available - 4 * _style.rem));
                const int space = available - item->indent;
                item->commentWidth = comments && !item->comment.isEmpty() ? qRound(space * CommentFraction) : 0;
                const int nameWidth = space - item->commentWidth - Gap;
                int h = textHeight(item->fontFor(_style, _code, item == _active), nameWidth, item->text(0));
                if (item->commentWidth)
                    h = qMax(h, textHeight(caption(_style), item->commentWidth, item->comment));
                const QSize hint(1, qMax(_code ? NavRow : Row, h + 2 * Gap));
                if (item->sizeHint(0) != hint)
                    item->setSizeHint(0, hint);
                height += hint.height();
                if (item->isExpanded())
                    self(self, item);
            }
        };
        visit(visit, invisibleRootItem());
        viewport()->update();
        return height;
    }

    void TreeNavigation::drawRow(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const
    {
        auto *item = static_cast<Entry *>(itemFromIndex(index));
        const bool active = item == _active;
        const auto &s = _style;
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const auto row = option.rect.adjusted(item->indent, 0, 0, 0);
        p->setPen(QPen(s.outline, 1, Qt::DashLine));
        for (int x = row.left() - (_code ? Gap : Padding); x >= 0; x -= _code ? NavIndent : Indent)
            p->drawLine(x, row.top(), x, row.bottom());

        QColor ink = active ? s.primary : _code ? s.muted : s.text;
        QColor bg = s.text;
        if (!item->diff.isEmpty())
        {
            bg = ink = item->diff == "+" ? s.primary : s.error;
            bg.setAlphaF(item->diff == "+" ? Added : Deleted);
        }
        else
            bg.setAlphaF(option.state & QStyle::State_MouseOver ? Hover : active ? Selected : 0.);
        const bool focus = currentItem() == item && hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange);
        p->setPen(focus ? QPen(s.primary, 2) : QPen(Qt::NoPen));
        p->setBrush(bg);
        p->drawRoundedRect(row.adjusted(1, 1, -1, -1), RowRadius, RowRadius);

        const int pad = _code ? Padding : Gap;
        int x = row.left() + pad;
        const int y = row.top() + (row.height() - Glyph) / 2;
        if (s.icon && item->childCount())
        {
            p->save();
            p->translate(x + Glyph / 2, y + Glyph / 2);
            if (item->isExpanded())
                p->rotate(90);
            s.icon(*p, Icon::Next, QRectF(-Glyph / 2, -Glyph / 2, Glyph, Glyph), s.muted);
            p->restore();
        }
        x += Glyph + Gap;
        p->setPen(ink);
        if (!_code)
        {
            p->setFont(s.font);
            p->drawText(QRect(x, y, Glyph, Glyph), Qt::AlignCenter, item->diff);
            x += Glyph + Gap;
        }
        if (s.icon)
            s.icon(*p, item->icon.icon, QRectF(x, y, Glyph, Glyph), s.*item->icon.tone);
        x += Glyph + Gap;
        p->setFont(item->fontFor(s, _code, active));
        const QRect text(x, row.top(), row.right() + 1 - x - pad - item->commentWidth - Gap, row.height());
        p->drawText(text, Qt::AlignVCenter | Qt::TextWrapAnywhere, item->text(0));
        if (item->commentWidth)
        {
            p->setPen(s.muted);
            p->setFont(caption(s));
            const QRect comment(text.right() + 1, row.top(), item->commentWidth, row.height());
            p->drawText(comment, Qt::AlignRight | Qt::AlignVCenter | Qt::TextWrapAnywhere, item->comment);
        }
        p->restore();
    }

    void TreeNavigation::activate(QTreeWidgetItem *item)
    {
        if (item->childCount())
            item->setExpanded(!item->isExpanded());
        else if (_code && item != _active)
        {
            _active = item;
            viewport()->update();
            emit fileSelected(static_cast<Entry *>(item)->file);
        }
    }

    void TreeNavigation::keyPressEvent(QKeyEvent *event)
    {
        const auto key = event->key();
        if (currentItem() && (key == Qt::Key_Space || key == Qt::Key_Return || key == Qt::Key_Enter))
        {
            activate(currentItem());
            return;
        }
        const auto index = _visibleFiles.indexOf(currentItem());
        if (index >= 0 && (key == Qt::Key_Up || key == Qt::Key_Down || key == Qt::Key_Home || key == Qt::Key_End))
        {
            // 文件间切换跳过目录与折叠分支，左右键仍沿用 Qt 的父子级导航。
            const auto count = _visibleFiles.size();
            auto next = (index + count + (key == Qt::Key_Down ? 1 : -1)) % count;
            if (key == Qt::Key_Home || key == Qt::Key_End)
                next = key == Qt::Key_Home ? 0 : count - 1;
            setCurrentItem(_visibleFiles[next]);
            activate(currentItem());
            return;
        }
        QTreeWidget::keyPressEvent(event);
        if (_code && currentItem() && !currentItem()->childCount() &&
            (key == Qt::Key_Up || key == Qt::Key_Down || key == Qt::Key_Home || key == Qt::Key_End))
            activate(currentItem());
    }

    void TreeNavigation::mouseMoveEvent(QMouseEvent *event)
    {
        auto *item = itemAt(event->pos());
        viewport()->setCursor(item && (_code || item->childCount()) ? Qt::PointingHandCursor : Qt::ArrowCursor);
        QTreeWidget::mouseMoveEvent(event);
    }
} // namespace Markdown
