#include "ArchiveControls.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/RoundedRect.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include "Widgets/UiMotion.h"
#include <QPainter>
#include <QTextLayout>

namespace ArchiveControls
{
    namespace M = UiMetrics::Archive;
    using Icon = SvgIcon::Kind;

    // 排版与绘制共用行断点。仅宽度改变时重新测量，折叠和悬停复用结果。
    class WrappedTitle
    {
    public:
        WrappedTitle(const QString &text, const QFont &font, int lineHeight) :
            _text(text),
            _font(font),
            _lineHeight(lineHeight)
        {}
        int height(int width) const
        {
            if (width != _width)
            {
                _width = width;
                _lines.clear();
                QTextLayout layout(_text, _font);
                QTextOption option;
                option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
                layout.setTextOption(option);
                layout.beginLayout();
                while (true)
                {
                    auto line = layout.createLine();
                    if (!line.isValid())
                        break;
                    line.setLineWidth(qMax(1, width));
                    _lines.append(_text.mid(line.textStart(), line.textLength()).trimmed());
                }
                layout.endLayout();
            }
            return int(_lines.size()) * _lineHeight;
        }
        void draw(QPainter &p, QRect area, QColor color) const
        {
            int top = area.y() + (area.height() - height(area.width())) / 2;
            p.setFont(_font);
            p.setPen(color);
            for (const auto &line: _lines)
            {
                p.drawText(QRect(area.x(), top, area.width(), _lineHeight), Qt::AlignVCenter, line);
                top += _lineHeight;
            }
        }

    private:
        QString _text;
        QFont _font;
        int _lineHeight;
        mutable int _width = -1;
        mutable QStringList _lines;
    };

    class Header final : public PanelButton
    {
    public:
        Header(QWidget *parent, Scale scale, const QString &title, int count, bool open) :
            PanelButton(parent, scale, title),
            _title(title, UiFont::make(s.px(M::Heading), QFont::DemiBold), s.px(M::HeadingHeight)),
            _count(QStringLiteral("%1 篇文章").arg(count)),
            _countWidth(qCeil(QFontMetricsF(UiFont::make(s.px(M::Label)), this).horizontalAdvance(_count))),
            _angle(open ? M::ChevronOpenAngle : 0)
        {
            setCheckable(true);
            setChecked(open);
            setAccessibleName(title + " " + _count);
            connect(&_rotation, &UiMotion::valueChanged, this, [this](const QVariant &v) {
                _angle = v.toReal();
                update();
            });
            connect(this, &QAbstractButton::toggled, this,
                    [this](bool expanded) { _rotation.play(_angle, expanded ? M::ChevronOpenAngle : 0.); });
        }

        int heightForWidth(int width) const override
        {
            return 2 * s.px(M::RowPadding) + qMax(s.px(M::ChevronBox), _title.height(titleWidth(width)));
        }
        QPainterPath shape() const override
        {
            const int top = s.px(M::Radius), bottom = isChecked() ? 0 : top;
            return UiShape::corners(rect(), top, top, bottom, bottom);
        }
        void draw(QPainter &p) override
        {
            const int side = s.px(M::ChevronBox), pad = s.px(M::GroupInset);
            const QRect box(width() - pad - side, (height() - side) / 2, side, side);
            _title.draw(p, {pad, 0, titleWidth(width()), height()},
                        colors[isChecked() ? ColorRole::Primary : ColorRole::OnSurface]);
            label(p, {box.x() - s.px(M::RowGap) - _countWidth, 0, _countWidth, height()}, _count,
                  ColorRole::OnSurfaceVariant, M::Label);
            if (isChecked())
            {
                p.setBrush(colors[ColorRole::SecondaryContainer]);
                p.drawEllipse(box);
            }
            p.translate(QRectF(box).center());
            p.rotate(_angle);
            const int icon = s.px(M::ChevronSize);
            SvgIcon::paint(p, Icon::ArchiveChevron, QRectF(-icon / 2., -icon / 2., icon, icon),
                           colors[isChecked() ? ColorRole::OnSecondaryContainer : ColorRole::OnSurface]);
        }

    private:
        int titleWidth(int w) const
        {
            return w - 2 * s.px(M::GroupInset) - 2 * s.px(M::RowGap) - _countWidth - s.px(M::ChevronBox);
        }
        WrappedTitle _title;
        QString _count;
        int _countWidth;
        qreal _angle;
        UiMotion _rotation{this, UiMetrics::Motion::ShortMs, UiMetrics::Motion::Decelerate};
    };

    QAbstractButton *header(QWidget *parent, Scale scale, const QString &title, int count, bool open)
    {
        return new Header(parent, scale, title, count, open);
    }

    class Post final : public PanelButton
    {
    public:
        Post(QWidget *parent, Scale scale, const Home::PostSummary &data, Grouping by, const QString &group) :
            PanelButton(parent, scale, data.title),
            _title(data.title, UiFont::make(s.px(M::Title), QFont::Medium), s.px(M::TitleHeight)),
            _date(data.publishedAt.date().toString(by == Grouping::Year ? "MM-dd" : "yyyy-MM-dd")),
            _category(by == Grouping::Category ? QString() : data.category.name)
        {
            QStringList tags;
            for (const auto &tag: data.tags)
                if (by != Grouping::Tag || tag.name != group)
                    tags.append("#" + tag.name);
            _tags = tags.join(' ');
            const QFontMetricsF metrics(UiFont::make(s.px(M::Label)), this);
            _dateWidth = qCeil(metrics.horizontalAdvance(_date));
            _categoryWidth = qCeil(metrics.horizontalAdvance(_category));
            setAccessibleName(_date + " " + text() + " " + _category + " " + _tags);
        }

        int heightForWidth(int width) const override
        {
            const int titleHeight = _title.height(width - titleLeft() - s.px(M::Inset));
            const int h = titleHeight + metaHeight() + (s.stacked ? s.px(M::MetaHeight) + s.px(M::TextGap) : 0);
            return qMax(s.px(M::RowMinimum), h + 2 * s.px(M::RowPadding));
        }

        void draw(QPainter &p) override
        {
            const int x = titleLeft(), pad = s.px(M::Inset), room = width() - x - pad;
            const int h = s.px(M::MetaHeight), top = s.px(M::RowPadding);
            label(p, {pad, s.stacked ? top : (height() - h) / 2, _dateWidth, h}, _date, ColorRole::OnSurfaceVariant,
                  M::Label);
            const int y = top + (s.stacked ? h + s.px(M::TextGap) : 0);
            const int titleHeight = _title.height(room);
            _title.draw(p, {x, y, room, titleHeight}, colors[active() ? ColorRole::Primary : ColorRole::OnSurface]);
            const int metaY = y + titleHeight + s.px(M::TextGap);
            const int cat = qMin(room, _categoryWidth);
            if (cat > 0)
                label(p, {x, metaY, cat, h}, _category, ColorRole::OnSurfaceVariant, M::Label);
            const int skip = cat ? cat + pad : 0;
            if (!_tags.isEmpty() && room > skip)
                label(p, {x + skip, metaY, room - skip, h}, _tags, ColorRole::OnSurfaceVariant, M::Label);
        }

    private:
        int titleLeft() const
        {
            return s.px(M::Inset) + (s.stacked ? 0 : _dateWidth + s.px(M::RowGap));
        }
        int metaHeight() const
        {
            return _tags.isEmpty() && _category.isEmpty() ? 0 : s.px(M::MetaHeight) + s.px(M::TextGap);
        }
        WrappedTitle _title;
        QString _date, _category, _tags;
        int _dateWidth, _categoryWidth;
    };

    QAbstractButton *post(QWidget *parent, Scale scale, const Home::PostSummary &data, Grouping by,
                          const QString &group)
    {
        return new Post(parent, scale, data, by, group);
    }

    class IndexEntry final : public PanelButton
    {
    public:
        IndexEntry(QWidget *parent, Scale scale, const Home::TaxonomyItem &item, Icon icon) :
            PanelButton(parent, scale, item.name, M::IndexHeight),
            _count(QString::number(item.count)),
            _icon(icon)
        {
            setAccessibleName(item.name + " " + _count);
        }
        QPainterPath shape() const override
        {
            QPainterPath path;
            path.addRoundedRect(rect(), s.px(M::RowGap), s.px(M::RowGap));
            return path;
        }
        void draw(QPainter &p) override
        {
            p.fillPath(shape(), colors[ColorRole::SurfaceContainerLow]);
            const int pad = s.px(M::GroupInset), gap = s.px(M::RowGap);
            const int side = s.px(M::IndexBadge), icon = s.px(M::IndexIcon);
            const QRect badge(pad, (height() - side) / 2, side, side);
            p.setBrush(colors[ColorRole::BtnRegularBg]);
            p.drawRoundedRect(badge, s.px(M::ItemRadius), s.px(M::ItemRadius));
            SvgIcon::paint(p, _icon, QRect(pad + (side - icon) / 2, (height() - icon) / 2, icon, icon),
                           colors[ColorRole::BtnContent]);
            const int left = pad + side + gap;
            const int countWidth =
                qCeil(QFontMetricsF(UiFont::make(s.px(M::Body), QFont::DemiBold)).horizontalAdvance(_count));
            const int end = width() - pad - countWidth;
            const int w =
                qMin(end - left - 3 * gap,
                     qCeil(QFontMetricsF(UiFont::make(s.px(M::Title), QFont::Medium)).horizontalAdvance(text())));
            label(p, {left, 0, w, height()}, text(), ColorRole::OnSurface, M::Title, QFont::Medium);
            label(p, {end, 0, countWidth, height()}, _count, ColorRole::OnSurfaceVariant, M::Body, QFont::DemiBold);
            p.setPen(QPen(colors[ColorRole::OutlineVariant], M::RuleWidth, Qt::DotLine));
            const int y = height() / 2 + s.px(M::Inset);
            p.drawLine(left + w + gap, y, end - gap, y);
        }

    private:
        QString _count;
        Icon _icon;
    };

    QAbstractButton *indexEntry(QWidget *parent, Scale scale, const Home::TaxonomyItem &item, Icon icon)
    {
        return new IndexEntry(parent, scale, item, icon);
    }

    class Crumb final : public PanelButton
    {
    public:
        Crumb(QWidget *parent, Scale scale, const QString &title) :
            PanelButton(parent, scale, title, M::CrumbHeight)
        {
            setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
            setFont(UiFont::make(s.px(M::Title)));
            setFixedWidth(qCeil(QFontMetricsF(font(), this).horizontalAdvance(text())) + 2 * s.px(M::Inset));
        }
        void draw(QPainter &p) override
        {
            auto f = font();
            f.setUnderline(active());
            p.setFont(f);
            p.setPen(colors[active() ? ColorRole::Primary : ColorRole::OnSurfaceVariant]);
            p.drawText(rect(), Qt::AlignCenter, text());
        }
    };

    QAbstractButton *breadcrumb(QWidget *parent, Scale scale, const QString &title)
    {
        return new Crumb(parent, scale, title);
    }
} // namespace ArchiveControls
