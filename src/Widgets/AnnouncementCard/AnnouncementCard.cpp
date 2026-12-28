#include "AnnouncementCard.h"
#include "Core/SizeManager/Interaction.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/CardControls/CardButton.h"
#include "Widgets/UiMotion.h"
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QVBoxLayout>

namespace M = UiMetrics::Announcement;

AnnouncementCard::AnnouncementCard(const Home::Announcement &data, QWidget *parent) :
    SidebarCard(data.title.isEmpty() ? tr("公告") : data.title, parent)
{
    if (!data.enabled || data.text.isEmpty())
    {
        hide();
        return;
    }
    if (data.closable)
    {
        auto *close = new CardButton(SvgIcon::Kind::Close, tr("关闭公告"), CardButton::Style::Plain,
                                     Interaction::target(M::CloseSize), this);
        addHeaderAction(close);
        connect(close, &QAbstractButton::clicked, this, [this, id = data.id] { dismiss(id); });
    }
    auto *text = new QLabel(this);
    text->setFont(UiFont::make(M::FontSize));
    text->setWordWrap(true);
    text->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    text->setTextFormat(Qt::RichText);
    text->setText(QStringLiteral("<p style='line-height:%1px; margin:0'>%2</p>")
                      .arg(M::LineHeight)
                      .arg(data.text.toHtmlEscaped().replace("\n", "<br>")));
    const auto refresh = [text] {
        auto palette = text->palette();
        palette.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurfaceVariant]);
        text->setPalette(palette);
    };
    connect(&Palette::instance(), &Palette::appColorChange, text, refresh);
    refresh();
    contentLayout->addWidget(text);
    if (data.hasAction && !data.actionLabel.isEmpty())
    {
        auto *link = addFooter(data.actionLabel, data.actionExternal);
        connect(link, &QAbstractButton::clicked, this,
                [this, url = QUrl(data.actionUrl)] { emit actionRequested(url); });
    }
}

void AnnouncementCard::dismiss(const QString &id)
{
    setEnabled(false);
    auto *fade = new QGraphicsOpacityEffect(this);
    setGraphicsEffect(fade);
    // 在原布局上裁切，避免收起过程中正文和按钮被压缩。
    layout()->setEnabled(false);
    auto *motion = new UiMotion(this, M::DismissMs, UiMetrics::Motion::Emphasized);
    connect(motion, &UiMotion::valueChanged, this, [this, fade, initial = height()](const QVariant &value) {
        const auto progress = value.toReal();
        fade->setOpacity(progress);
        setFixedHeight(qRound(initial * progress));
    });
    connect(motion, &UiMotion::finished, this, [this, id] {
        hide();
        emit dismissRequested(id);
    });
    motion->play(1, 0);
}
