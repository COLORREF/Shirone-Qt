#pragma once

#include "Style.h"
#include <QJsonArray>
#include <QScrollArea>

namespace Markdown
{
    class OptionBar final : public QScrollArea
    {
        Q_OBJECT
    public:
        explicit OptionBar(const QJsonArray &items, const Style &style, QWidget *parent);
        void arrange(const QRect &bounds, int selected);
        static QString preference(const QString &group);
        static void remember(const QString &group, const QString &value);

    signals:
        void chosen(int index);

    protected:
        void wheelEvent(QWheelEvent *event) override;
        bool eventFilter(QObject *target, QEvent *event) override;

    private:
        class Tab;
        QList<Tab *> _tabs;
        const Style &_style;
    };
} // namespace Markdown
