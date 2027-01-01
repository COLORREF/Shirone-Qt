#include "VideoCard.h"
#include <QJsonObject>
#include <QPainter>
#include <QPainterPath>

namespace Markdown
{
    using namespace Metrics;
    namespace
    {
        constexpr qreal Ratio = 16. / 9.;
        constexpr int CaptionHeight = Gap * 2 + Small;

        QFont captionFont(const Style &style)
        {
            auto font = style.font;
            font.setPixelSize(qRound(CodeSize * style.rem));
            font.setWeight(QFont::Medium);
            return font;
        }

        QString durationText(int seconds)
        {
            if (seconds <= 0)
                return {};
            const auto clock = QStringLiteral("%1:%2")
                                   .arg(seconds / 60 % 60, 2, 10, QChar('0'))
                                   .arg(seconds % 60, 2, 10, QChar('0'));
            return seconds < 3600 ? clock : QString::number(seconds / 3600) + ':' + clock;
        }

        void drawDuration(QPainter &p, const Style &style, const QRect &stage, int radius, const QString &text)
        {
            auto font = captionFont(style);
            font.setPixelSize(qRound(CaptionSize * style.rem));
            p.setFont(font);
            const auto metrics = p.fontMetrics();
            QRect badge(0, 0, metrics.horizontalAdvance(text) + Medium, metrics.height() + Bar);
            badge.moveBottomRight(stage.bottomRight() - QPoint(Small, Small));
            // 很窄的嵌套卡片优先保留播放按钮。
            if (badge.left() < stage.left() + Small || badge.top() < stage.top() + Small ||
                (badge.top() <= stage.center().y() + radius && badge.left() <= stage.center().x() + radius))
                return;
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, 170));
            p.drawRoundedRect(badge, InlineRadius, InlineRadius);
            p.setPen(Qt::white);
            p.drawText(badge, Qt::AlignCenter, text);
        }

        class SourceButton final : public QAbstractButton
        {
        public:
            SourceButton(const Style &style, QWidget *parent) :
                QAbstractButton(parent),
                _style(style)
            {
                setCursor(Qt::PointingHandCursor);
                setAttribute(Qt::WA_Hover);
                setFocusPolicy(Qt::StrongFocus);
            }

        private:
            void paintEvent(QPaintEvent *) override
            {
                QPainter p(this);
                p.setPen(_style.primary);
                auto font = captionFont(_style);
                font.setUnderline(underMouse() || hasFocus());
                p.setFont(font);
                p.drawText(rect().adjusted(0, 0, -Bar, 0), Qt::AlignRight | Qt::AlignVCenter,
                           p.fontMetrics().elidedText(text(), Qt::ElideMiddle, width() - Bar));
            }
            const Style &_style;
        };
    } // namespace

    VideoCard::VideoCard(const QJsonObject &data, const Style &style, QWidget *parent) :
        VideoButton(data["provider"] == "artplayer" ? data["poster"].toString() : QString(), style, parent),
        _title(data["title"].toString()),
        _duration(durationText(data["duration_seconds"].toInt())),
        _source(new SourceButton(style, this))
    {
        setAccessibleName(tr("播放视频 %1").arg(_title));
        if (!_duration.isEmpty())
            setAccessibleDescription(tr("时长 %1").arg(_duration));
        setToolTip(_title);
        _source->setText(data["label"].toString());
        _source->setToolTip(data["href"].toString());
        _source->setAccessibleName(tr("打开视频来源 %1").arg(_source->text()));
        connect(_source, &QAbstractButton::clicked, this, &VideoCard::sourceRequested);
    }

    int VideoCard::heightForWidth(int width) const
    {
        return qRound(width / Ratio) + CaptionHeight;
    }

    QRect VideoCard::stageRect() const
    {
        return rect().adjusted(0, 0, 0, -CaptionHeight);
    }

    void VideoCard::resizeEvent(QResizeEvent *)
    {
        const int w = qMin(width() / 2, QFontMetrics(captionFont(_style)).horizontalAdvance(_source->text()) + Medium);
        _source->setGeometry(width() - w, height() - CaptionHeight, w, CaptionHeight);
    }

    void VideoCard::paintEvent(QPaintEvent *)
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto stage = stageRect().adjusted(1, 1, -1, -1);
        const bool focused = hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange);
        p.setPen(Qt::NoPen);
        p.setBrush(underMouse() ? _style.highest : _style.high);
        p.drawRoundedRect(stage, Gap, Gap);
        if (const auto &poster = preview(stage); !poster.isNull())
        {
            // 与播放器相同，保留竖屏和非宽屏视频的完整画面。
            QRect target({}, poster.size().scaled(stage.size(), Qt::KeepAspectRatio));
            target.moveCenter(stage.center());
            QPainterPath clip;
            clip.addRoundedRect(stage, Gap, Gap);
            p.save();
            p.setClipPath(clip);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(target, poster);
            if (underMouse())
                p.fillRect(target, QColor(0, 0, 0, isDown() ? 40 : 16));
            p.restore();
        }
        const int radius = qMin(stage.height() / 2, qRound(_style.rem * 1.5));
        if (!_duration.isEmpty())
            drawDuration(p, _style, stage, radius, _duration);
        if (focused)
        {
            p.setPen(QPen(_style.primary, 2));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(stage, Gap, Gap);
        }
        p.setPen(Qt::NoPen);
        p.setBrush(isDown() ? _style.secondary : _style.primary);
        p.drawEllipse(stage.center(), radius, radius);
        QRect icon(0, 0, radius, radius);
        icon.moveCenter(stage.center());
        _style.icon(p, Icon::Play, icon, _style.onPrimary);
        auto font = captionFont(_style);
        font.setWeight(QFont::DemiBold);
        p.setFont(font);
        p.setPen(_style.text);
        const QRect caption(Bar, height() - CaptionHeight, _source->x() - Medium, CaptionHeight);
        p.drawText(caption, Qt::AlignVCenter, p.fontMetrics().elidedText(_title, Qt::ElideRight, caption.width()));
    }
} // namespace Markdown
