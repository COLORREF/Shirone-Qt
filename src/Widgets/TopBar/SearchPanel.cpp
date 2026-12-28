#include "SearchPanel.h"
#include "TopBarButton.h"
#include "Core/AppResources/AppResources.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/ScrollArea/ScrollArea.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <algorithm>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QScrollBar>
#include <QVBoxLayout>

namespace M = UiMetrics::TopBar;
using Icon = UiMetrics::IconKind;
using Role = TopBarButton::Role;

namespace
{
    class Result final : public QAbstractButton
    {
    public:
        Result(const Home::PostSummary &post, const QString &term, int rem, QWidget *parent) :
            QAbstractButton(parent),
            _term(term),
            _rem(rem)
        {
            setText(post.title);
            setAccessibleName(post.title);
            setFocusPolicy(Qt::TabFocus);
            setCursor(Qt::PointingHandCursor);
            setFixedHeight(M::ResultHeight);
            _detail = post.description.simplified();
            if (_detail.isEmpty())
                _detail = post.category.name;
            connect(&Palette::instance(), &Palette::appColorChange, this, qOverload<>(&QWidget::update));
        }

    protected:
        void keyPressEvent(QKeyEvent *e) override
        {
            if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter)
                return click();
            QAbstractButton::keyPressEvent(e);
        }
        void paintEvent(QPaintEvent *) override
        {
            const auto &c = Palette::instance();
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            if (hasFocus() || underMouse() || isDown())
            {
                p.setPen(Qt::NoPen);
                auto layer = c[ColorRole::Primary];
                layer.setAlphaF(isDown() ? M::PressedOpacity : M::HoverOpacity);
                p.setBrush(layer);
                p.drawRoundedRect(rect(), M::ResultRadius, M::ResultRadius);
            }
            const int icon = qRound(_rem * M::ActionIconRem);
            const int right = width() - M::ResultInset - icon;
            SvgIcon::paint(p, Icon::Chevron, QRect(right, (height() - icon) / 2, icon, icon), c[ColorRole::Primary]);
            const auto line = [&](const QString &value, int y, ColorRole role) {
                const auto metrics = p.fontMetrics();
                const auto shown = metrics.elidedText(value, Qt::ElideRight, right - M::ResultInset - M::SearchInset);
                p.setPen(c[role]);
                p.drawText(QPoint(M::ResultInset, y), shown);
                const auto start = shown.indexOf(_term, 0, Qt::CaseInsensitive);
                if (start >= 0)
                {
                    p.setPen(c[ColorRole::Primary]);
                    p.drawText(QPoint(M::ResultInset + metrics.horizontalAdvance(shown.left(start)), y),
                               shown.mid(start, _term.size()));
                }
            };
            p.setFont(UiFont::make(_rem, QFont::Medium));
            line(text(), height() / 2 - M::ResultGap, ColorRole::OnSurface);
            p.setFont(UiFont::make(qRound(_rem * M::LabelRem)));
            line(_detail, height() / 2 + _rem + M::ResultGap, ColorRole::OnSurfaceVariant);
        }

    private:
        QString _term, _detail;
        int _rem;
    };
} // namespace

SearchPanel::SearchPanel(TopBarButton *anchor, int rem, bool mobile, QWidget *parent) :
    QWidget(parent),
    _mobile(mobile),
    _rem(rem),
    _side(mobile ? qRound(M::MobileFieldRem * rem) : anchor->height()),
    _resultsTop(mobile ? _side + 2 * M::SearchPad : rem * M::ResultsTopRem - anchor->y()),
    _field(new QWidget(this)),
    _input(new QLineEdit(_field)),
    _clear(new TopBarButton(Role::Action, tr("清空"), Icon::Close, _field)),
    _results(new ScrollArea(this))
{
    setObjectName("searchPanel");
    if (mobile)
    {
        setGeometry(parent->rect());
        auto *back = new TopBarButton(Role::Action, tr("返回"), Icon::ArrowBack, this);
        back->setGeometry(M::SearchInset, M::SearchPad, M::MobileAction, _side);
        connect(back, &QAbstractButton::clicked, this, &SearchPanel::closeRequested);
    }
    else
    {
        const int w = qMin(M::ResultsWidthRem * rem, parent->width() - 2 * M::SearchInset);
        setGeometry(anchor->geometry().right() + 1 - w, anchor->y(), w,
                    qMin(parent->height() - anchor->y() - rem, _resultsTop + M::ResultsHeightRem * rem));
    }
    _field->setObjectName("searchField");
    auto *bar = new QHBoxLayout(_field);
    bar->setSizeConstraint(QLayout::SetNoConstraint);
    bar->setContentsMargins(0, 0, 0, 0);
    bar->setSpacing(0);
    auto *symbol = new TopBarButton(Role::Action, anchor->text(), Icon::Search, _field);
    symbol->setFocusPolicy(Qt::NoFocus);
    symbol->setAttribute(Qt::WA_TransparentForMouseEvents);
    symbol->setFixedSize(_side, _side);
    bar->addWidget(symbol);
    _input->setPlaceholderText(anchor->text());
    _input->setAccessibleName(anchor->text());
    _input->setFont(UiFont::make(rem));
    _input->setFrame(false);
    _input->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    _input->installEventFilter(this);
    bar->addWidget(_input, 1);
    _clear->setFixedSize(_side, _side);
    _clear->hide();
    bar->addWidget(_clear);
    connect(_clear, &QAbstractButton::clicked, this, [this] {
        _input->clear();
        _input->setFocus();
    });
    setFocusProxy(_input);
    _results->setFrameShape(QFrame::NoFrame);
    _results->setWidgetResizable(true);
    _results->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *body = new QWidget;
    _list = new QVBoxLayout(body);
    const int pad = mobile ? M::SearchInset : M::SearchPad;
    _list->setContentsMargins(pad, pad, pad, pad);
    _list->setSpacing(M::ResultGap);
    _list->setAlignment(Qt::AlignTop);
    _results->setWidget(body);
    body->setAutoFillBackground(false);
    connect(_input, &QLineEdit::textChanged, this, &SearchPanel::search);
    connect(_input, &QLineEdit::returnPressed, this, [this] {
        if (auto *first = _results->widget()->findChild<QAbstractButton *>())
            first->click();
    });
    connect(&Palette::instance(), &Palette::appColorChange, this, &SearchPanel::refreshColors);
    refreshColors();
    search();
    if (mobile)
        positionField(width() - 2 * M::SearchInset - M::MobileAction - M::SearchPad);
    else
    {
        connect(&_expand, &UiMotion::valueChanged, this,
                [this](const QVariant &v) { positionField(qRound(v.toReal())); });
        positionField(_side);
        _expand.play(_side, M::SearchWidthRem * rem);
    }
}

void SearchPanel::positionField(int w)
{
    _field->setGeometry(width() - w - (_mobile ? M::SearchInset : 0), _mobile ? M::SearchPad : 0, w, _side);
    updateResults();
}

void SearchPanel::refreshColors()
{
    const auto &c = Palette::instance();
    setStyleSheet(QStringLiteral("#searchField{background:%1;border-radius:%2px}QLineEdit{background:transparent;color:"
                                 "%3;selection-background-color:%4}QLabel{color:%5}")
                      .arg(c[ColorRole::SurfaceContainerHigh].name())
                      .arg(_side / 2)
                      .arg(c[ColorRole::OnSurface].name(), c[ColorRole::SecondaryContainer].name(),
                           c[ColorRole::OnSurfaceVariant].name()));
    update();
}

void SearchPanel::search()
{
    const QString term = _input->text().simplified();
    _clear->setVisible(!_input->text().isEmpty());
    while (auto *item = _list->takeAt(0))
    {
        delete item->widget();
        delete item;
    }
    auto *body = _list->parentWidget();
    auto *label = new QLabel(body);
    label->setTextFormat(Qt::PlainText);
    _list->addWidget(label);
    if (!term.isEmpty())
    {
        const auto terms = term.split(' ');
        const auto &posts = AppResources::instance().home().posts;
        for (const auto &post: posts)
        {
            QString haystack = post.title + " " + post.description + " " + post.category.name;
            for (const auto &tag: post.tags)
                haystack += " " + tag.name;
            if (!std::all_of(terms.cbegin(), terms.cend(),
                             [&](const QString &word) { return haystack.contains(word, Qt::CaseInsensitive); }))
                continue;
            auto *result = new Result(post, term, _rem, body);
            connect(result, &QAbstractButton::clicked, this, [this, id = post.id] { emit postRequested(id); });
            _list->addWidget(result);
        }
    }
    const int n = _list->count() - 1;
    label->setText(n                ? tr("找到 %1 条结果").arg(n)
                   : term.isEmpty() ? tr("输入关键词搜索文章")
                                    : tr("没有找到相关结果"));
    label->setFont(UiFont::make(n ? qRound(_rem * M::LabelRem) : _rem));
    label->setFixedHeight(n ? M::ResultCountHeight : M::SearchIdleHeight);
    label->setAlignment(n ? Qt::AlignLeft | Qt::AlignVCenter : Qt::AlignCenter);
    label->setContentsMargins(n ? M::ResultInset : 0, n ? 0 : _side + M::SearchInset, 0, 0);
    for (int i = 0; i < _list->count(); ++i)
        _list->itemAt(i)->widget()->show();
    _results->verticalScrollBar()->setValue(0);
    updateResults();
}

void SearchPanel::updateResults()
{
    const bool show = _mobile || !_input->text().trimmed().isEmpty();
    _results->setVisible(show);
    const int h = height() - _resultsTop;
    _results->setGeometry(0, _resultsTop, width(), _mobile ? h : qMin(h, _list->sizeHint().height()));
    if (!_mobile)
    {
        QRegion region(_field->geometry());
        if (show)
            region += QRect(0, _side, width(), _results->geometry().bottom() + 1 - _side);
        setMask(region);
    }
    update();
}

bool SearchPanel::eventFilter(QObject *target, QEvent *event)
{
    if (target == _input && event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Down)
    {
        if (auto *first = _results->widget()->findChild<QAbstractButton *>())
            first->setFocus(Qt::TabFocusReason);
        return true;
    }
    return QWidget::eventFilter(target, event);
}

void SearchPanel::paintEvent(QPaintEvent *)
{
    const auto &c = Palette::instance();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    if (_mobile)
        p.fillRect(rect(), c[ColorRole::Surface]);
    else if (!_results->isHidden())
    {
        p.setBrush(c[ColorRole::SurfaceContainerLow]);
        p.drawRoundedRect(_results->geometry(), M::ResultRadius, M::ResultRadius);
    }
    if (!_results->isHidden() && _list->count() == 1)
    {
        const int side = qRound(_rem * M::MobileFieldRem);
        QRect box(0, 0, side, side);
        box.moveCenter(QPoint(width() / 2, _resultsTop + M::SearchIdleHeight / 2 - M::SearchPad));
        p.setBrush(c[ColorRole::SurfaceContainerHigh]);
        p.drawEllipse(box);
        const int inset = side / 4;
        SvgIcon::paint(p, _input->text().trimmed().isEmpty() ? Icon::SearchRounded : Icon::SearchOff,
                       box.adjusted(inset, inset, -inset, -inset), c[ColorRole::OnSurfaceVariant]);
    }
}
