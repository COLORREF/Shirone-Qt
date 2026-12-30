#include "SharePoster.h"
#include "EndStyle.h"
#include <QPainterPath>
#include <QRegularExpression>
#include <QTextLayout>
#include <qrcodegen.h>

namespace ArticleEnd
{
    namespace
    {
        // 与参考项目 share-poster.ts 对齐，海报像素与窗口缩放无关。
        constexpr int Width = 1080, Inset = 64, Content = Width - 2 * Inset;
        constexpr int CoverHeight = 480, PlainHeight = 240, TitleLine = 70, DescriptionLine = 42;
        constexpr int FooterHeight = 170, Bottom = 48, Avatar = 104, Code = 150;

        QFont posterFont(int size, QFont::Weight weight = QFont::Normal)
        {
            QFont f = UiFont::make(size, weight);
            f.setFamilies(QStringList{"Roboto", "Segoe UI"} + UiFont::families.regular);
            return f;
        }

        QStringList wrap(const QString &text, const QFont &font, int limit)
        {
            if (text.isEmpty())
                return {};
            QTextLayout layout(text, font);
            QTextOption option;
            option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
            layout.setTextOption(option);
            layout.beginLayout();
            QStringList lines;
            for (auto line = layout.createLine(); line.isValid(); line = layout.createLine())
            {
                line.setLineWidth(Content);
                if (lines.size() == limit - 1)
                {
                    lines.append(QFontMetrics(font).elidedText(text.mid(line.textStart()), Qt::ElideRight, Content));
                    break;
                }
                lines.append(text.mid(line.textStart(), line.textLength()).trimmed());
            }
            layout.endLayout();
            return lines;
        }

        void crop(QPainter &p, const QRectF &rect, const QImage &image)
        {
            QSizeF size = rect.size().scaled(image.size(), Qt::KeepAspectRatio);
            QRectF source(QPointF(), size);
            source.moveCenter(QPointF(image.width() / 2., image.height() / 2.));
            p.drawImage(rect, image, source);
        }

        bool drawCode(QPainter &p, int top, const QUrl &url)
        {
            uint8_t temp[qrcodegen_BUFFER_LEN_MAX], qr[qrcodegen_BUFFER_LEN_MAX];
            if (!qrcodegen_encodeText(url.toEncoded().constData(), temp, qr, qrcodegen_Ecc_MEDIUM,
                                      qrcodegen_VERSION_MIN, qrcodegen_VERSION_MAX, qrcodegen_Mask_AUTO, false))
                return false;
            const int n = qrcodegen_getSize(qr);
            // 整数像素绘制模块，避免抗锯齿污染边缘。保留四个模块的白色静区。
            const int pitch = Code / (n + 8);
            if (!pitch)
                return false;
            const int left = Width - Inset - Code, offset = (Code - pitch * n) / 2;
            rounded(p, {qreal(left), qreal(top), Code, Code}, 16, Qt::white);
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                    if (qrcodegen_getModule(qr, x, y))
                        p.fillRect(left + offset + x * pitch, top + offset + y * pitch, pitch, pitch, Qt::black);
            return true;
        }
    } // namespace

    QString posterFileName(QString title)
    {
        title.remove(QRegularExpression(R"([<>:"/\\|?*\x00-\x1f\x7f])"));
        title = title.simplified().replace(' ', '-');
        return (title.isEmpty() ? QStringLiteral("article-share") : title) + ".png";
    }

    QImage renderPoster(const Context &c, const QImage &cover, const QImage &avatar)
    {
        const bool photo = !cover.isNull();
        const auto titleFont = posterFont(56, QFont::Bold), descFont = posterFont(30);
        const auto title = wrap(c.post.title, titleFont, photo ? 3 : 4);
        const auto summary = c.post.description.simplified();
        const auto description = wrap(summary == c.post.title ? QString() : summary, descFont, photo ? 4 : 5);
        const int top = (photo ? CoverHeight : PlainHeight) + Inset;
        const int end = top + title.size() * TitleLine;
        const int divider = end + (description.isEmpty() ? 40 : 72 + description.size() * DescriptionLine);
        const int footer = divider + 32;
        QImage image(Width, footer + FooterHeight + Bottom, QImage::Format_RGB32);
        image.fill(color(Role::SurfaceContainerLowest));
        QPainter p(&image);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        auto label = [&](int x, int y, const QString &value, const QFont &font, Role role, int w = Content) {
            p.setFont(font);
            p.setPen(color(role));
            p.drawText(x, y + p.fontMetrics().ascent(), p.fontMetrics().elidedText(value, Qt::ElideRight, w));
        };
        const auto published = c.post.publishedAt.date().toString(Qt::ISODate);
        if (photo)
        {
            crop(p, {0, 0, Width, CoverHeight}, cover);
            const auto brandFont = posterFont(26, QFont::Bold);
            const int badge = qMin(520, QFontMetrics(brandFont).horizontalAdvance(c.site) + 40);
            rounded(p, QRect(Inset, 40, badge, 52), 26, color(Role::PrimaryContainer));
            label(Inset + 20, 49, c.site, brandFont, Role::OnPrimaryContainer, badge - 40);
            const auto dateFont = posterFont(25, QFont::DemiBold);
            rounded(p, QRect(Inset, CoverHeight - 88, QFontMetrics(dateFont).horizontalAdvance(published) + 40, 56), 16,
                    color(Role::SurfaceContainerLowest));
            label(Inset + 20, CoverHeight - 77, published, dateFont, Role::OnSurface);
        }
        else
        {
            p.fillRect(0, 0, Width, PlainHeight, color(Role::PrimaryContainer));
            rounded(p, {Inset, 60, 10, 120}, 5, color(Role::Primary));
            label(Inset + 36, 62, c.site, posterFont(46, QFont::Bold), Role::OnPrimaryContainer, Content - 36);
            label(Inset + 36, 128, published, posterFont(28), Role::OnPrimaryContainer);
        }
        for (int i = 0; i < title.size(); ++i)
            label(Inset, top + i * TitleLine, title[i], titleFont, Role::OnSurface);
        for (int i = 0; i < description.size(); ++i)
            label(Inset, end + 24 + i * DescriptionLine, description[i], descFont, Role::OnSurfaceVariant);
        p.fillRect(Inset, divider - 1, Content, 2, color(Role::OutlineVariant));
        const QRect face(Inset, footer + 26, Avatar, Avatar);
        p.save();
        QPainterPath circle;
        circle.addEllipse(face);
        p.setClipPath(circle);
        if (!avatar.isNull())
            crop(p, face, avatar);
        else
        {
            p.fillRect(face, color(Role::PrimaryContainer));
            p.setPen(color(Role::OnPrimaryContainer));
            p.setFont(posterFont(42, QFont::Bold));
            p.drawText(face, Qt::AlignCenter, c.author.left(1).toUpper());
        }
        p.restore();
        constexpr int x = Inset + Avatar + 24, w = Width - Inset - Code - 36 - x;
        label(x, footer + 12, QObject::tr("作者"), posterFont(21), Role::OnSurfaceVariant);
        label(x, footer + 40, c.author, posterFont(32, QFont::Bold), Role::OnSurface, w);
        label(x, footer + 94, QObject::tr("扫码阅读全文"), posterFont(21), Role::OnSurfaceVariant);
        label(x, footer + 122, c.site, posterFont(30, QFont::Bold), Role::OnSurface, w);
        if (!drawCode(p, footer + 10, c.url))
            return {};
        p.end();
        return image;
    }
} // namespace ArticleEnd
