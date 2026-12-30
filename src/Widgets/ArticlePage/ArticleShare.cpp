#include "ArticleEnd.h"
#include "EndStyle.h"
#include "PlatformShare.h"
#include "SharePoster.h"
#include "Core/AppResources/AppResources.h"
#include "Widgets/Overlay.h"
#include <QBuffer>
#include <QMouseEvent>
#include <QPainterPath>
#include <QPointer>
#include <QTimer>

namespace ArticleEnd
{
    namespace
    {
        constexpr int Padding = 16, Gap = 12, ActionHeight = 40;

        class PosterDialog final : public QWidget
        {
        public:
            PosterDialog(QWidget *trigger, const Context &context) :
                QWidget(trigger->window()),
                _trigger(trigger),
                _context(context),
                _close(new Action(this, Icon::Close, {}, Action::Plain)),
                _download(new Action(this, Icon::Download, tr("下载分享图"), Action::Filled)),
                copy(new Action(this, Icon::Link, tr("复制链接")))
            {
                setAttribute(Qt::WA_DeleteOnClose);
                setAccessibleName(tr("分享海报"));
                _close->setAccessibleName(tr("关闭"));
                connect(_close, &Action::clicked, this, &QWidget::close);
                connect(_download, &Action::clicked, this, [this] {
                    if (_poster.isNull())
                        return generate();
                    QByteArray png;
                    QBuffer output(&png);
                    output.open(QIODevice::WriteOnly);
                    if (_poster.save(&output, "PNG"))
                        savePoster(this, png, posterFileName(_context.post.title));
                });
                connect(trigger, &QObject::destroyed, this, &QWidget::close);
                connect(&Palette::instance(), &Palette::appColorChange, this, [this] {
                    if (!_loading)
                        generate();
                });
                qApp->installEventFilter(this);
                setGeometry(parentWidget()->rect());
                show();
                raise();
                setFocusPolicy(Qt::StrongFocus);
                setFocus();
                loadImages();
            }

        private:
            void loadImages()
            {
                auto &resources = AppResources::instance();
                const auto resolve = [&](const QString &path) {
                    return path.isEmpty() ? QUrl() : resources.resourceUrl(QUrl(path));
                };
                const auto cover = resolve(_context.options.includeCover ? _context.post.coverUrl : QString());
                const auto avatar = resolve(_context.avatar);
                QSet<QUrl> urls{cover, avatar};
                urls.remove(QUrl());
                _pending = urls.size();
                if (!_pending)
                    return generate();
                _download->setEnabled(false);
                connect(&resources, &AppResources::imageReady, this,
                        [this, cover, avatar](QObject *receiver, const QUrl &url, const QImage &image) {
                            if (receiver != this)
                                return;
                            if (url == cover)
                                _cover = image;
                            if (url == avatar)
                                _avatar = image;
                            if (!--_pending)
                                generate();
                        });
                for (const auto &url: std::as_const(urls))
                    resources.requestImage(url, this, false, 8000);
            }

            void generate()
            {
                _loading = false;
                _poster = renderPoster(_context, _cover, _avatar);
                _download->setEnabled(true);
                if (_poster.isNull())
                    _download->setLabel(Icon::Refresh, tr("重试"));
                arrange();
                update();
            }

            void arrange()
            {
                const Style s{ResponsiveLayout::forWidth(width()).rootFontSize()};
                const int w = qMin(s.px(36), width() - 2 * s.rem);
                const int padding = s.px(1.5), inner = w - 2 * padding;
                const bool stacked = width() < 640 && height() > 440;
                const int buttonHeight = height() > 440 ? s.px(3.5) : ActionHeight;
                const int top = padding + s.px(2.25) + s.rem;
                const int bottom = 2 * padding + buttonHeight + (stacked ? buttonHeight + Gap : 0);
                const int available = qMax(1, height() - 2 * s.rem - top - bottom - 18);
                const auto size = _poster.isNull() ? QSize(inner - 18, qMin(available, s.px(9)))
                                                   : _poster.size().scaled(inner - 18, available, Qt::KeepAspectRatio);
                const int h = top + size.height() + 18 + bottom;
                _panel = {(width() - w) / 2, (height() - h) / 2, w, h};
                const int x = _panel.x() + padding, y = _panel.y() + top;
                _frame = {x, y, inner, size.height() + 18};
                _preview = {x + (inner - size.width()) / 2, y + 9, size.width(), size.height()};
                _close->place(s, {x + inner - ActionHeight, _panel.y() + padding - 2, ActionHeight, ActionHeight});
                const int buttonWidth = stacked ? inner : (inner - Gap) / 2;
                const int by = _frame.bottom() + 1 + padding;
                copy->place(s, {x, by, buttonWidth, buttonHeight});
                _download->place(
                    s, {x + inner - buttonWidth, by + (stacked ? buttonHeight + Gap : 0), buttonWidth, buttonHeight});
            }

            bool eventFilter(QObject *watched, QEvent *event) override
            {
                if (watched == parentWidget() && event->type() == QEvent::Resize)
                    setGeometry(parentWidget()->rect());
                if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape)
                {
                    close();
                    return true;
                }
                return Overlay::filter(this, true, watched, event);
            }

            void closeEvent(QCloseEvent *) override
            {
                qApp->removeEventFilter(this);
                if (_trigger)
                    _trigger->setFocus();
            }
            void mousePressEvent(QMouseEvent *event) override
            {
                if (!_panel.contains(event->pos()))
                    close();
            }
            void resizeEvent(QResizeEvent *) override
            {
                arrange();
            }
            void paintEvent(QPaintEvent *) override
            {
                const Style s{ResponsiveLayout::forWidth(width()).rootFontSize()};
                QPainter p(this);
                p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
                auto scrim = color(Role::Scrim);
                scrim.setAlphaF(.32);
                p.fillRect(rect(), scrim);
                rounded(p, _panel, 28, color(Role::CardBg));
                s.text(p, {_frame.x(), _close->y(), _frame.width() - ActionHeight, ActionHeight}, tr("分享海报"),
                       Role::OnSurface, 1.5);
                rounded(p, _frame, 12, color(Role::OutlineVariant));
                rounded(p, _frame.adjusted(1, 1, -1, -1), 11, color(Role::SurfaceContainerLow));
                if (_poster.isNull())
                    s.text(p, _preview, _loading ? tr("正在生成分享图…") : tr("分享图生成失败，请重试"),
                           _loading ? Role::OnSurfaceVariant : Role::Error, .875, false, Qt::AlignCenter);
                else
                {
                    QPainterPath clip;
                    clip.addRoundedRect(_preview, 8, 8);
                    p.setClipPath(clip);
                    p.drawImage(_preview, _poster);
                }
            }

            QPointer<QWidget> _trigger;
            Context _context;
            Action *_close, *_download;
            QRect _panel, _frame, _preview;
            QImage _poster, _cover, _avatar;
            int _pending = 0;
            bool _loading = true;

        public:
            Action *copy;
        };

        class ShareBar final : public Section
        {
        public:
            ShareBar(QWidget *parent, const Context &context) :
                Section(parent),
                _context(context),
                _copy(new Action(this, Icon::Link, tr("复制链接"))),
                _poster(new Action(this, Icon::ShareImage, tr("分享海报"), Action::Filled))
            {
                if (canShare())
                {
                    _native = new Action(this, Icon::Share, {});
                    _native->setAccessibleName(tr("分享页面链接"));
                    _native->setToolTip(tr("分享页面链接"));
                    connect(_native, &Action::clicked, this, [this] {
                        share(this, _context.post.title, _context.url, [this] {
                            _message = tr("分享失败，请尝试复制链接");
                            _reset.start();
                            update();
                        });
                    });
                }
                _reset.setSingleShot(true);
                _reset.setInterval(2000);
                connect(&_reset, &QTimer::timeout, this, [this] {
                    _message.clear();
                    setCopied(false);
                });
                connect(_copy, &Action::clicked, this, &ShareBar::copyLink);
                connect(_poster, &Action::clicked, this, [this] {
                    _dialog = new PosterDialog(_poster, _context);
                    connect(_dialog->copy, &Action::clicked, this, &ShareBar::copyLink);
                    setCopied(_copied);
                });
            }

        private:
            void setCopied(bool copied)
            {
                _copied = copied;
                const auto label = copied ? tr("已复制到剪贴板") : tr("复制链接");
                const auto icon = copied ? Icon::Check : Icon::Link;
                _copy->setLabel(icon, label);
                if (_dialog)
                    _dialog->copy->setLabel(icon, label);
                applyLayout(_metrics);
            }

            void copyLink()
            {
                copyUrl(this, _context.url, [this](bool ok) {
                    setCopied(ok);
                    if (!ok)
                    {
                        _copy->setLabel(Icon::Link, tr("复制失败"));
                        if (_dialog)
                            _dialog->copy->setLabel(Icon::Link, tr("复制失败"));
                    }
                    _reset.start();
                });
            }

            int arrange() override
            {
                const Style s{_metrics.rootFontSize()};
                const int icon = s.px(2.5);
                int right = width() - Padding;
                int y = Padding;
                const bool stack = width() <= s.px(32);
                if (_native)
                {
                    _native->place(s, {right - icon, y, icon, icon});
                    if (!stack)
                        right -= icon + Gap;
                }
                if (stack)
                    y += (_native ? icon : 32) + Gap;
                const int w = right - Padding - 8;
                const int posterWidth = stack ? w / 2 : _poster->preferredWidth(s);
                const int copyWidth = stack ? w - posterWidth : _copy->preferredWidth(s);
                _poster->place(s, {right - posterWidth, y, posterWidth, ActionHeight});
                _copy->place(s, {right - posterWidth - 8 - copyWidth, y, copyWidth, ActionHeight});
                return y + ActionHeight + Padding;
            }

            void paintEvent(QPaintEvent *) override
            {
                QPainter p(this);
                p.setRenderHint(QPainter::Antialiasing);
                const Style s{_metrics.rootFontSize()};
                rounded(p, rect(), 16, color(Role::SurfaceContainerLow));
                const bool stack = _copy->y() > Padding;
                const int y = Padding + ((stack ? (_native ? _native->height() : 32) : ActionHeight) - 32) / 2;
                rounded(p, QRect(Padding, y, 32, 32), 12, color(Role::PrimaryContainer));
                const int icon = s.px(1.25), offset = (32 - icon) / 2;
                SvgIcon::paint(p, Icon::ShareOutline, QRect(Padding + offset, y + offset, icon, icon),
                               color(Role::OnPrimaryContainer));
                const int end = stack ? (_native ? _native->x() : width() - Padding) : _copy->x();
                s.text(p, {Padding + 40, y, end - Padding - 44, 32}, _message.isEmpty() ? tr("分享文章") : _message,
                       _message.isEmpty() ? Role::OnSurface : Role::Error, _message.isEmpty() ? 1 : .875);
            }

            Context _context;
            Action *_copy, *_poster, *_native = nullptr;
            QPointer<PosterDialog> _dialog;
            bool _copied = false;
            QString _message;
            QTimer _reset;
        };
    } // namespace
    Section *sharing(QWidget *parent, const Context &context)
    {
        return new ShareBar(parent, context);
    }
} // namespace ArticleEnd
