#include "InlineText.h"
#include "InlineButton.h"
#include "NotePopup.h"
#include "Gallery.h"

namespace Markdown
{
    using namespace Metrics;

    void InlineItems::create(const QJsonArray &spans, const Style &style, QWidget *parent)
    {
        InlineButton *spoiler = nullptr;
        int group = 0;
        for (int i = 0; i < spans.size(); ++i)
        {
            const auto span = spans.at(i).toObject();
            const int id = span["spoilerId"].toInt(span["spoiler"].toBool() ? 1 : 0);
            if (id && group != id)
            {
                spoiler = new InlineButton(style, parent);
                spoiler->enableSpoiler();
                spoiler->hide();
                buttons.append(spoiler);
            }
            if (span["type"] == "image")
            {
                auto *image = new Gallery(span, parent);
                image->hide();
                images.insert(i, image);
                if (id)
                {
                    spoiler->addContent(image);
                    image->setAttribute(Qt::WA_TransparentForMouseEvents);
                }
            }
            group = id;
            if (id)
                controls.insert(i, spoiler);
            else if (span["abbr"].toBool())
            {
                auto *button = new InlineButton(style, parent);
                const auto name = span["text"].toString(), definition = span["tooltip"].toString();
                button->setAccessibleName(name);
                button->setAccessibleDescription(definition);
                button->setToolTip(definition);
                button->hide();
                QObject::connect(button, &QAbstractButton::clicked, button, [button, name, definition, &style] {
                    const QJsonArray spans{QJsonObject{{"text", definition}}};
                    const QJsonArray blocks{QJsonObject{{"type", "paragraph"}, {"spans", spans}}};
                    NotePopup::open(button, button->rect(), {{"label", name}, {"blocks", blocks}, {"abbr", true}},
                                    style);
                });
                buttons.append(button);
                controls.insert(i, button);
            }
        }
    }

    void InlineText::place(QPoint origin, const Style &style) const
    {
        for (const auto &object: _objects)
        {
            auto *gallery = object.gallery;
            if (!gallery)
                continue;
            const auto &span = _spans[object.spanIndex];
            const auto line = _text->lineForTextPosition(span.start);
            const int x = qRound(qMin(line.cursorToX(span.start), line.cursorToX(span.end)));
            const auto size = object.extent.toSize();
            const int y = qRound(center(line.lineNumber()) - size.height() / 2.);
            gallery->arrange(size.width(), style, size);
            gallery->setGeometry(QRect(origin + QPoint(x, y), size));
            gallery->setVisible(!span.control || span.control->exposed());
        }

        QHash<InlineButton *, QRegion> regions;
        for (const auto &span: _spans)
        {
            if (!span.control || span.end == span.start)
                continue;
            auto &region = regions[span.control];
            for (int i = _text->lineForTextPosition(span.start).lineNumber(); i < _text->lineCount(); ++i)
            {
                const auto line = _text->lineAt(i);
                if (line.textStart() >= span.end)
                    break;
                const int a = qMax(span.start, line.textStart());
                const int b = qMin(span.end, line.textStart() + line.textLength());
                const qreal x = line.cursorToX(a), right = line.cursorToX(b);
                const qreal h = span.control->isCheckable() ? _tops[i + 1] - _tops[i] : _baseLineHeight;
                region += QRectF(qMin(x, right), center(i) - h / 2, qAbs(right - x), h).toAlignedRect();
            }
        }
        for (auto it = regions.begin(); it != regions.end(); ++it)
        {
            auto *button = it.key();
            const auto bounds = it.value().boundingRect();
            button->setGeometry(bounds.translated(origin));
            button->setMask(it.value().translated(-bounds.topLeft()));
            button->show();
            button->refresh();
        }
    }
} // namespace Markdown
