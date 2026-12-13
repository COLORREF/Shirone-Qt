#include "Core/SizeManager/UiMetrics.h"
#include "Core/UiFont.h"
//
// Created by TX on 2026/6/23.
//

#include "AvatarButton.h"
#include "Core/AppResources/AppResources.h"
#include "ProfileCard.h"
#include <array>
#include "Widgets/CardControls/CardButton.h"

#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QVBoxLayout>

#include "Core/Paltette/Palette.h"
#include "Core/Theme/ThemeModeController.h"

constexpr int kCornerRadius = UiMetrics::CardRadius;

ProfileCard::ProfileCard(QWidget *parent) :
    QWidget(parent),
    _cardLayout(new QVBoxLayout(this)),
    _avatar(new AvatarButton(this)),
    _name(new QLabel(this)),
    _bio(new QLabel(this)),
    _accent(new QWidget(this))
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    setAttribute(Qt::WA_TranslucentBackground, false);
    setAutoFillBackground(false);
    _avatar->setObjectName(QStringLiteral("avatarButton"));

    constexpr int padding = UiMetrics::CardPadding;
    _cardLayout->setContentsMargins(padding, padding, padding, padding);
    _cardLayout->setSpacing(0);
    _cardLayout->addWidget(_avatar, 0, Qt::AlignHCenter);
    _name->setAlignment(Qt::AlignCenter);
    _bio->setAlignment(Qt::AlignCenter);
    _bio->setWordWrap(true);
    // Shirone title-large (22/28), body-medium (14/21). Component-local typography.
    QFont bioFont = UiFont::make(UiMetrics::Profile::BioFontSize);
    bioFont.setFamilies({QStringLiteral("Outfit"), QStringLiteral("Yozai")});
    _bio->setFont(bioFont);
    QFont nameFont = UiFont::make(22, QFont::Bold);
    nameFont.setFamilies({QStringLiteral("Outfit"), QStringLiteral("Yozai")});
    nameFont.setBold(true);
    nameFont.setPixelSize(22);
    _name->setFont(nameFont);
    _name->setFixedHeight(28);
    // The info area has an additional 8px horizontal inset in Profile.astro.
    _name->setContentsMargins(8, 0, 8, 0);
    _bio->setContentsMargins(8, 0, 8, 0);
    _accent->setFixedSize(20, 4);
    _cardLayout->addSpacing(12);
    _cardLayout->addWidget(_name);
    _cardLayout->addSpacing(4);
    _cardLayout->addWidget(_accent, 0, Qt::AlignHCenter);
    _cardLayout->addSpacing(8);
    // Rich text supplies the CSS line-height without embedding colors in the text.
    _bio->setTextFormat(Qt::RichText);
    _cardLayout->addWidget(_bio);
    _cardLayout->addSpacing(UiMetrics::ProfileLinks::TopGap);
    auto *links = new QHBoxLayout;
    links->setContentsMargins(0, 0, 0, 0);
    links->setSpacing(UiMetrics::ProfileLinks::Gap);
    links->addStretch();
    struct SocialLink
    {
        SvgIcon::Kind icon;
        const char *name;
    };

    constexpr std::array<SocialLink, 3> socials = {{
        {.icon = SvgIcon::Kind::XTwitter, .name = "X"},
        {.icon = SvgIcon::Kind::Steam, .name = "Steam"},
        {.icon = SvgIcon::Kind::GitHub, .name = "GitHub"},
    }};
    for (const auto &[icon, n]: socials)
    {
        const auto name = QString::fromLatin1(n);
        auto *button =
            new CardButton(icon, name, CardButton::Style::Standard, UiMetrics::IconButton::StandardSize, this);
        button->setObjectName(QStringLiteral("profileLink%1").arg(name));
        links->addWidget(button);
    }
    links->addStretch();
    _cardLayout->addLayout(links);
    _cardLayout->addSpacing(UiMetrics::ProfileLinks::BottomGap);

    // 色相 / 主题切换 → 重绘
    connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&ProfileCard::update));
    connect(&ThemeModeController::controller(), &ThemeModeController::appThemeChange, this,
            QOverload<>::of(&ProfileCard::update));
    connect(&Palette::instance(), &Palette::appColorChange, this, &ProfileCard::updateColors);
    updateColors();
    auto &resources = AppResources::instance();
    connect(&resources, &AppResources::pixmapReady, this, &ProfileCard::onPixmapReady);
    const auto &profile = resources.home().profile;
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
    _cardLayout->setContentsMargins(UiMetrics::CardPadding, compact ? 16 : UiMetrics::CardPadding,
                                    UiMetrics::CardPadding, UiMetrics::CardPadding);
    updateAvatarSize();
}

void ProfileCard::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateAvatarSize();
}

// ── 绘制圆角卡片背景 + 边框（颜色直接从 Palette 获取） ──
void ProfileCard::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::RenderHint::Antialiasing);

    const QRectF r = rect().toRectF().adjusted(0, 0, -0.5, -0.5);

    // 背景
    QPainterPath bgPath;
    bgPath.addRoundedRect(r, kCornerRadius, kCornerRadius);
    painter.fillPath(bgPath, Palette::instance()[ColorRole::CardBg]);
}

void ProfileCard::updateAvatarSize()
{
    const int available = qMax(1, width() - 2 * UiMetrics::CardPadding);
    _avatar->setFixedWidth(_compact ? qMin(176, available) : available);
    updateGeometry();
}

void ProfileCard::applyBio()
{
    _bio->setText(QStringLiteral("<p style='line-height:%1px; margin:0'>%2</p>")
                      .arg(UiMetrics::Profile::BioLineHeight)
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
    _accent->setStyleSheet(
        QStringLiteral("background-color:%1; border-radius:2px;").arg(Palette::instance()[ColorRole::Primary].name()));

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
