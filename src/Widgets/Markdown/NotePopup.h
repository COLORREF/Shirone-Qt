#pragma once
#include "MediaControls.h"
#include <QJsonObject>

class QScrollArea;

namespace Markdown
{
    class View;

    class NoteButton final : public QAbstractButton
    {
    public:
        NoteButton(QWidget *parent, const Style &style, const QString &label);

    private:
        void paintEvent(QPaintEvent *) override;
        void keyPressEvent(QKeyEvent *event) override;
        const Style &_style;
    };

    class NotePopup final : public MediaOverlay
    {
        Q_OBJECT
    public:
        static NotePopup *open(QWidget *source, const QRect &anchor, const QJsonObject &note, const Style &style);
        void setStyle(const Style &style);
        View *content() const
        {
            return _content;
        }

    signals:
        void linkActivated(const QString &href);

    private:
        NotePopup(QWidget *source, const QRect &anchor, const QJsonObject &note, const Style &style);
        void arrange();
        void paintEvent(QPaintEvent *) override;
        void resizeEvent(QResizeEvent *) override;
        void mousePressEvent(QMouseEvent *event) override;
        bool eventFilter(QObject *watched, QEvent *event) override;
        Style _style;
        QPointer<QWidget> _source;
        QRect _anchor, _panel;
        QScrollArea *_area;
        View *_content;
        bool _abbr;
    };
} // namespace Markdown
