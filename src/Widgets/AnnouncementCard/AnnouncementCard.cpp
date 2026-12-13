#include "Core/Defs.h"
#include "AnnouncementCard.h"
#include "Widgets/CardControls/CardButton.h"
#include "Core/UiFont.h"
#include "Core/Paltette/Palette.h"
#include <QLabel>
#include <QVBoxLayout>

namespace Metrics = UiMetrics::Announcement;

AnnouncementCard::AnnouncementCard(QWidget *parent) :
    SidebarCard(QStringLiteral("公告"), parent)
{
    _text = new QLabel(this);
    _text->setFont(UiFont::make(Metrics::FontSize));
    _text->setWordWrap(true);
    _text->setMinimumWidth(0);
    _text->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    _text->setTextFormat(Qt::RichText);
    const auto recolor = [this] {
        QPalette palette = _text->palette();
        palette.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurfaceVariant]);
        _text->setPalette(palette);
    };
    connect(&Palette::instance(), &Palette::appColorChange, _text, recolor);
    recolor();
    contentLayout->addWidget(_text);
    contentLayout->setSpacing(Metrics::Gap);
    auto *actions = new QHBoxLayout;
    actions->setSpacing(Metrics::ActionGap);
    _actionButton =
        new CardButton(SvgIcon::Kind::Outward, QString(), CardButton::Style::TonalText, Metrics::ActionSize, this);
    actions->addWidget(_actionButton);
    actions->addStretch();
    _closeButton = new CardButton(SvgIcon::Kind::Close, QStringLiteral("关闭公告"), CardButton::Style::Close,
                                  Metrics::CloseSize, this);
    actions->addWidget(_closeButton);
    contentLayout->addLayout(actions);
    connect(_closeButton, &QAbstractButton::clicked, this, [this] {
        _dismissedId = _id;
        applyVisibility();
        emit dismissRequested(_id);
    });
    connect(_actionButton, &QAbstractButton::clicked, this, [this] {
        if (!_actionButton->property("actionUrl").toString().isEmpty())
            emit actionRequested(_actionButton->property("actionUrl").toString());
    });
    setVisible(false);
}

void AnnouncementCard::setAnnouncement(const AnnouncementData &data)
{
    _enabled = data.enabled;
    if (!data.title.isEmpty())
        setTitle(data.title);
    _id = data.id;
    // 与参考实现一致：转义文本后按 1.6 倍行高渲染，避免把内容当作 HTML 执行。
    const QString html = data.text.toHtmlEscaped().replace("\n", "<br>");
    _text->setText(QStringLiteral("<p style='line-height:%1%; margin:0'>").arg(Metrics::LineHeightPercent) + html +
                   "</p>");
    _actionButton->setProperty("actionUrl", data.actionUrl);
    _actionButton->setLabel(data.actionLabel);
    _closeButton->setVisible(data.closable);
    applyAction();
    applyVisibility();
}

void AnnouncementCard::applyVisibility()
{
    // 同一条公告被关闭后保持隐藏；公告 id 变化时重新出现。
    const bool dismissed = !_id.isEmpty() && _id == _dismissedId;
    setVisible(_enabled && !dismissed);
}

void AnnouncementCard::applyAction()
{
    const bool hasAction = !_actionButton->text().isEmpty();
    _actionButton->setVisible(hasAction);
}
