#pragma once
#include "Style.h"
#include <QAbstractButton>

namespace Markdown
{
    class VideoCard final : public QAbstractButton
    {
        Q_OBJECT
    public:
        VideoCard(const QJsonObject &data, const Style &style, QWidget *parent);
        int heightForWidth(int width) const override;

    signals:
        void sourceRequested();

    private:
        void paintEvent(QPaintEvent *) override;
        void resizeEvent(QResizeEvent *) override;
        const Style &_style;
        QString _title;
        QAbstractButton *_source;
    };
} // namespace Markdown
