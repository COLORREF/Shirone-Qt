#include "TreeBlock.h"
#include "CodeBlock.h"
#include "MediaControls.h"
#include "TreeNavigation.h"
#include "TreeStyle.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QScrollBar>
#include <QScroller>

namespace Markdown
{
    using namespace TreeStyle;

    class TreePanel final : public QWidget
    {
        Style _style;

    public:
        TreePanel(const QJsonObject &block, const Style &style, QWidget *parent) :
            QWidget(parent),
            _style(style),
            navigation(new TreeNavigation(block, _style, this)),
            _title(block["title"].toString()),
            _files(block["files"].toArray()),
            _height(block["height"].toDouble(BodyHeight)),
            _unit(block["unit"].toString())
        {
            if (!_files.isEmpty())
            {
                if (_title.isEmpty())
                    _title = tr("项目");
                expand = new MediaButton(this, _style, Icon::Fullscreen, tr("放大代码树"));
                _area = new QScrollArea(this);
                _area->setFrameShape(QFrame::NoFrame);
                _area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
                _area->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
                _area->viewport()->setAutoFillBackground(false);
                QScroller::grabGesture(_area->viewport(), QScroller::TouchGesture);
                connect(navigation, &TreeNavigation::fileSelected, this, &TreePanel::select);
                select(block["selected"].toInt());
            }
            setAccessibleName(_title);
            navigation->setAccessibleName(_title.isEmpty() ? tr("文件树") : _title);
        }

        void setStyle(const Style &style)
        {
            _style = style;
            if (_code)
                _code->setStyle(style);
            update();
        }

        const Style &treeStyle() const
        {
            return _style;
        }

        int arrange(int width, int dialogHeight = 0)
        {
            const bool modal = dialogHeight > 0;
            _radius = modal ? DialogRadius : Radius;
            const int rem = _style.rem;
            const int bodyWidth = qMax(1, width - 2 * Border);
            const int top = (_title.isEmpty() ? 0 : Header) + Border;
            const int x = _area ? Gap : Padding, y = _area ? Padding : Gap;
            const bool stacked = _area && (_style.compact || bodyWidth < 2 * NavRem * rem);
            const int navWidth = _area && !stacked ? (modal ? DialogNavRem : NavRem) * rem : bodyWidth;
            const int listWidth = qMax(1, navWidth - 2 * x);
            const int listHeight = navigation->measure(listWidth) + 2 * y;
            const int available = dialogHeight - top - Border;
            int body = listHeight;
            _separator = {};
            if (_area)
            {
                expand->setAction(modal ? Icon::FullscreenExit : Icon::Fullscreen,
                                  modal ? tr("收起代码树") : tr("放大代码树"));
                expand->setGeometry(width - HeaderInset - Action, (Header - Action) / 2, Action, Action);
                if (stacked)
                {
                    const int limit =
                        modal ? qMin(DialogMaxNavRem * rem, qRound(dialogHeight * DialogNavHeight)) : MaxNavRem * rem;
                    const int navHeight = qMin(limit, listHeight);
                    body = modal ? available : navHeight + qMin(codeHeight(), MaxCodeRem * rem);
                    _separator = {Border, top + navHeight - Border, bodyWidth, Border};
                    _area->setGeometry(Border, top + navHeight, bodyWidth, body - navHeight);
                }
                else
                {
                    body = modal ? available : qMax(MinBodyRem * rem, codeHeight());
                    _separator = {navWidth, top, Border, body};
                    _area->setGeometry(Border + navWidth, top, bodyWidth - navWidth, body);
                }
                resizeCode();
                // 独立滚动区的代码背景也要遵守卡片底部圆角。
                QPainterPath clip;
                const QRect panel(0, 0, width, top + body + Border);
                clip.addRoundedRect(panel.adjusted(Border, Border, -Border, -Border), _radius, _radius);
                _area->setMask(QRegion(clip.toFillPolygon().toPolygon()).translated(-_area->pos()));
            }
            const int navHeight = stacked ? _area->y() - top : body;
            _nav = {Border, top, navWidth, navHeight};
            navigation->setGeometry(Border + x, top + y, listWidth, qMax(1, navHeight - 2 * y));
            resize(width, top + body + Border);
            update();
            return height();
        }

        TreeNavigation *navigation;
        MediaButton *expand = nullptr;

    private:
        int codeHeight() const
        {
            qreal scale = 1;
            if (_unit == "rem" || _unit == "em")
                scale = _style.rem;
            else if (_unit == "vh" || _unit == "%")
                scale = window()->height() / 100.;
            return qRound(_height * scale);
        }

        void resizeCode()
        {
            const int width = _area->width();
            _code->resize(width, _code->heightForWidth(width));
        }

        void select(int index)
        {
            // 目录导入可能包含很多文件。只为选中的文件创建文本布局和代码控件。
            const auto file = _files.at(index).toObject();
            _code = new CodeBlock(file, nullptr, true);
            _code->setStyle(_style);
            _code->setAccessibleName(file["title"].toString());
            connect(_code, &CodeBlock::heightChanged, this, &TreePanel::resizeCode);
            _area->setWidget(_code);
            _code->setAutoFillBackground(false);
            resizeCode();
            _area->verticalScrollBar()->setValue(0);
        }

        void paintEvent(QPaintEvent *) override
        {
            const auto &s = _style;
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            QPainterPath frame;
            frame.addRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), _radius, _radius);
            p.setClipPath(frame);
            p.fillPath(frame, s.codeBackground);
            if (_area)
            {
                p.fillRect(_nav, s.low);
                p.fillRect(_separator, s.outline);
            }
            if (!_title.isEmpty())
            {
                p.fillRect(0, 0, width(), Header, s.codeHeader);
                p.fillRect(0, Header, width(), Border, s.outline);
                if (s.icon)
                    s.icon(p, _area ? Icon::CodeTree : Icon::FileTree,
                           QRectF(HeaderInset, (Header - HeaderIcon) / 2, HeaderIcon, HeaderIcon), s.primary);
                auto font = s.font;
                font.setPixelSize(LabelSize);
                font.setWeight(QFont::Medium);
                p.setFont(font);
                p.setPen(s.text);
                const int left = HeaderInset + HeaderIcon + (_area ? Padding : Gap);
                const int right = expand ? expand->x() : width() - HeaderInset;
                const QRect title(left, 0, right - left, Header);
                p.drawText(title, Qt::AlignVCenter, p.fontMetrics().elidedText(_title, Qt::ElideRight, title.width()));
            }
            p.setClipping(false);
            p.setPen(s.outline);
            p.drawPath(frame);
        }

        int _radius = Radius;
        QString _title;
        QJsonArray _files;
        qreal _height;
        QString _unit;
        QScrollArea *_area = nullptr;
        CodeBlock *_code = nullptr;
        QRect _nav, _separator;
    };

    class TreeDialog final : public MediaOverlay
    {
    public:
        TreeDialog(TreeBlock *owner, TreePanel *panel) :
            MediaOverlay(owner),
            _owner(owner),
            _panel(panel),
            _style(panel->treeStyle())
        {
            setAccessibleName(panel->accessibleName());
            panel->setParent(this);
            panel->show();
            open();
            panel->expand->setFocus();
        }

        void refresh()
        {
            const int w = _style.compact ? width() : qMin(qRound(width() * DialogWidth), _style.rem * DialogWidthRem);
            const int h =
                _style.compact ? height() : qMin(qRound(height() * DialogHeight), _style.rem * DialogHeightRem);
            _panel->move((width() - w) / 2, (height() - h) / 2);
            _panel->arrange(w, h);
            update();
        }

    private:
        void resizeEvent(QResizeEvent *) override
        {
            refresh();
        }
        void hideEvent(QHideEvent *event) override
        {
            if (_owner)
            {
                _panel->setParent(_owner);
                _panel->move(0, 0);
                _panel->arrange(_owner->width());
                _panel->show();
                emit _owner->heightChanged();
            }
            MediaOverlay::hideEvent(event);
        }
        void mousePressEvent(QMouseEvent *event) override
        {
            if (!_panel->geometry().contains(event->pos()))
                close();
        }
        void paintEvent(QPaintEvent *) override
        {
            auto shadow = _style.shadow;
            shadow.setAlphaF(Scrim);
            QPainter(this).fillRect(rect(), shadow);
        }
        QPointer<TreeBlock> _owner;
        TreePanel *_panel;
        const Style &_style;
    };

    TreeBlock::TreeBlock(const QJsonObject &block, const Style &style, QWidget *parent) :
        QWidget(parent),
        _panel(new TreePanel(block, style, this))
    {
        auto changed = [this] {
            if (_dialog && _dialog->isVisible())
                _dialog->refresh();
            else
                emit heightChanged();
        };
        connect(_panel->navigation, &QTreeWidget::itemCollapsed, this, changed);
        connect(_panel->navigation, &QTreeWidget::itemExpanded, this, changed);
        if (_panel->expand)
            connect(_panel->expand, &QAbstractButton::clicked, this, [this] {
                if (_dialog && _dialog->isVisible())
                    _dialog->close();
                else
                    _dialog = new TreeDialog(this, _panel);
            });
    }

    void TreeBlock::setStyle(const Style &style)
    {
        _panel->setStyle(style);
        if (_dialog && _dialog->isVisible())
            _dialog->refresh();
    }

    int TreeBlock::heightForWidth(int width) const
    {
        return _dialog && _dialog->isVisible() ? height() : _panel->arrange(width);
    }

    void TreeBlock::hideEvent(QHideEvent *)
    {
        if (_dialog)
            _dialog->close();
    }
} // namespace Markdown
