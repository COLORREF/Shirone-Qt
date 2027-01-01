#pragma once
#include "VideoButton.h"

namespace Markdown
{
    class VideoCard final : public VideoButton
    {
        Q_OBJECT
    public:
        VideoCard(const QJsonObject &data, const Style &style, QWidget *parent);
        int heightForWidth(int width) const override;
        QRect stageRect() const;
        const Style &mediaStyle() const
        {
            return _style;
        }

    signals:
        void sourceRequested();

    private:
        void paintEvent(QPaintEvent *) override;
        void resizeEvent(QResizeEvent *) override;
        QString _title, _duration;
        QAbstractButton *_source;
    };
} // namespace Markdown
