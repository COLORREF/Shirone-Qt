//
// Created by TX on 2026/6/23.
//

#include "ProfileCard.h"
#include "Core/SizeManager/Interaction.h"
#include "AvatarButton.h"
#include "Core/AppResources/AppResources.h"
#include "Core/Defs.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/CardControls/CardFlow.h"
#include "Widgets/RoundedRect.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QKeyEvent>

#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QVBoxLayout>

namespace Metrics = UiMetrics::Profile;

namespace
{
    namespace L = UiMetrics::ProfileLinks;
    class ProfileLink final : public QAbstractButton
    {
    public:
        ProfileLink(QWidget *parent, SvgIcon::Kind icon, const QString &label, bool first, bool last) :
            QAbstractButton(parent),
            _icon(icon),
            _first(first),
            _last(last)
        {
            setAccessibleName(label);
            setToolTip(label);
            setFocusPolicy(Qt::TabFocus);
            setCursor(Qt::PointingHandCursor);
            setAttribute(Qt::WA_Hover);
            if (first && last)
            {
                setText(label);
                setFont(UiFont::make(L::LabelFont, QFont::Bold));
            }
        }
        QSize sizeHint() const override
        {
            return {text().isEmpty()
                        ? Interaction::target(L::Size)
                        : 2 * L::LabelInset + L::Icon + L::LabelGap + fontMetrics().horizontalAdvance(text()),
                    Interaction::target(L::Size)};
        }

    protected:
        void keyPressEvent(QKeyEvent *event) override
        {
            if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
                return click();
            QAbstractButton::keyPressEvent(event);
        }
        void paintEvent(QPaintEvent *) override
        {
            const auto &colors = Palette::instance();
            const auto ink = colors[ColorRole::OnSurface];
            const auto inner = isDown() ? L::PressRadius : L::Radius;
            const int left = _first ? height() / 2 : inner, right = _last ? height() / 2 : inner;
            const auto path = UiShape::corners(rect(), left, right, right, left);
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            if (text().isEmpty())
                p.fillPath(path, colors[ColorRole::SurfaceContainerHighest]);
            if (isDown() || underMouse() || hasFocus())
            {
                auto tint = ink;
                tint.setAlphaF(isDown() ? UiMetrics::Button::PressedOpacity : UiMetrics::Button::HoverOpacity);
                p.fillPath(path, tint);
            }
            if (hasFocus())
            {
                p.setPen(QPen(colors[ColorRole::Primary], UiMetrics::Button::FocusWidth));
                p.drawPath(path);
            }
            const int x = text().isEmpty() ? (width() - L::Icon) / 2 : L::LabelInset;
            SvgIcon::paint(p, _icon, QRect(x, (height() - L::Icon) / 2, L::Icon, L::Icon), ink);
            if (!text().isEmpty())
            {
                const auto label = rect().adjusted(x + L::Icon + L::LabelGap, 0, -L::LabelInset, 0);
                p.setPen(ink);
                p.drawText(label, Qt::AlignVCenter, fontMetrics().elidedText(text(), Qt::ElideRight, label.width()));
            }
        }

    private:
        SvgIcon::Kind _icon;
        bool _first, _last;
    };
} // namespace

ProfileCard::ProfileCard(QWidget *parent) :
    ProfileCard(AppResources::instance().home().profile, parent)
{}

ProfileCard::ProfileCard(const Home::Profile &profile, QWidget *parent) :
    ShironeCard(parent),
    _cardLayout(new QVBoxLayout(this)),
    _avatar(new AvatarButton(this)),
    _name(new QLabel(this)),
    _bio(new QLabel(this))
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    setBorderVisible(false);
    _name->setTextFormat(Qt::PlainText);
    _avatar->setObjectName(QStringLiteral("avatarButton"));

    _cardLayout->setContentsMargins(Metrics::Padding, Metrics::Padding, Metrics::Padding, Metrics::Padding);
    _cardLayout->setSpacing(0);
    _cardLayout->addWidget(_avatar, 0, Qt::AlignHCenter);
    _name->setAlignment(Qt::AlignCenter);
    _bio->setAlignment(Qt::AlignCenter);
    _bio->setWordWrap(true);
    // Shirone title-large (22/28), body-medium (14/21). Component-local typography.
    _bio->setFont(UiFont::make(Metrics::BioFontSize));
    _name->setFont(UiFont::make(Metrics::NameFont, Metrics::NameWeight));
    _name->setFixedHeight(Metrics::NameHeight);
    // The info area has an additional 8px horizontal inset in Profile.astro.
    _name->setContentsMargins(Metrics::TextInset, 0, Metrics::TextInset, 0);
    _bio->setContentsMargins(Metrics::TextInset, 0, Metrics::TextInset, 0);
    _cardLayout->addSpacing(Metrics::AvatarGap);
    _cardLayout->addWidget(_name);
    _cardLayout->addSpacing(Metrics::NameGap);
    // Rich text supplies the CSS line-height without embedding colors in the text.
    _bio->setTextFormat(Qt::RichText);
    _cardLayout->addWidget(_bio);
    if (!profile.links.isEmpty())
    {
        _cardLayout->addSpacing(L::TopGap);
        auto *links = new CardFlow(this, L::Gap, L::Gap, Qt::AlignHCenter);
        for (int i = 0; i < profile.links.size(); ++i)
        {
            const auto &link = profile.links[i];
            auto *button = new ProfileLink(links, link.icon, link.label, i == 0, i + 1 == profile.links.size());
            button->setObjectName("profileLink" + link.label);
            if (!link.url.isEmpty())
                connect(button, &QAbstractButton::clicked, this, [this, url = link.url] { emit linkRequested(url); });
            links->add(button);
        }
        _cardLayout->addWidget(links);
    }
    _cardLayout->addSpacing(L::BottomGap);

    connect(&Palette::instance(), &Palette::appColorChange, this, &ProfileCard::updateColors);
    updateColors();
    auto &resources = AppResources::instance();
    connect(&resources, &AppResources::pixmapReady, this, &ProfileCard::onPixmapReady);
    setProfile(profile.name, profile.bio);
    if (!profile.avatarUrl.isEmpty())
    {
        _avatarUrl = resources.resourceUrl(QUrl(profile.avatarUrl));
        resources.requestImage(_avatarUrl, this);
    }
}

void ProfileCard::setProfile(const QString &name, const QString &bio)
{
    _name->setText(name);
    _bioText = bio;
    applyBio();
}

void ProfileCard::setAvatar(const QPixmap &avatar) const
{
    _avatar->setAvatarPixmap(avatar);
}

void ProfileCard::setCompact(bool compact)
{
    if (_compact == compact)
        return;
    _compact = compact;
    _cardLayout->setContentsMargins(Metrics::Padding, compact ? Metrics::CompactTop : Metrics::Padding,
                                    Metrics::Padding, Metrics::Padding);
    updateAvatarSize();
}

void ProfileCard::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateAvatarSize();
}

void ProfileCard::updateAvatarSize()
{
    const int available = qMax(1, width() - 2 * Metrics::Padding);
    _avatar->setFixedWidth(_compact ? qMin(Metrics::CompactAvatar, available) : available);
    updateGeometry();
}

void ProfileCard::applyBio()
{
    _bio->setText(QStringLiteral("<p style='line-height:%1px; margin:0'>%2</p>")
                      .arg(Metrics::BioLineHeight)
                      .arg(_bioText.toHtmlEscaped()));
    updateGeometry();
}

void ProfileCard::updateColors()
{
    QPalette namePalette = _name->palette();
    namePalette.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurface]);
    _name->setPalette(namePalette);
    QPalette bioPalette = _bio->palette();
    bioPalette.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurfaceVariant]);
    _bio->setPalette(bioPalette);
    update();
}

void ProfileCard::onPixmapReady(QObject *requester, const QUrl &url, const QPixmap &image) const
{
    if (requester == this && url == _avatarUrl)
    {
        // TODO: 空图时在图片区域中央显示重新加载图标，仅左键单击后重新请求，不自动重试。
        setAvatar(image);
    }
}
