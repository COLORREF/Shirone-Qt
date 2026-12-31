#include "RepositoryCard.h"
#include <QPainter>
#include <QPainterPath>
#include <QTimer>

namespace Markdown
{
    using namespace Metrics;

    namespace
    {
        QString countText(qint64 count)
        {
            if (count < 1000)
                return QString::number(count);
            const bool million = count >= 1000000;
            const auto value = qRound(count / (million ? 100000. : 100.));
            return QString::number(value / 10., 'f', value % 10 ? 1 : 0) + (million ? "M" : "k");
        }
    } // namespace

    RepositoryCard::RepositoryCard(const QString &repo, const Style &style, QWidget *parent) :
        QAbstractButton(parent),
        _style(style),
        _repo(repo),
        _viewport(this, [this](const QRect &area) {
            if (area.isEmpty())
            {
                _viewport.stop();
                _avatar = {};
            }
        })
    {
        setAccessibleName(repo);
        setToolTip("https://github.com/" + repo);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_Hover);
    }

    void RepositoryCard::setDetails(const QJsonObject &details)
    {
        _description = details["description"].toString().simplified();
        const auto avatar = details["owner"].toObject()["avatar_url"].toString();
        if (_avatarUrl != avatar)
        {
            _viewport.stop();
            _avatar = {};
            _avatarUrl = avatar;
        }
        setAccessibleDescription(_description);
        _stats.clear();
        if (details.contains("stargazers_count"))
            _stats.append({Icon::Star, countText(details["stargazers_count"].toInteger())});
        if (details.contains("forks_count"))
            _stats.append({Icon::Fork, countText(details["forks_count"].toInteger())});
        const auto license = details["license"].toObject()["spdx_id"].toString();
        if (!license.isEmpty() && license != "NOASSERTION")
            _stats.append({Icon::License, license});
        if (const auto language = details["language"].toString(); !language.isEmpty())
            _stats.append({Icon::Count, language});
        update();
    }

    void RepositoryCard::setAvatar(const QString &url, const QImage &image)
    {
        if (_viewport.active() && _avatarUrl == url)
        {
            _avatar = image;
            update();
        }
    }

    int RepositoryCard::heightForWidth(int width) const
    {
        return layoutCard(width, nullptr);
    }

    void RepositoryCard::paintEvent(QPaintEvent *)
    {
        if (!_requested && !_viewport.visibleRect().isEmpty())
        {
            _requested = true;
            QTimer::singleShot(0, this, [this] { emit requested(_repo); });
        }
        if (!_viewport.active() && _avatarUrl.startsWith("https://") && !_viewport.visibleRect().isEmpty())
        {
            auto *request = _viewport.watch();
            QTimer::singleShot(0, request, [this, request] { emit imageRequested(_avatarUrl, request); });
        }
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        const bool focused = hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange);
        p.setPen(focused ? QPen(_style.primary, 2) : QPen(Qt::NoPen));
        p.setBrush(isDown() ? _style.highest : underMouse() ? _style.high : _style.low);
        p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), Gap, Gap);
        layoutCard(width(), &p);
    }

    // 测量和绘制共享换行逻辑。仓库接口不可用时仍保留可访问的标题栏。
    int RepositoryCard::layoutCard(int width, QPainter *p) const
    {
        const int left = _style.narrow ? Gap : Large;
        const int available = qMax(1, width - 2 * left);
        const int side = qRound(1.5 * _style.rem);
        int y = Gap;
        const auto ink = underMouse() ? _style.text : _style.muted;
        if (p)
        {
            int x = left;
            if (!_avatar.isNull())
            {
                const QRect frame(x, y, side, side);
                QPainterPath clip;
                clip.addEllipse(frame);
                p->save();
                p->setClipPath(clip);
                p->drawImage(frame, _avatar);
                p->restore();
                x += side + Small;
            }
            const auto owner = _repo.section('/', 0, 0);
            const auto name = _repo.section('/', 1);
            const int space = qMax(1, width - left - x - side - Small);
            QFont title = _style.font;
            p->setFont(title);
            p->setPen(_style.text);
            auto fm = p->fontMetrics();
            const auto separator = QStringLiteral("  /  ");
            const int limit = qMax(1, space - fm.horizontalAdvance(separator));
            const auto prefix = fm.elidedText(owner, Qt::ElideRight, limit / 2) + separator;
            p->drawText(QRect(x, y, space, side), Qt::AlignVCenter, prefix);
            const int offset = fm.horizontalAdvance(prefix);
            title.setWeight(QFont::Bold);
            p->setFont(title);
            p->drawText(QRect(x + offset, y, space - offset, side), Qt::AlignVCenter,
                        p->fontMetrics().elidedText(name, Qt::ElideRight, space - offset));
            _style.icon(*p, Icon::GitHub, QRect(width - left - side, y, side, side), _style.text);
        }
        y += side;
        if (!_description.isEmpty())
        {
            y += Small;
            constexpr int flags = Qt::TextWordWrap | Qt::TextWrapAnywhere;
            const auto bounds =
                QFontMetrics(_style.font).boundingRect(QRect(left, y, available, 0), flags, _description);
            if (p)
            {
                p->setPen(ink);
                p->setFont(_style.font);
                p->drawText(QRect(left, y, available, bounds.height()), flags, _description);
            }
            y += bounds.height();
        }
        if (_stats.isEmpty())
            return y + Gap;
        y += Medium;
        auto font = _style.font;
        font.setPixelSize(qRound(_style.rem * CodeSize));
        font.setWeight(QFont::Medium);
        const QFontMetrics fm(font);
        int x = left;
        for (const auto &[icon, text]: _stats)
        {
            const int offset = icon == Icon::Count ? 0 : fm.height() + Bar;
            const int size = fm.horizontalAdvance(text) + offset;
            if (x > left && x + size > width - left)
            {
                x = left;
                y += fm.height() + Small;
            }
            if (p)
            {
                p->setFont(font);
                p->setPen(ink);
                if (offset)
                    _style.icon(*p, icon, QRect(x, y, fm.height(), fm.height()), ink);
                p->drawText(x + offset, y + fm.ascent(), fm.elidedText(text, Qt::ElideRight, available - offset));
            }
            x += size + (_style.narrow ? Gap : Large);
        }
        return y + fm.height() + Gap;
    }
} // namespace Markdown
