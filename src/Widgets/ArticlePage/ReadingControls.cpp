#include "ReadingControls.h"
#include "ArticleToc.h"
#include "Widgets/CardControls/CardButton.h"
#include "Core/Paltette/Palette.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include <QGraphicsDropShadowEffect>
#include <QPainter>
#include <QWindow>

namespace M = UiMetrics::Article;
namespace B = UiMetrics::BackToTop;
using Icon = SvgIcon::Kind;
using Style = CardButton::Style;

ReadingControls::ReadingControls(ArticleToc *toc, QWidget *viewport) :
    QWidget(viewport),
    _toc(toc),
    _enter(new CardButton(Icon::Stories, tr("阅读模式"), Style::Filled, M::ControlSize, viewport)),
    _floating(new CardButton(Icon::Toc, tr("文章目录"), Style::Filled, M::ControlSize, viewport)),
    _contents(new CardButton(Icon::Toc, tr("文章目录"), Style::Plain, M::ControlSize, this)),
    _wide(new CardButton(Icon::OpenInFull, tr("宽屏阅读"), Style::Plain, M::ControlSize, this)),
    _exit(new CardButton(Icon::Close, tr("退出阅读模式"), Style::Filled, M::ControlSize, this))
{
    _wide->setCheckable(true);
    connect(_enter, &QAbstractButton::clicked, this, [this] { setActive(true); });
    connect(_exit, &QAbstractButton::clicked, this, &ReadingControls::leave);
    connect(_wide, &QAbstractButton::clicked, this, &ReadingControls::modeChanged);
    connect(_floating, &QAbstractButton::clicked, this, [this] { _toc->openPopup(_floating, _floating); });
    connect(_contents, &QAbstractButton::clicked, this, [this] { _toc->openPopup(_contents, this); });
    connect(toc, &ArticleToc::entriesChanged, this, &ReadingControls::place);
    auto *shadow = new QGraphicsDropShadowEffect(this);
    shadow->setOffset(0, B::ShadowOffset);
    shadow->setBlurRadius(B::ShadowBlur);
    setGraphicsEffect(shadow);
    const auto refresh = [this, shadow] {
        auto c = Palette::instance()[ColorRole::Shadow];
        c.setAlphaF(B::ShadowOpacity);
        shadow->setColor(c);
        update();
    };
    connect(&Palette::instance(), &Palette::appColorChange, this, refresh);
    refresh();
    viewport->installEventFilter(this);
    place();
}

void ReadingControls::setArticleVisible(bool visible)
{
    _article = visible;
    if (!visible)
        leave();
    place();
}

void ReadingControls::setActive(bool active)
{
    if (_active == active)
        return;
    _active = active;
    _wide->setChecked(false);
    // 先交接焦点再隐藏原按钮，避免 Qt 自动聚焦长文中的控件并滚离当前位置。
    if (_article)
    {
        if (active)
            show();
        else
            _enter->show();
        (active ? _exit : _enter)->setFocus(Qt::ShortcutFocusReason);
    }
    emit modeChanged();
    place();
}

void ReadingControls::leave()
{
    setActive(false);
}

int ReadingControls::widthRem() const
{
    return _wide->isChecked() ? M::WideReadingWidthRem : M::ReadingWidthRem;
}

void ReadingControls::place()
{
    auto *viewport = parentWidget();
    const auto metrics = ResponsiveLayout::forWidth(viewport->width());
    const auto *handle = window()->windowHandle();
    const auto bounds = viewport->rect().marginsRemoved(handle ? handle->safeAreaMargins() : QMargins());
    const int side = qRound(B::SizeRem * metrics.rootFontSize());
    int y = bounds.bottom() + 1 - B::Bottom - side;
    for (auto *button: {_enter, _floating})
    {
        y -= side + M::TocHeaderPadding;
        button->setFixedSize(side, side);
        button->move(bounds.right() + 1 - B::Right - side, y);
    }
    _enter->setVisible(_article && !_active);
    _floating->setVisible(_article && !_active && !metrics.rightVisible && _toc->hasEntries());
    setVisible(_active);
    if (_active)
    {
        _wide->setVisible(bounds.width() > M::ReadingWidthRem * UiMetrics::Viewport::NormalRem);
        _contents->setVisible(_toc->hasEntries());
        int x = M::ControlPadding;
        for (auto *button: {_contents, _wide, _exit})
        {
            if (button->isHidden())
                continue;
            button->move(x, M::ControlPadding);
            x += M::ControlSize + M::ControlGap;
        }
        resize(x - M::ControlGap + M::ControlPadding, M::ControlSize + 2 * M::ControlPadding);
        move(bounds.center().x() - width() / 2, bounds.bottom() + 1 - M::ReadingInset - height());
    }
    _toc->placePopup();
}

bool ReadingControls::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize)
        place();
    return false;
}

void ReadingControls::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Palette::instance()[ColorRole::SurfaceContainerHigh]);
    painter.drawRoundedRect(rect(), height() / 2, height() / 2);
}
