#include "NavigationDrawer.h"
#include "TopBarButton.h"
#include "Core/AppResources/AppResources.h"
#include "Widgets/ViewportImage.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/CardControls/CardFlow.h"
#include "Widgets/ScrollArea/ScrollArea.h"
#include "Widgets/UiMotion.h"
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QVBoxLayout>
#include <algorithm>

namespace M = UiMetrics::TopBar;
using Icon = UiMetrics::IconKind;
using Role = TopBarButton::Role;

namespace
{
    class Artwork final : public QWidget
    {
    public:
        Artwork(const QString &url, bool portrait, QWidget *parent) :
            QWidget(parent),
            _portrait(portrait)
        {
            if (portrait)
                setFixedSize(M::Portrait + 2 * M::PortraitRing, M::Portrait + 2 * M::PortraitRing);
            auto *request = new ViewportImage(
                this,
                [this](const QImage &image, const QByteArray &) {
                    if (image.isNull())
                        return hide();
                    const int side = qRound(M::Portrait * devicePixelRatioF());
                    _pix = _portrait
                               ? image.scaled(side, side, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation)
                               : image;
                    update();
                },
                [this] { _pix = {}; });
            request->setSource(QUrl(url));
        }
        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
            if (_portrait)
            {
                p.setPen(Qt::NoPen);
                p.setBrush(Palette::instance()[ColorRole::SurfaceBright]);
                p.drawEllipse(rect());
                QPainterPath clip;
                clip.addEllipse(rect().adjusted(M::PortraitRing, M::PortraitRing, -M::PortraitRing, -M::PortraitRing));
                p.setClipPath(clip);
            }
            const QSize area = _portrait ? QSize(M::Portrait, M::Portrait) : size();
            QRect target(QPoint(),
                         _pix.size().scaled(area, _portrait ? Qt::KeepAspectRatioByExpanding : Qt::KeepAspectRatio));
            target.moveCenter(rect().center());
            if (!_portrait)
                target.moveBottom(rect().bottom());
            p.drawImage(target, _pix);
        }

    private:
        bool _portrait;
        QImage _pix;
    };

    class DrawerGroup final : public QWidget
    {
    public:
        DrawerGroup(TopBarButton *head, QWidget *items, bool active, QWidget *parent) :
            QWidget(parent),
            _head(head),
            _items(items)
        {
            auto *layout = new QVBoxLayout(this);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(0);
            layout->addWidget(head);
            layout->addWidget(items);
            head->setCheckable(true);
            head->setChecked(active);
            _height = items->layout()->sizeHint().height();
            items->setFixedHeight(active ? _height : 0);
            items->setVisible(active);
            connect(head, &QAbstractButton::toggled, this, [this, active](bool open) {
                _head->setSelected(active && !open);
                _items->show();
                _items->setEnabled(open);
                _motion.play(_items->height(), open ? _height : 0);
            });
            connect(&_motion, &UiMotion::valueChanged, this, [this](const QVariant &v) {
                _items->setFixedHeight(qRound(v.toReal()));
                update();
            });
            connect(&_motion, &UiMotion::finished, this, [this] { _items->setVisible(_head->isChecked()); });
        }
        void paintEvent(QPaintEvent *) override
        {
            if (!_head->isChecked() && !_items->height())
                return;
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            p.setBrush(Palette::instance()[ColorRole::SurfaceContainer]);
            p.drawRoundedRect(rect(), M::DrawerRadius, M::DrawerRadius);
        }

    private:
        TopBarButton *_head;
        QWidget *_items;
        int _height;
        UiMotion _motion{this, M::TransitionMs, UiMetrics::Motion::Emphasized};
    };
} // namespace

NavigationDrawer::NavigationDrawer(const Home::TopBar &data, const QUrl &active, int rem, QWidget *parent) :
    QWidget(parent)
{
    resize(qMin(M::DrawerWidth, parent->width() - M::DrawerEdge), parent->height());
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto *scroll = new ScrollArea(this);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // 右边缘的拖动热区不遮挡关闭按钮。
    scroll->verticalScrollBar()->setMaximumWidth(M::DrawerGap);
    scroll->setWidgetResizable(true);
    outer->addWidget(scroll);
    auto *body = new QWidget;
    scroll->setWidget(body);
    body->setAutoFillBackground(false);
    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    const auto &profile = AppResources::instance().home().profile;
    auto *header = new QWidget(body);
    header->setObjectName("drawerHeader");
    auto *brand = new QVBoxLayout(header);
    brand->setContentsMargins(M::DrawerInset, M::DrawerTop - M::PortraitRing, M::DrawerInset, M::DrawerSpace);
    brand->setSpacing(M::DrawerGap);
    if (!profile.avatarUrl.isEmpty())
        brand->addWidget(new Artwork(profile.avatarUrl, true, header), 0, Qt::AlignHCenter);
    auto *name = new QLabel(profile.name.isEmpty() ? data.title : profile.name, header);
    name->setTextFormat(Qt::PlainText);
    name->setAlignment(Qt::AlignCenter);
    name->setWordWrap(true);
    name->setFont(UiFont::make(M::DrawerName, QFont::DemiBold));
    brand->addWidget(name);
    if (!profile.links.isEmpty())
    {
        auto *links = new CardFlow(header, M::SocialGap, M::SocialGap, Qt::AlignHCenter);
        for (const auto &item: profile.links)
        {
            auto *link = new TopBarButton(Role::Action, item.label, item.icon, links);
            link->setFixedSize(M::MobileAction, M::MobileAction);
            link->setToolTip(item.label);
            links->add(link);
            if (!item.url.isEmpty())
                connect(link, &QAbstractButton::clicked, this, [this, url = item.url] { emit linkRequested(url); });
        }
        brand->addWidget(links);
    }
    auto *close = new TopBarButton(Role::Action, tr("关闭导航"), Icon::Close, header);
    close->setFixedSize(M::MobileAction, M::MobileAction);
    close->move(width() - close->width() - M::DrawerGap, M::DrawerGap);
    connect(close, &QAbstractButton::clicked, this, &NavigationDrawer::closeRequested);
    setFocusProxy(close);
    layout->addWidget(header);

    auto *nav = new QVBoxLayout;
    nav->setContentsMargins(M::DrawerInset, 0, M::DrawerInset, M::DrawerSpace);
    nav->setSpacing(0);
    auto *line = new QWidget(body);
    line->setObjectName("drawerRule");
    line->setFixedHeight(M::Divider);
    nav->addWidget(line);
    nav->addSpacing(M::DrawerSpace);
    const auto row = [&](const Home::NavLink &item, Role role) {
        auto *button = new TopBarButton(role, item.label, item.icon, body);
        button->setRem(rem);
        button->setLink(item);
        button->setSelected(item.url == active);
        button->setFixedHeight(role == Role::Child ? M::ChildRow : M::DrawerRow);
        if (item.children.isEmpty())
            connect(button, &QAbstractButton::clicked, this, [this, url = item.url] { emit linkRequested(url); });
        return button;
    };
    for (const auto &link: data.links)
    {
        auto *head = row(link, Role::Drawer);
        if (link.children.isEmpty())
        {
            nav->addWidget(head);
            continue;
        }
        auto *items = new QWidget(body);
        auto *children = new QVBoxLayout(items);
        children->setContentsMargins(M::GroupInset, 0, M::GroupInset, M::GroupInset);
        children->setSpacing(0);
        for (const auto &child: link.children)
            children->addWidget(row(child, Role::Child));
        const bool current = std::any_of(link.children.cbegin(), link.children.cend(),
                                         [&](const auto &child) { return child.url == active; });
        nav->addWidget(new DrawerGroup(head, items, current, body));
    }
    layout->addLayout(nav);
    layout->addStretch();
    if (!profile.drawerIllustration.isEmpty())
    {
        auto *illustration = new Artwork(profile.drawerIllustration, false, body);
        illustration->setFixedHeight(qRound(parent->height() * M::IllustrationRatio));
        layout->addWidget(illustration);
    }
    const auto refresh = [this] {
        const auto &c = Palette::instance();
        setObjectName("navigationDrawer");
        setAttribute(Qt::WA_StyledBackground);
        setStyleSheet(
            QStringLiteral(
                "#navigationDrawer { background:%1; border-top-right-radius:%2px;border-bottom-right-radius:%2px; } "
                "#drawerHeader { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 %3,stop:1 "
                "%1);border-top-right-radius:%2px; }"
                "QLabel{color:%4} #drawerRule{background:%5}")
                .arg(c[ColorRole::SurfaceContainerLow].name())
                .arg(M::DrawerRadius)
                .arg(c[ColorRole::SurfaceContainerHigh].name(), c[ColorRole::OnSurface].name(),
                     c[ColorRole::OutlineVariant].name()));
    };
    connect(&Palette::instance(), &Palette::appColorChange, this, refresh);
    refresh();
}
