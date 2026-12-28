#include "DisplayPanel.h"
#include "DisplayControls.h"
#include "Widgets/RoundedRect.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/ScrollArea/ScrollArea.h"
#include "Widgets/SvgIcon/SvgIcon.h"

#include <QApplication>
#include <QButtonGroup>
#include <QGridLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QScroller>

namespace D = UiMetrics::Display;
using namespace DisplayControls;
using Options = Home::DisplayOptions;

class DisplaySection final : public QWidget
{
public:
    DisplaySection(QWidget *parent, int rem, const QString &title, Icon icon, int rows, int itemHeight) :
        QWidget(parent),
        _scale(rem / qreal(UiMetrics::Viewport::NormalRem)),
        _title(title),
        _icon(icon),
        _items(new QGridLayout(this))
    {
        setAccessibleName(title);
        const int inset = qRound(D::SectionInset * _scale);
        const int top = inset + (rows ? qRound((D::LabelHeight + D::LabelGap) * _scale) : 0);
        const int gap = qRound(D::OptionGap * _scale);
        _items->setContentsMargins(inset, top, inset, inset);
        _items->setSpacing(gap);
        if (!rows)
            _items->setAlignment(Qt::AlignRight);
        setFixedHeight(top + inset + qMax(rows, 1) * qRound(itemHeight * _scale) + qMax(0, rows - 1) * gap);
    }

    void add(QWidget *widget, int index = 0, int columns = 1)
    {
        if (columns == 2)
            _items->setHorizontalSpacing(D::SectionGap);
        if (columns > 1)
        {
            if (!_group)
            {
                _group = new QButtonGroup(this);
                _group->setExclusive(false);
            }
            _group->addButton(qobject_cast<QAbstractButton *>(widget));
        }
        _items->setRowStretch(index / columns, 1);
        _items->setColumnStretch(index % columns, 1);
        _items->addWidget(widget, index / columns, index % columns);
    }

    bool needsTexture = false;

    void setEdges(bool first, bool last)
    {
        _top = first ? D::SectionRadius : D::InnerRadius;
        _bottom = last ? D::SectionRadius : D::InnerRadius;
        update();
    }

private:
    void paintEvent(QPaintEvent *) override
    {
        const auto &colors = Palette::instance();
        const auto &o = DisplaySettings::instance().options();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(_scale, _scale);
        const QRectF box(0, 0, width() / _scale, height() / _scale);
        p.fillPath(UiShape::corners(box, _top, _top, _bottom, _bottom), colors[ColorRole::SurfaceContainerHigh]);
        const qreal y = _icon == Icon::MotionOff ? (box.height() - D::LabelHeight) / 2 : D::SectionInset;
        constexpr int left = D::SectionInset + D::SymbolSize + D::OptionGap;
        const QRectF label(left, y, box.width() - left - D::SectionInset, D::LabelHeight);
        const auto muted = colors[ColorRole::OnSurfaceVariant];
        SvgIcon::paint(p, _icon, {D::SectionInset, y, D::SymbolSize, D::SymbolSize}, muted);
        p.setFont(UiFont::make(D::LabelFont, QFont::Medium));
        p.setPen(colors[ColorRole::OnSurface]);
        p.drawText(label, Qt::AlignVCenter, _title);
        QString value;
        if (_icon == Icon::PaletteOutline)
            value = QString::number(o.hue) + "°";
        else if (_icon == Icon::OpenInFull)
            value = QString::number(o.textureScale, 'f', 1) + "×";
        else if (_icon == Icon::InvertColors)
            value = QString::number(qRound(o.textureOpacity * 100)) + "%";
        p.setFont(UiFont::make(D::LabelFont, QFont::Normal));
        p.setPen(muted);
        p.drawText(label, Qt::AlignRight | Qt::AlignVCenter, value);
    }

    qreal _scale;
    QString _title;
    Icon _icon;
    QGridLayout *_items;
    QButtonGroup *_group = nullptr;
    int _top = D::InnerRadius, _bottom = D::InnerRadius;
};

namespace
{
    // 与浮层同属视口，确保确认时遮罩覆盖整个页面，且无需原生对话框或嵌套事件循环。
    class ResetDialog final : public QWidget
    {
    public:
        ResetDialog(DisplayPanel *panel, int rem) :
            QWidget(panel->parentWidget()),
            _panel(panel)
        {
            setGeometry(parentWidget()->rect());
            setAccessibleName("重置主题设置？");
            const int w = qMin(D::DialogWidth, width() - 2 * D::SectionInset);
            _box = QRect(0, 0, w, D::DialogHeight);
            _box.moveCenter(rect().center());
            auto *cancel = new Button(this, rem, Button::Action, "取消");
            auto *confirm = new Button(this, rem, Button::Action, "重置");
            const QRect action(_box.right() - D::SectionInset - D::ActionWidth, _box.bottom() - D::ActionArea,
                               D::ActionWidth, D::ActionHeight);
            confirm->setGeometry(action);
            cancel->setGeometry(action.translated(-D::ActionWidth - D::OptionGap, 0));
            connect(cancel, &Button::clicked, panel, &DisplayPanel::cancelReset);
            connect(confirm, &Button::clicked, panel, [panel] {
                panel->cancelReset();
                DisplaySettings::instance().reset();
                panel->setFocus();
            });
            connect(panel, &QObject::destroyed, this, &QObject::deleteLater);
            show();
            cancel->setFocus();
        }

    private:
        void mousePressEvent(QMouseEvent *event) override
        {
            if (!_box.contains(event->position().toPoint()))
                _panel->cancelReset();
        }

        void paintEvent(QPaintEvent *) override
        {
            const auto &colors = Palette::instance();
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            auto scrim = colors[ColorRole::Scrim];
            scrim.setAlphaF(UiMetrics::TopBar::ScrimOpacity);
            p.fillRect(rect(), scrim);
            p.setPen(Qt::NoPen);
            p.setBrush(colors[ColorRole::SurfaceContainerHigh]);
            p.drawRoundedRect(_box, D::LargeRadius, D::LargeRadius);
            p.setPen(colors[ColorRole::OnSurface]);
            p.setFont(UiFont::make(D::DialogTitleFont, QFont::Normal));
            p.drawText(_box.adjusted(D::DialogInset, D::DialogInset, -D::DialogInset, 0), Qt::AlignTop,
                       accessibleName());
            p.setFont(UiFont::make(D::LabelFont, QFont::Normal));
            p.setPen(colors[ColorRole::OnSurfaceVariant]);
            p.drawText(_box.adjusted(D::DialogInset, D::DialogTextTop, -D::DialogInset, -D::ActionArea),
                       Qt::TextWrapAnywhere, "所有显示设置都将恢复为站点默认值。");
        }

        void keyPressEvent(QKeyEvent *event) override
        {
            event->accept();
        }

        bool focusNextPrevChild(bool next) override
        {
            const auto buttons = findChildren<QAbstractButton *>();
            (buttons.first()->hasFocus() ? buttons.last() : buttons.first())
                ->setFocus(next ? Qt::TabFocusReason : Qt::BacktabFocusReason);
            return true;
        }

        DisplayPanel *_panel;
        QRect _box;
    };
} // namespace

DisplayPanel::DisplayPanel(int rem, int tab, QWidget *parent) :
    QWidget(parent),
    _rem(rem),
    _tab(tab),
    _sheet(parent->width() < D::SheetBreakpoint),
    _headerHeight(_sheet ? D::SheetHeading : px(D::HeadingHeight)),
    _tabsHeight(_headerHeight),
    _bodyTop(px(_sheet ? D::SectionInset + D::SheetHandleHeight + D::PanelInset : D::PanelInset) + _headerHeight +
             _tabsHeight),
    _footerHeight(px(D::FooterTop + D::FooterBottom) + _headerHeight)
{
    setAccessibleName("显示设置");
    setFocusPolicy(Qt::StrongFocus);
    _close = new Button(this, rem, Button::Close, "关闭");
    connect(_close, &Button::clicked, this, &DisplayPanel::closeRequested);
    auto *tabs = new QButtonGroup(this);
    tabs->setExclusive(false);
    for (const auto &name: {"配色", "背景", "布局"})
    {
        auto *button = new Button(this, rem, Button::Tab, name);
        tabs->addButton(button, int(_tabs.size()));
        _tabs << button;
        _pages.append(QList<DisplaySection *>{});
    }
    connect(tabs, &QButtonGroup::idClicked, this, &DisplayPanel::selectTab);

    _scroll = new ScrollArea(this);
    _scroll->setFocusPolicy(Qt::NoFocus);
    _scroll->setFrameShape(QFrame::NoFrame);
    _scroll->setWidgetResizable(true);
    _scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    _scroll->verticalScrollBar()->setFixedWidth(px(D::ScrollbarWidth));
    QScroller::grabGesture(_scroll->viewport(), QScroller::TouchGesture);
    auto *body = new QWidget;
    _scroll->setWidget(body);
    body->setAutoFillBackground(false);
    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, px(_sheet ? D::PanelInset : D::OptionGap), 0, 0);
    layout->setSpacing(D::SectionGap);
    layout->setAlignment(Qt::AlignTop);
    auto &settings = DisplaySettings::instance();

    const auto section = [&](int page, const QString &title, Icon icon, int rows, int height) {
        auto *field = new DisplaySection(body, rem, title, icon, rows, height);
        layout->addWidget(field);
        _pages[page] << field;
        return field;
    };
    const auto slider = [&](int page, const QString &title, Icon icon, Slider::Field type) {
        auto *field = section(page, title, icon, 1, D::TrackHeight);
        field->needsTexture = type == Slider::Scale || type == Slider::Opacity;
        field->add(new Slider(type, title, field));
    };
    const auto option = [rem, &settings](DisplaySection *field, int index, Button::Kind kind, const QString &label,
                                         auto member, auto value, Icon icon = Icon::Count) {
        auto *button = new Button(field, rem, kind, label, icon);
        field->add(button, index, kind == Button::Segment ? 2 : D::Columns);
        connect(button, &Button::clicked, button, [&settings, member, value] {
            auto next = settings.options();
            next.*member = value;
            settings.apply(next);
        });
        const auto sync = [button, &settings, member, value] {
            const bool active = settings.options().*member == value;
            button->setChecked(active);
            button->setFocusPolicy(active ? Qt::StrongFocus : Qt::ClickFocus);
        };
        connect(&settings, &DisplaySettings::changed, button, sync);
        sync();
        return button;
    };

    slider(0, "主题色", Icon::PaletteOutline, Slider::Hue);
    auto *styles = section(0, "配色风格", Icon::Style, 3, D::StyleHeight);
    static const QHash<QString, QString> styleNames = {
        {"tonalSpot", "柔和"},    {"vibrant", "鲜艳"}, {"content", "内容"},
        {"expressive", "表现力"}, {"rainbow", "彩虹"}, {"fruitSalad", "水果沙拉"},
        {"monochrome", "单色"},   {"neutral", "中性"}, {"fidelity", "保真"}};
    int index = 0;
    for (const auto &style: Palette::instance().styles())
        option(styles, index++, Button::Style, styleNames.value(style), &Options::style, style)->setObjectName(style);
    auto *spec = section(0, "配色规范", Icon::Contrast, 1, D::SegmentHeight);
    option(spec, 0, Button::Segment, "MD3 2021", &Options::spec, QString("2021"));
    option(spec, 1, Button::Segment, "M3E 2025", &Options::spec, QString("2025"));

    auto *background = section(1, "页面背景", Icon::Wallpaper, 1, D::SegmentHeight);
    option(background, 0, Button::Segment, "纯色", &Options::banner, false);
    option(background, 1, Button::Segment, "横幅", &Options::banner, true);
    auto *textures = section(1, "背景纹理", Icon::Texture, 2, D::TextureHeight);
    index = 0;
    const auto texture = [&](const QString &key, const QString &label, Icon icon = Icon::Count) {
        option(textures, index++, Button::Texture, label, &Options::texture, key, icon)->setObjectName(key);
    };
    texture("none", "无纹理", Icon::Block);
    texture("starlight", "星芒光斑", Icon::PreviewStarlight);
    texture("cyber-dots", "极客点阵", Icon::PreviewCyberDots);
    texture("topography", "流光等高线");
    texture("geometric", "几何晶体");
    texture("sakura", "落樱微瓣", Icon::PreviewSakura);
    slider(1, "纹理尺寸", Icon::OpenInFull, Slider::Scale);
    slider(1, "纹理浓度", Icon::InvertColors, Slider::Opacity);

    auto *mode = section(2, "布局", Icon::ViewAgenda, 1, D::SegmentHeight);
    option(mode, 0, Button::Segment, "列表", &Options::grid, false);
    option(mode, 1, Button::Segment, "网格", &Options::grid, true);
    auto *motion = section(2, "减少动态效果", Icon::MotionOff, 0, D::SwitchHeight);
    auto *toggle = new Button(motion, rem, Button::Motion, motion->accessibleName());
    toggle->setFixedSize(px(D::SwitchWidth), px(D::SwitchHeight));
    motion->add(toggle);
    connect(toggle, &Button::clicked, this, [&settings] {
        auto next = settings.options();
        next.reduceMotion = !next.reduceMotion;
        settings.apply(next);
    });
    const auto syncMotion = [toggle, &settings] { toggle->setChecked(settings.options().reduceMotion); };
    connect(&settings, &DisplaySettings::changed, toggle, syncMotion);
    syncMotion();
    _reset = new Button(this, rem, Button::Reset, "恢复默认");
    connect(_reset, &Button::clicked, this, &DisplayPanel::askReset);
    connect(&settings, &DisplaySettings::changed, this, &DisplayPanel::refresh);
    connect(&Palette::instance(), &Palette::appColorChange, this, [this] { update(); });
    selectTab(tab);
}

int DisplayPanel::px(int value) const
{
    return qRound(value * _rem / qreal(UiMetrics::Viewport::NormalRem));
}

void DisplayPanel::selectTab(int tab)
{
    _tab = tab;
    for (int i = 0; i < _tabs.size(); ++i)
    {
        _tabs[i]->setChecked(i == tab);
        _tabs[i]->setFocusPolicy(i == tab ? Qt::StrongFocus : Qt::ClickFocus);
    }
    QScroller::scroller(_scroll->viewport())->stop();
    _scroll->verticalScrollBar()->setValue(0);
    refresh();
}

void DisplayPanel::refresh()
{
    const auto &settings = DisplaySettings::instance();
    _reset->setEnabled(settings.modified());
    int height = px(_sheet ? D::PanelInset : D::OptionGap);
    QList<DisplaySection *> visible;
    const bool texture = settings.options().texture != "none";
    for (int i = 0; i < _pages.size(); ++i)
    {
        for (auto *field: _pages.at(i))
        {
            const bool show = i == _tab && (!field->needsTexture || texture);
            field->setVisible(show);
            if (show)
                visible.append(field);
        }
    }
    for (auto *field: visible)
    {
        const bool first = field == visible.first();
        field->setEdges(first, field == visible.last());
        height += field->height() + (first ? 0 : D::SectionGap);
    }
    if (_scroll->widget()->minimumHeight() != height)
    {
        _scroll->widget()->setFixedHeight(height);
        emit geometryChanged();
    }
    update();
}

QRect DisplayPanel::panelGeometry() const
{
    const int w = parentWidget()->width(), h = parentWidget()->height();
    const int desired = _bodyTop + _scroll->widget()->height() + _footerHeight;
    if (_sheet)
    {
        const int height = qBound(0, desired, qMax(0, qMin(qFloor(h * D::SheetHeight), h - 2 * _rem)));
        return {0, h - height, w, height};
    }
    const int width = UiMetrics::TopBar::SettingsWidthRem * _rem;
    const int right = qMax(0, (w - UiMetrics::PageWidth) / 2) + _rem;
    return {w - right - width, px(D::PanelTop), width, qMin(desired, qMax(0, h - px(D::PanelTop + D::PanelGap)))};
}

void DisplayPanel::resizeEvent(QResizeEvent *)
{
    const int inset = px(_sheet ? D::SectionInset : D::PanelInset);
    const int inner = width() - 2 * inset;
    _close->setGeometry(width() - inset - _headerHeight,
                        px(_sheet ? D::SectionInset + D::SheetHandleHeight : D::OptionGap), _headerHeight,
                        _headerHeight);
    const int gap = px(D::TabGap);
    const int count = int(_tabs.size());
    for (int i = 0; i < _tabs.size(); ++i)
        _tabs[i]->setGeometry(inset + gap + i * (inner - gap) / count, _bodyTop - _tabsHeight,
                              (i + 1) * (inner - gap) / count - i * (inner - gap) / count - gap, _tabsHeight);
    _scroll->setGeometry(inset, _bodyTop, inner, qMax(0, height() - _footerHeight - _bodyTop));
    _reset->setGeometry(inset + px(D::SectionInset), height() - _footerHeight + px(D::FooterTop),
                        inner - 2 * px(D::SectionInset), _headerHeight);
}

void DisplayPanel::paintEvent(QPaintEvent *)
{
    const auto &colors = Palette::instance();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    if (_sheet)
    {
        p.fillPath(UiShape::corners(rect(), D::LargeRadius, D::LargeRadius, 0, 0),
                   colors[ColorRole::SurfaceContainerLow]);
        auto handle = colors[ColorRole::OnSurfaceVariant];
        handle.setAlphaF(D::HandleOpacity);
        p.setBrush(handle);
        const int w = px(D::SheetHandleWidth), h = px(D::SheetHandleHeight);
        p.drawRoundedRect(QRect((width() - w) / 2, px(D::SectionInset), w, h), h / 2., h / 2.);
    }
    else
    {
        p.setBrush(colors[ColorRole::SurfaceContainer]);
        p.drawRoundedRect(rect(), D::SectionRadius, D::SectionRadius);
    }
    const int inset = px(_sheet ? D::SectionInset : D::PanelInset);
    p.setBrush(colors[ColorRole::SurfaceContainerHigh]);
    p.drawRoundedRect(QRect(inset, _bodyTop - _tabsHeight, width() - 2 * inset, _tabsHeight), D::SectionRadius,
                      D::SectionRadius);
    p.drawRoundedRect(QRect(inset, height() - _footerHeight + px(D::OptionGap), width() - 2 * inset,
                            _footerHeight - px(D::FooterTop)),
                      D::SectionRadius, D::SectionRadius);
    p.setPen(colors[ColorRole::OnSurface]);
    p.setFont(UiFont::make(px(_sheet ? D::SheetTitleFont : D::TitleFont), QFont::Medium));
    p.drawText(QRect(px(D::SectionInset), _close->y(), width() - 2 * inset - _headerHeight, _headerHeight),
               Qt::AlignVCenter, accessibleName());
}

void DisplayPanel::askReset()
{
    if (!_confirmation)
        _confirmation = new ResetDialog(this, _rem);
}

void DisplayPanel::cancelReset()
{
    if (!_confirmation)
        return;
    _confirmation->hide();
    _confirmation->deleteLater();
    _confirmation = nullptr;
    _reset->setFocus();
}

bool DisplayPanel::focusNextPrevChild(bool next)
{
    auto *item = QApplication::focusWidget();
    if (!item || !isAncestorOf(item))
        item = this;
    const auto *start = item;
    do
    {
        item = next ? item->nextInFocusChain() : item->previousInFocusChain();
        if (isAncestorOf(item) && item->isVisible() && item->isEnabled() && (item->focusPolicy() & Qt::TabFocus))
        {
            item->setFocus(next ? Qt::TabFocusReason : Qt::BacktabFocusReason);
            if (_scroll->widget()->isAncestorOf(item))
                _scroll->ensureWidgetVisible(item, 0, px(D::PanelInset));
            break;
        }
    } while (item != start);
    return true;
}

void DisplayPanel::keyPressEvent(QKeyEvent *event)
{
    // 选项未消费的滚动键只控制面板正文，避免落到下层页面。
    auto *bar = _scroll->verticalScrollBar();
    switch (event->key())
    {
        case Qt::Key_Up:
            bar->triggerAction(QAbstractSlider::SliderSingleStepSub);
            break;
        case Qt::Key_Down:
            bar->triggerAction(QAbstractSlider::SliderSingleStepAdd);
            break;
        case Qt::Key_PageUp:
            bar->triggerAction(QAbstractSlider::SliderPageStepSub);
            break;
        case Qt::Key_PageDown:
            bar->triggerAction(QAbstractSlider::SliderPageStepAdd);
            break;
        case Qt::Key_Home:
            bar->triggerAction(QAbstractSlider::SliderToMinimum);
            break;
        case Qt::Key_End:
            bar->triggerAction(QAbstractSlider::SliderToMaximum);
            break;
        default:
            QWidget::keyPressEvent(event);
    }
}

void DisplayPanel::wheelEvent(QWheelEvent *event)
{
    event->accept();
}
