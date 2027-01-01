#include "SkillCard.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/CardControls/CardText.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QProgressBar>
#include <QTextBoundaryFinder>

namespace
{
    constexpr int Padding = 17, Gap = 12;

    // 保留原生进度控件的无障碍数值，视觉上用四段离散刻度表达等级。
    class SkillMeter final : public QProgressBar
    {
    public:
        SkillMeter(const QString &level, int rem, const GridReveal &reveal, QWidget *parent) :
            QProgressBar(parent),
            _rem(rem),
            _reveal(reveal)
        {
            static const QStringList levels{"beginner", "intermediate", "advanced", "expert"};
            const QStringList labels{tr("入门"), tr("熟悉"), tr("熟练"), tr("精通")};
            const int index = qMax(0, int(levels.indexOf(level)));
            setRange(1, 4);
            setValue(index + 1);
            setFormat(labels[index]);
            setFont(UiFont::make(qRound(.75 * rem), QFont::Medium));
            setAccessibleName(tr("熟练度"));
            setAccessibleDescription(format());
        }

    private:
        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            _reveal.apply(p, _rem);
            p.setRenderHint(QPainter::Antialiasing);
            const auto &colors = Palette::instance();
            p.setPen(colors[ColorRole::OnSurfaceVariant]);
            p.drawText(rect(), Qt::AlignRight | Qt::AlignVCenter, format());
            const qreal h = .375 * _rem;
            const qreal meter = qMax(width() * .3, width() - 5.5 * _rem - Gap);
            const qreal w = (meter - 3 * 4) / 4.;
            p.setPen(Qt::NoPen);
            for (int i = 0; i < 4; ++i)
            {
                p.setBrush(colors[i < value() ? ColorRole::Primary : ColorRole::SurfaceContainerHighest]);
                p.drawRoundedRect(QRectF(i * (w + 4), (height() - h) / 2, w, h), h / 2, h / 2);
            }
        }
        const int _rem;
        const GridReveal &_reveal;
    };
} // namespace

SkillCard::SkillCard(const Home::Skill &item, int rem, QWidget *parent) :
    QWidget(parent),
    _item(item),
    _rem(rem),
    _meter(new SkillMeter(item.level, rem, _reveal, this))
{
    setObjectName("skillCard");
    setAccessibleName(item.name);
    setAccessibleDescription(item.description);
    setFont(UiFont::make(qRound(1.375 * rem), QFont::DemiBold));
    connect(&Palette::instance(), &Palette::appColorChange, this, qOverload<>(&QWidget::update));
}

int SkillCard::heightForWidth(int width) const
{
    return layoutContent(width, nullptr);
}

int SkillCard::layoutContent(int width, QPainter *p) const
{
    const int w = qMax(1, width - Padding * 2), side = qRound(2.75 * _rem);
    const int titleWidth = qMax(1, w - side - Gap);
    const CardText title(_item.name, titleWidth, font(), qRound(1.75 * _rem));
    const CardText description(_item.description, w, UiFont::make(qRound(.875 * _rem)), qRound(1.3125 * _rem));
    const int head = qMax(side, title.height());
    if (p)
    {
        const auto &colors = Palette::instance();
        const auto ink = colors[ColorRole::OnSecondaryContainer];
        const QRect icon(Padding, Padding + (head - side) / 2, side, side);
        p->setPen(Qt::NoPen);
        p->setBrush(colors[ColorRole::SecondaryContainer]);
        p->drawRoundedRect(icon, 12, 12);
        if (_item.icon == SvgIcon::Kind::Count)
        {
            QTextBoundaryFinder initial(QTextBoundaryFinder::Grapheme, _item.name);
            p->setFont(UiFont::make(_rem, QFont::Medium));
            p->setPen(ink);
            p->drawText(icon, Qt::AlignCenter, _item.name.left(initial.toNextBoundary()).toUpper());
        }
        else
        {
            const int inset = (side - 3 * _rem / 2) / 2;
            SvgIcon::paint(*p, _item.icon, icon.adjusted(inset, inset, -inset, -inset), ink);
        }
        title.draw(*p, QRect(Padding + side + Gap, Padding + (head - title.height()) / 2, titleWidth, 0),
                   colors[ColorRole::OnSurface]);
        description.draw(*p, QRect(Padding, Padding + head + Gap, w, 0), colors[ColorRole::OnSurfaceVariant]);
    }
    return 2 * Padding + head + Gap + (_item.description.isEmpty() ? 0 : description.height() + Gap) + _rem;
}

void SkillCard::resizeEvent(QResizeEvent *)
{
    _meter->setGeometry(Padding, height() - Padding - _rem, width() - 2 * Padding, _rem);
}

void SkillCard::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    _reveal.apply(p, _rem);
    p.setRenderHint(QPainter::Antialiasing);
    const auto &colors = Palette::instance();
    p.setPen(colors[ColorRole::OutlineVariant]);
    p.setBrush(colors[ColorRole::CardBg]);
    p.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 16, 16);
    layoutContent(width(), &p);
}
