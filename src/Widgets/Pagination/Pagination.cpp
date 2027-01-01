#include "Core/Defs.h"
#include "Pagination.h"
#include "Widgets/RoundedRect.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QAbstractButton>
#include <QEvent>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QStackedWidget>

namespace
{
    namespace Tokens = UiMetrics::Pagination;

    class PageButton : public QAbstractButton
    {
    public:
        using Kind = UiMetrics::PageButtonKind;
        using enum UiMetrics::PageButtonKind;

        PageButton(Kind kind, QWidget *parent) :
            QAbstractButton(parent),
            _kind(kind)
        {
            setFixedSize(Tokens::TargetSize, Tokens::TargetSize);
            setFocusPolicy(Qt::StrongFocus);
            setCursor(Qt::PointingHandCursor);
            setCheckable(kind == Number);
            connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
        }

        void setRem(int rem)
        {
            _rem = rem;
            setFont(UiFont::make(rem * Tokens::FontRem, Tokens::NumberWeight, this));
            if (_kind == Jump)
                setFixedWidth(rem * Tokens::JumpWidthRem);
        }

    protected:
        // 等宿主确认切页再更新选中态，重复点击当前页时保留按钮及焦点。
        void nextCheckState() override {}

        void enterEvent(QEnterEvent *event) override
        {
            QAbstractButton::enterEvent(event);
            update();
        }

        void leaveEvent(QEvent *event) override
        {
            QAbstractButton::leaveEvent(event);
            update();
        }

        void paintEvent(QPaintEvent *) override
        {
            const auto &colors = Palette::instance();
            const bool arrow = _kind == Previous || _kind == Next;
            const auto foreground = colors[isChecked()       ? ColorRole::OnPrimary
                                           : _kind == Number ? ColorRole::OnSurface
                                                             : ColorRole::OnSurfaceVariant];
            const qreal inner = isDown() && !arrow ? Tokens::PressedRadius : Tokens::Radius;
            const qreal left = isChecked() || _kind == Previous ? height() / 2. : inner;
            const qreal right = isChecked() || _kind == Next ? height() / 2. : inner;
            const auto shape = UiShape::corners(rect(), left, right, right, left);
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.fillPath(shape, colors[isChecked() ? ColorRole::Primary : ColorRole::SurfaceContainerHighest]);
            if (isEnabled() && (underMouse() || isDown()))
            {
                auto overlay = foreground;
                overlay.setAlphaF(isDown() ? Tokens::PressedOpacity : Tokens::HoverOpacity);
                painter.fillPath(shape, overlay);
            }
            painter.setPen(foreground);
            painter.setFont(font());
            if (arrow)
            {
                painter.setOpacity(isEnabled() ? 1 : Tokens::DisabledOpacity);
                const qreal size = _rem * Tokens::IconRem;
                SvgIcon::paint(painter, _kind == Previous ? SvgIcon::Kind::ChevronLeft : SvgIcon::Kind::Chevron,
                               QRectF((width() - size) / 2, (height() - size) / 2, size, size), foreground);
            }
            else if (_kind == Jump)
            {
                const auto parts = text().split('/');
                const auto current = parts.value(0);
                const auto rest = QStringLiteral(" / %1").arg(parts.value(1));
                const auto x = (width() - fontMetrics().horizontalAdvance(current + rest)) / 2;
                painter.setPen(colors[ColorRole::Primary]);
                painter.drawText(QRect(x, 0, width(), height()), Qt::AlignVCenter, current);
                painter.setPen(foreground);
                painter.drawText(QRect(x + fontMetrics().horizontalAdvance(current), 0, width(), height()),
                                 Qt::AlignVCenter, rest);
            }
            else
                painter.drawText(rect(), Qt::AlignCenter, text());
            if (hasFocus())
            {
                painter.setPen(QPen(colors[ColorRole::Primary], Tokens::FocusWidth));
                painter.setBrush(Qt::NoBrush);
                const int inset = Tokens::FocusWidth / 2;
                painter.drawPath(UiShape::corners(rect().adjusted(inset, inset, -inset, -inset), left - inset,
                                                  right - inset, right - inset, left - inset));
            }
        }

    private:
        Kind _kind;
        int _rem = UiMetrics::Viewport::NormalRem;
    };

    QList<int> pageWindow(int current, int total)
    {
        const int visible = Tokens::AdjacentPages * 2 + 1;
        int left = qMax(1, current - Tokens::AdjacentPages);
        const int right = qMin(total, left + visible - 1);
        left = qMax(1, right - visible + 1);
        QList<int> pages;
        if (left > 1)
            pages.append(1);
        if (left == 3)
            pages.append(2);
        if (left > 3)
            pages.append(-1);
        for (int page = left; page <= right; ++page)
            pages.append(page);
        if (right < total - 2)
            pages.append(-1);
        if (right == total - 2)
            pages.append(total - 1);
        if (right < total)
            pages.append(total);
        return pages;
    }
} // namespace

Pagination::Pagination(QWidget *parent) :
    QWidget(parent)
{
    setObjectName(QStringLiteral("pagination"));
    setAccessibleName(tr("分页"));
    setFixedHeight(Tokens::TargetSize);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(Tokens::Gap);
    row->setSizeConstraint(QLayout::SetNoConstraint);
    _previous = new PageButton(PageButton::Previous, this);
    _previous->setObjectName("previousPage");
    _previous->setAccessibleName(QStringLiteral("上一页"));
    _next = new PageButton(PageButton::Next, this);
    _next->setObjectName("nextPage");
    _next->setAccessibleName(QStringLiteral("下一页"));
    _center = new QStackedWidget(this);
    _numbers = new QWidget(_center);
    _numberLayout = new QHBoxLayout(_numbers);
    _numberLayout->setContentsMargins(0, 0, 0, 0);
    _numberLayout->setSpacing(Tokens::Gap);
    _jumpStack = new QStackedWidget(_center);
    _jump = new PageButton(PageButton::Jump, _jumpStack);
    _jump->setObjectName("jumpPage");
    _editor = new QLineEdit(_jumpStack);
    _editor->setObjectName("pageInput");
    _editor->setAccessibleName(QStringLiteral("跳转到页面"));
    _editor->setAlignment(Qt::AlignCenter);
    _validator = new QIntValidator(1, 1, _editor);
    _editor->setValidator(_validator);
    _editor->installEventFilter(this);
    _jumpStack->addWidget(_jump);
    _jumpStack->addWidget(_editor);
    _center->addWidget(_numbers);
    _center->addWidget(_jumpStack);
    row->addStretch();
    row->addWidget(_previous);
    row->addWidget(_center);
    row->addWidget(_next);
    row->addStretch();
    connect(_previous, &QAbstractButton::clicked, this, [this] { emit pageRequested(_current - 1); });
    connect(_next, &QAbstractButton::clicked, this, [this] { emit pageRequested(_current + 1); });
    connect(_jump, &QAbstractButton::clicked, this, [this] {
        _editor->setText(QString::number(_current));
        _jumpStack->setCurrentWidget(_editor);
        _editor->setFocus();
        _editor->selectAll();
    });
    connect(_editor, &QLineEdit::returnPressed, this, [this] {
        const int page = _editor->text().toInt();
        cancelEdit();
        if (page >= 1 && page <= _total && page != _current)
            emit pageRequested(page);
    });
    connect(_editor, &QLineEdit::editingFinished, this, &Pagination::cancelEdit);
    connect(&Palette::instance(), &Palette::appColorChange, this, &Pagination::updateControls);
    updateControls();
}

void Pagination::setPage(int current, int total)
{
    total = qMax(0, total);
    current = qBound(1, current, qMax(1, total));
    if (_current != current || _total != total)
    {
        _current = current;
        _total = total;
        cancelEdit();
        updateControls();
    }
    setVisible(_total > 1);
}

void Pagination::applyLayout(const ResponsiveLayout::Metrics &metrics)
{
    const int rem = metrics.rootFontSize();
    if (_rem == rem)
        return;
    _rem = rem;
    updateControls();
}

bool Pagination::eventFilter(QObject *object, QEvent *event)
{
    if (object == _editor && event->type() == QEvent::FocusOut)
        cancelEdit();
    if (object == _editor && event->type() == QEvent::KeyPress)
    {
        const int key = static_cast<QKeyEvent *>(event)->key();
        const bool invalidSubmit = (key == Qt::Key_Return || key == Qt::Key_Enter) && !_editor->hasAcceptableInput();
        if (key == Qt::Key_Escape || invalidSubmit)
        {
            cancelEdit();
            _jump->setFocus();
            return true;
        }
    }
    return QWidget::eventFilter(object, event);
}

void Pagination::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateMode();
}

void Pagination::updateControls()
{
    for (auto *button: {_previous, _next, _jump})
        static_cast<PageButton *>(button)->setRem(_rem);
    _previous->setEnabled(_current > 1);
    _next->setEnabled(_current < _total);
    _jump->setText(QStringLiteral("%1/%2").arg(_current).arg(_total));
    _jump->setAccessibleName(QStringLiteral("跳转到页面 %1 / %2").arg(_current).arg(_total));
    _editor->setFont(_jump->font());
    _validator->setTop(qMax(1, _total));
    _editor->setMaxLength(static_cast<int>(QString::number(qMax(1, _total)).size()));
    const auto &colors = Palette::instance();
    _editor->setStyleSheet(
        QStringLiteral("QLineEdit {background:%1;color:%2;border:%5px solid %3;border-radius:%4px;padding:0 %6px;}")
            .arg(colors[ColorRole::SurfaceContainerHighest].name(), colors[ColorRole::OnSurface].name(),
                 colors[ColorRole::Primary].name())
            .arg(Tokens::Radius)
            .arg(Tokens::FocusWidth)
            .arg(Tokens::EditorPadding));
    while (const auto *item = _numberLayout->takeAt(0))
    {
        item->widget()->hide();
        item->widget()->deleteLater();
        delete item;
    }
    for (const int page: pageWindow(_current, _total))
    {
        if (page == -1)
        {
            auto *dots = new QLabel(QStringLiteral("…"), _numbers);
            dots->setAlignment(Qt::AlignCenter);
            dots->setFixedSize(Tokens::EllipsisWidth, Tokens::TargetSize);
            auto palette = dots->palette();
            palette.setColor(QPalette::WindowText, colors[ColorRole::OnSurfaceVariant]);
            dots->setPalette(palette);
            _numberLayout->addWidget(dots);
            dots->show();
            continue;
        }
        auto *button = new PageButton(PageButton::Number, _numbers);
        button->setRem(_rem);
        button->setText(QString::number(page));
        button->setObjectName(QStringLiteral("page%1").arg(page));
        button->setAccessibleName(QStringLiteral("第 %1 页").arg(page));
        button->setChecked(page == _current);
        connect(button, &QAbstractButton::clicked, this, [this, page] {
            if (page != _current)
                emit pageRequested(page);
        });
        _numberLayout->addWidget(button);
        // 已显示的容器中新建控件会延迟显示；先显示再取 sizeHint，避免把页码区域算成 0 宽。
        button->show();
    }
    updateMode();
}

void Pagination::updateMode()
{
    const bool desktop = width() >= Tokens::DesktopMinWidth;
    if (desktop)
        cancelEdit();
    _center->setCurrentWidget(desktop ? _numbers : _jumpStack);
    _center->setFixedSize(desktop ? _numberLayout->sizeHint().width() : _rem * Tokens::JumpWidthRem,
                          Tokens::TargetSize);
}

void Pagination::cancelEdit()
{
    _jumpStack->setCurrentWidget(_jump);
}
