#pragma once
#include "Style.h"
#include <QPointer>
#include <QWidget>
#include <memory>

namespace Markdown
{
    class DiagramCanvas;
    class DiagramDialog;
    struct DiagramData;

    class Diagram final : public QWidget
    {
        Q_OBJECT
    public:
        Diagram(const QJsonObject &block, const QString &heading, QWidget *parent);
        int arrange(int width, const Style &style);
        void setDiagram(const QString &url, const QByteArray &svg);

    signals:
        void requested(const QString &url);

    private:
        void paintEvent(QPaintEvent *) override;
        void hideEvent(QHideEvent *) override;
        bool eventFilter(QObject *, QEvent *) override;
        void expand(bool expanded);
        void openDialog();

        QString _url;
        std::shared_ptr<DiagramData> _data;
        DiagramCanvas *_canvas;
        QWidget *_more, *_toolbar;
        QPointer<DiagramDialog> _dialog;
        bool _requested = false;
    };
} // namespace Markdown
