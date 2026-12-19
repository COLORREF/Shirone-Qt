#include "ArchiveControls.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QPainter>

namespace ArchiveControls
{
    namespace M = UiMetrics::Archive;
    using Icon = SvgIcon::Kind;

    Motion::Motion(QObject *parent, int duration, const std::array<QPointF, 2> &curve) :
        QVariantAnimation(parent)
    {
        QEasingCurve easing(QEasingCurve::BezierSpline);
        easing.addCubicBezierSegment(curve[0], curve[1], {1, 1});
        setEasingCurve(easing);
        setDuration(duration);
        connect(&DisplaySettings::instance(), &DisplaySettings::motionChanged, this, [this](bool reduced) {
            if (reduced && state() == Running)
                setCurrentTime(this->duration());
        });
    }

    void Motion::play(qreal from, qreal to)
    {
        // 双向均正向应用缓动曲线，快速反向时从当前画面接续。
        stop();
        {
            const QSignalBlocker blocker(this);
            setCurrentTime(0);
            setStartValue(from);
            setEndValue(to);
        }
        start();
        if (DisplaySettings::instance().options().reduceMotion)
            setCurrentTime(duration());
    }

    class Button : public QAbstractButton
    {
    public:
        Button(QWidget *parent, Scale scale, const QString &label, qreal heightRem) :
            QAbstractButton(parent),
            s(scale)
        {
            setText(label);
            setAccessibleName(label);
            setFixedHeight(qRound(s.rem * heightRem));
            setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            setCursor(Qt::PointingHandCursor);
            setFocusPolicy(Qt::StrongFocus);
            connect(&colors, &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
        }

    protected:
        const Scale s;
        Palette &colors = Palette::instance();
        bool active() const
        {
            return underMouse() || hasFocus() || isDown();
        }
        virtual void draw(QPainter &p) = 0;

        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            if (active())
            {
                auto layer = colors[ColorRole::OnSurface];
                layer.setAlphaF(isDown() ? M::Pressed : M::Hover);
                p.setBrush(layer);
                p.drawRoundedRect(rect(), M::ItemRadius, M::ItemRadius);
            }
            draw(p);
            if (hasFocus())
            {
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(colors[ColorRole::Secondary], M::Focus));
                p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), M::ItemRadius, M::ItemRadius);
            }
        }

        void label(QPainter &p, QRect area, const QString &value, ColorRole role, int size,
                   QFont::Weight weight = QFont::Normal, Qt::Alignment align = Qt::AlignLeft) const
        {
            p.setFont(UiFont::make(s.px(size), weight));
            p.setPen(colors[role]);
            p.drawText(area, align | Qt::AlignVCenter, p.fontMetrics().elidedText(value, Qt::ElideRight, area.width()));
            p.setPen(Qt::NoPen);
        }
    };

    class Segment final : public Button
    {
    public:
        using Button::Button;
        void draw(QPainter &p) override
        {
            if (isChecked())
            {
                p.setBrush(colors[ColorRole::SecondaryContainer]);
                p.drawRoundedRect(rect(), M::ItemRadius, M::ItemRadius);
                const int textWidth =
                    QFontMetrics(UiFont::make(s.px(M::Label), QFont::Medium)).horizontalAdvance(text());
                const int iconX = (width() - textWidth - s.rem - s.rem / 4) / 2;
                SvgIcon::paint(p, Icon::Check, QRect(iconX, (height() - s.rem) / 2, s.rem, s.rem),
                               colors[ColorRole::OnSecondaryContainer]);
            }
            label(p, rect().adjusted(isChecked() ? s.rem + s.rem / 4 : 0, 0, 0, 0), text(),
                  isChecked() ? ColorRole::OnSecondaryContainer : ColorRole::OnSurfaceVariant, M::Label, QFont::Medium,
                  Qt::AlignHCenter);
        }
    };

    QAbstractButton *segment(QWidget *parent, Scale scale, const QString &title)
    {
        auto *button = new Segment(parent, scale, title, M::SwitchRem);
        button->setCheckable(true);
        return button;
    }

    class Header final : public Button
    {
    public:
        Header(QWidget *parent, Scale scale, const QString &title, int count, bool open) :
            Button(parent, scale, title, M::HeaderRem),
            _count(QStringLiteral("%1 篇文章").arg(count)),
            _angle(open ? M::ChevronOpenAngle : 0.)
        {
            setCheckable(true);
            setChecked(open);
            auto *rotation = new Motion(this, M::ChevronMs, UiMetrics::Motion::Decelerate);
            connect(rotation, &QVariantAnimation::valueChanged, this, [this](const QVariant &frame) {
                _angle = frame.toReal();
                update();
            });
            connect(this, &QAbstractButton::toggled, this,
                    [this, rotation](bool expanded) { rotation->play(_angle, expanded ? M::ChevronOpenAngle : 0.); });
            setAccessibleName(title + " " + _count);
        }

        void draw(QPainter &p) override
        {
            const int gap = s.narrow ? s.px(M::RowGap) : s.rem;
            const int dot = s.px(M::RowGap);
            const int x = s.px(M::Inset);
            const int end = width() - (s.narrow ? x : s.px(M::RowGap)) - s.rem;
            const int countWidth = QFontMetrics(UiFont::make(s.px(M::Label))).horizontalAdvance(_count) + 2;
            const int countX = end - s.rem - gap - countWidth;
            const int left = x + dot + gap;
            if (active())
            {
                p.setBrush(colors[ColorRole::SurfaceContainer]);
                p.drawRoundedRect(rect(), M::Radius, M::Radius);
            }
            p.setPen(QPen(colors[ColorRole::Primary], M::Ring));
            p.setBrush(colors[ColorRole::Surface]);
            p.drawEllipse(QPoint(x + dot / 2, height() / 2), (dot - M::Ring) / 2, (dot - M::Ring) / 2);
            label(p, {left, 0, countX - gap - left, height()}, text(), ColorRole::OnSurface, M::Heading, QFont::Bold);
            label(p, {countX, 0, countWidth, height()}, _count, ColorRole::OnSurfaceVariant, M::Label);
            const int icon = s.px(M::ChevronSize);
            p.save();
            p.translate(end, height() / 2);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.rotate(_angle);
            SvgIcon::paint(p, Icon::ArrowDown, QRect(-icon / 2, -icon / 2, icon, icon),
                           colors[active() ? ColorRole::Primary : ColorRole::OnSurfaceVariant]);
            p.restore();
        }

    private:
        QString _count;
        qreal _angle;
    };

    QAbstractButton *header(QWidget *parent, Scale scale, const QString &title, int count, bool open)
    {
        return new Header(parent, scale, title, count, open);
    }

    class Post final : public Button
    {
    public:
        Post(QWidget *parent, Scale scale, const Home::PostSummary &data) :
            Button(parent, scale, data.title, M::RowRem),
            _date(data.publishedAt.date().toString("MM-dd")),
            _category(data.category.name)
        {
            QStringList tags;
            for (const auto &tag: data.tags)
                tags.append("#" + tag.name);
            _tags = tags.join(' ');
            setToolTip(text());
        }

        void draw(QPainter &p) override
        {
            const int inset = s.px(M::Inset);
            const int gap = s.narrow ? inset : s.px(M::RowGap);
            const int date = s.px(s.narrow ? M::NarrowDateWidth : M::DateWidth);
            const int node = s.px(M::Dot);
            label(p, {inset, 0, date, height()}, _date, ColorRole::OnSurfaceVariant, M::Label);
            const int radius = qRound(node * (active() ? M::NodeScale : 1.) / 2);
            p.setBrush(colors[active() ? ColorRole::Primary : ColorRole::OnSurfaceVariant]);
            p.drawEllipse(QPoint(inset + date + gap + node / 2, height() / 2), radius, radius);
            int left = inset + date + gap * 2 + node + (active() ? s.px(M::HoverShift) : 0);
            int end = width() - inset;
            if (s.rem == UiMetrics::Viewport::NormalRem && !_tags.isEmpty())
            {
                const int tags = qMin(qRound(width() * M::TagFraction),
                                      QFontMetrics(UiFont::make(s.px(M::Label))).horizontalAdvance(_tags));
                label(p, {end - tags, 0, tags, height()}, _tags, ColorRole::OnSurfaceVariant, M::Label);
                end -= tags + gap;
            }
            if (!_category.isEmpty())
            {
                const auto font = UiFont::make(s.px(M::Badge), QFont::DemiBold);
                const int limit = s.narrow ? qMin(s.px(M::CategoryLimit), (end - left) / 2) : (end - left) / 2;
                const int w = qMin(limit, QFontMetrics(font).horizontalAdvance(_category) + s.px(M::RowGap));
                const int h = s.px(M::BadgeHeight);
                QRect badge(left, (height() - h) / 2, w, h);
                p.setBrush(colors[active() ? ColorRole::Primary : ColorRole::PrimaryContainer]);
                p.drawRoundedRect(badge, M::BadgeRadius, M::BadgeRadius);
                label(p, badge, _category, active() ? ColorRole::OnPrimary : ColorRole::OnPrimaryContainer, M::Badge,
                      QFont::DemiBold, Qt::AlignHCenter);
                left += w + inset;
            }
            label(p, {left, 0, end - left, height()}, text(), active() ? ColorRole::Primary : ColorRole::OnSurface,
                  M::Body, QFont::Bold);
        }

    private:
        QString _date, _category, _tags;
    };

    QAbstractButton *post(QWidget *parent, Scale scale, const Home::PostSummary &data)
    {
        return new Post(parent, scale, data);
    }

    class DirectoryLink final : public Button
    {
    public:
        DirectoryLink(QWidget *parent, Scale scale, const QString &title, bool tag, int count = -1) :
            Button(parent, scale, title, tag || count < 0 ? M::RowRem : M::IndexRem),
            _tag(tag),
            _count(count)
        {}

        void draw(QPainter &p) override
        {
            const int pad = s.px(M::Inset);
            int left = pad;
            const int icon = s.px(M::ChevronSize);
            if (_count < 0)
            {
                const QString title = _tag ? QStringLiteral("标签") : QStringLiteral("分类");
                label(p, {left, 0, 2 * s.rem, height()}, title, ColorRole::OnSurfaceVariant, M::Label, QFont::DemiBold);
                left += 2 * s.rem;
                SvgIcon::paint(p, Icon::Chevron, QRect(left, (height() - icon) / 2, icon, icon),
                               colors[ColorRole::Outline]);
                left += icon;
                label(p, {left, 0, width() - left, height()}, text(), ColorRole::Primary, M::Body, QFont::DemiBold);
                p.fillRect(0, height() - 1, width(), 1, colors[ColorRole::OutlineVariant]);
                return;
            }
            if (_tag)
            {
                p.setBrush(colors[active() ? ColorRole::Primary : ColorRole::SecondaryContainer]);
                p.drawRoundedRect(rect(), height() / 2, height() / 2);
                const int badgeWidth = s.px(M::Heading);
                const int badgeHeight = s.rem + 2;
                QRect badge(width() - pad - badgeWidth, (height() - badgeHeight) / 2, badgeWidth, badgeHeight);
                QColor tint = colors[active() ? ColorRole::OnPrimary : ColorRole::Primary];
                tint.setAlphaF(.12);
                p.setBrush(tint);
                p.drawRoundedRect(badge, badgeHeight / 2, badgeHeight / 2);
                label(p, badge, QString::number(_count), active() ? ColorRole::OnPrimary : ColorRole::OnSurface,
                      M::Badge, QFont::DemiBold, Qt::AlignHCenter);
                label(p, rect().adjusted(pad, 0, -badgeWidth - pad, 0), text(),
                      active() ? ColorRole::OnPrimary : ColorRole::OnSecondaryContainer, M::Body, QFont::Medium,
                      Qt::AlignHCenter);
                return;
            }
            const int side = s.rem * 2;
            p.setBrush(colors[ColorRole::PrimaryContainer]);
            p.drawRoundedRect(left, (height() - side) / 2, side, side, M::ItemRadius, M::ItemRadius);
            SvgIcon::paint(p, Icon::Folder, QRect(left + (side - icon) / 2, (height() - icon) / 2, icon, icon),
                           colors[ColorRole::OnPrimaryContainer]);
            left += side + pad;
            const int end = width() - pad - 2 * s.rem;
            label(p, {left, 0, end - left, height()}, text(), ColorRole::OnSurface, M::Body, QFont::DemiBold);
            const int rule = left + p.fontMetrics().horizontalAdvance(text()) + pad;
            if (rule < end)
            {
                p.setPen(QPen(colors[ColorRole::OutlineVariant], 1, Qt::DotLine));
                p.drawLine(rule, height() / 2, end, height() / 2);
            }
            label(p, {end, 0, 2 * s.rem, height()}, QString::number(_count), ColorRole::Primary, M::Body, QFont::Bold,
                  Qt::AlignRight);
        }

    private:
        bool _tag;
        int _count;
    };

    QAbstractButton *indexEntry(QWidget *parent, Scale scale, const Home::TaxonomyItem &item, bool tag)
    {
        return new DirectoryLink(parent, scale, item.name, tag, item.count);
    }

    QAbstractButton *breadcrumb(QWidget *parent, Scale scale, const QString &value, bool tag)
    {
        return new DirectoryLink(parent, scale, value, tag);
    }
} // namespace ArchiveControls
