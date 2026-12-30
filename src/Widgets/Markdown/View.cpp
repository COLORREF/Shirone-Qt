#include "Layout.h"
#include "MediaControls.h"
#include "Lightbox.h"
#include "NotePopup.h"
#include "CodeBlock.h"
#include "TreeBlock.h"
#include "Gallery.h"
#include "Diagram.h"
#include "Table.h"
#include "RepositoryCard.h"
#include "VideoLinkCard.h"
#include <algorithm>
#include <QApplication>
#include <QClipboard>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>

namespace Markdown
{
    View::View(QWidget *parent) :
        QWidget(parent),
        _layout(std::make_unique<Layout>(this))
    {
        setMouseTracking(true);
        setFocusPolicy(Qt::ClickFocus);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    }

    View::~View()
    {
        if (_layout->note)
            _layout->note->close();
    }

    void View::setPlatformVideoEmbedding(bool enabled)
    {
        _layout->embedPlatformVideos = enabled;
    }

    void View::setBlocks(const QJsonArray &blocks)
    {
        // 恢复焦点时注解入口仍需存在。
        if (_layout->note)
            _layout->note->close();
        if (_layout->lightbox)
            _layout->lightbox->close();
        emit playbackStopped();
        _layout->speakers.clear();
        _layout->articleImages.clear();
        qDeleteAll(findChildren<QWidget *>(Qt::FindDirectChildrenOnly));
        auto &d = *_layout;
        d.visible.clear();
        d.tabValues.clear();
        d.start = d.cursor = 0;
        d.roots = d.parse(blocks);
        d.reflow();
    }

    void View::setStyle(const Style &style)
    {
        auto &d = *_layout;
        d.style = style;
        if (d.lightbox)
            d.lightbox->setStyle(style);
        if (d.note)
            d.note->setStyle(style);
        for (auto *tree: findChildren<TreeBlock *>(Qt::FindDirectChildrenOnly))
            tree->setStyle(style);
        for (auto *code: findChildren<CodeBlock *>(Qt::FindDirectChildrenOnly))
            code->setStyle(style);
        d.reflow();
    }

    void View::setDiagram(const QString &url, const QByteArray &svg)
    {
        if (_layout->note)
            _layout->note->content()->setDiagram(url, svg);
        for (auto *diagram: findChildren<Diagram *>())
            diagram->setDiagram(url, svg);
    }

    void View::setAudioState(const QString &url, AudioState state)
    {
        for (auto *speaker: _layout->speakers.values(url))
        {
            if (state == AudioState::Playing)
                speaker->setAction(Icon::Pause, tr("暂停语音"));
            else if (state == AudioState::Error)
                speaker->setAction(Icon::Restart, tr("重试播放"));
            else
                speaker->setAction(Icon::Volume, tr("播放语音"));
        }
    }

    void View::setRepository(const QString &repo, const QJsonObject &details)
    {
        for (auto *card: findChildren<RepositoryCard *>())
            if (card->repo() == repo)
                card->setDetails(details);
        _layout->reflow();
        if (const auto avatar = details["owner"].toObject()["avatar_url"].toString(); avatar.startsWith("https://"))
            emit imageRequested(avatar);
    }

    void View::setImage(const QString &url, const QImage &image, const QByteArray &animation)
    {
        if (_layout->note)
            _layout->note->content()->setImage(url, image, animation);
        if (_layout->lightbox)
            _layout->lightbox->setImage(url, image, animation);
        for (auto *card: findChildren<RepositoryCard *>())
            card->setAvatar(url, image);
        for (auto *card: findChildren<VideoLinkCard *>())
            card->setLogo(url, image);
        for (auto *table: findChildren<Table *>(Qt::FindDirectChildrenOnly))
            table->setPreviewImage(url, image, animation);
        for (auto *gallery: findChildren<Gallery *>())
            gallery->setImage(url, image, animation);
    }

    void View::Layout::preview(Gallery *source, int index)
    {
        const auto origin = source->previewFrame(index);
        QList<Photo> photos;
        if (source->isGrid())
            photos = source->photos();
        else
        {
            // 解析顺序即正文顺序，封面也由宿主作为首个图片块传入。
            for (auto *gallery: articleImages)
            {
                if (gallery == source)
                    index = photos.size();
                photos.append(gallery->photos());
            }
        }
        lightbox = new Lightbox(view, style, std::move(photos), index, source->isGrid() ? 3 : 2);
        connect(lightbox, &Lightbox::imageRequested, view, &View::imageRequested);
        lightbox->open(origin);
    }

    void View::hideEvent(QHideEvent *)
    {
        emit playbackStopped();
        if (_layout->lightbox)
            _layout->lightbox->close();
    }

    int View::blockAt(int y) const
    {
        const auto &tops = _layout->blockTops;
        return int(std::upper_bound(tops.cbegin(), tops.cend(), y) - tops.cbegin()) - 1;
    }

    int View::blockTop(int index) const
    {
        return _layout->blockTops.value(index);
    }

    int View::revealAnchor(const QString &id)
    {
        if (!id.isEmpty() && !_layout->anchors.contains(id))
            for (auto &node: _layout->roots)
                if (_layout->reveal(node, id))
                {
                    _layout->reflow();
                    break;
                }
        return anchorY(id);
    }

    int View::anchorY(const QString &id) const
    {
        return _layout->anchors.value(id, -1);
    }

    void View::retainImagesAround(int top, int viewportHeight)
    {
        // 只保留当前视口及上下各一屏，长图集滚动不会累积整篇原图。
        const QRect region(0, top - viewportHeight, width(), viewportHeight * 3);
        for (auto *gallery: findChildren<Gallery *>())
            gallery->releaseOutside(region.translated(-gallery->mapTo(this, QPoint())));
    }

    void View::resizeEvent(QResizeEvent *event)
    {
        if (event->oldSize().width() != event->size().width())
            _layout->reflow();
    }

    void View::paintEvent(QPaintEvent *event)
    {
        const auto &d = *_layout;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        for (const auto &item: d.decorations)
        {
            if (!event->rect().intersects(item.bounds))
                continue;
            p.save();
            item.paint(p);
            p.restore();
        }
        for (const auto &line: d.paragraphs)
        {
            if (!event->rect().intersects(line.bounds))
                continue;
            p.setPen(line.color);
            const int from = qMax(0, qMin(d.start, d.cursor) - line.offset);
            const int to = qMin(int(line.text.string().size()), qMax(d.start, d.cursor) - line.offset);
            line.text.paint(p, d.style, line.bounds.topLeft(), from, to, d.hover - line.offset);
        }
    }

    int View::Layout::cursorAt(QPoint point) const
    {
        for (const auto &line: paragraphs)
        {
            if (point.y() < line.bounds.top())
                return line.offset;
            if (point.y() <= line.bounds.bottom())
                return line.offset + line.text.cursor(point - line.bounds.topLeft());
        }
        return plainText.size();
    }

    void View::Layout::hoverAt(QPoint point)
    {
        hover = -1;
        for (const auto &line: std::as_const(paragraphs))
            if (line.anchor)
                line.anchor->setRevealed(line.bounds.contains(point));
        view->setToolTip({});
        view->setCursor(Qt::ArrowCursor);
        for (const auto &action: actions)
            if (action.bounds.contains(point))
            {
                view->setCursor(Qt::PointingHandCursor);
                view->setToolTip(action.tooltip);
                return;
            }
        for (const auto &line: paragraphs)
        {
            if (!line.bounds.contains(point))
                continue;
            const int i = line.text.cursor(point - line.bounds.topLeft(), true);
            if (auto span = line.text.spanAt(i))
            {
                hover = line.offset + i;
                view->setCursor(span->href.isEmpty() ? Qt::IBeamCursor : Qt::PointingHandCursor);
                view->setToolTip(span->tooltip.isEmpty() ? span->href : span->tooltip);
            }
            return;
        }
    }

    void View::Layout::activate(QPoint point)
    {
        for (const auto &action: std::as_const(actions))
            if (action.bounds.contains(point))
            {
                // 动作可能重排文档并替换当前命中区域。
                auto run = action.run;
                run();
                return;
            }
        for (auto &line: paragraphs)
        {
            if (!line.bounds.contains(point))
                continue;
            const int i = line.text.cursor(point - line.bounds.topLeft(), true);
            if (auto span = line.text.spanAt(i))
            {
                if (!span->href.isEmpty())
                    emit view->linkActivated(span->href);
            }
            return;
        }
    }

    void View::mousePressEvent(QMouseEvent *event)
    {
        if (event->button() != Qt::LeftButton)
            return;
        auto &d = *_layout;
        d.press = event->pos();
        d.start = d.cursor = d.cursorAt(event->pos());
        update();
    }

    void View::mouseMoveEvent(QMouseEvent *event)
    {
        auto &d = *_layout;
        if (event->buttons().testFlag(Qt::LeftButton))
            d.cursor = d.cursorAt(event->pos());
        d.hoverAt(event->pos());
        update();
    }

    void View::mouseReleaseEvent(QMouseEvent *event)
    {
        if (event->button() == Qt::LeftButton &&
            (event->pos() - _layout->press).manhattanLength() < QApplication::startDragDistance())
            _layout->activate(event->pos());
    }

    void View::leaveEvent(QEvent *)
    {
        _layout->hoverAt({-1, -1});
        update();
    }

    void View::keyPressEvent(QKeyEvent *event)
    {
        auto &d = *_layout;
        if (event->matches(QKeySequence::Copy) && d.start != d.cursor)
        {
            auto text = d.plainText.mid(qMin(d.start, d.cursor), qAbs(d.cursor - d.start));
            for (auto it = d.paragraphs.crbegin(); it != d.paragraphs.crend(); ++it)
                it->text.restoreObjects(text, it->offset - qMin(d.start, d.cursor));
            QApplication::clipboard()->setText(
                text.remove(QChar(0x202f)).remove(QChar(0x2007)).replace(QChar::LineSeparator, '\n'));
        }
        else if (event->matches(QKeySequence::SelectAll))
        {
            d.start = 0;
            d.cursor = d.plainText.size();
            update();
        }
        else
            QWidget::keyPressEvent(event);
    }
} // namespace Markdown
