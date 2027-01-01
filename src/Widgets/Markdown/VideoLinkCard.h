#pragma once
#include "VideoButton.h"

namespace Markdown
{
    // 仅提供一个外链操作，不创建播放器或额外的来源按钮。
    class VideoLinkCard final : public VideoButton
    {
        Q_OBJECT
    public:
        VideoLinkCard(const QJsonObject &data, const Style &style, QWidget *parent);
        int heightForWidth(int width) const override;

    private:
        void paintLogo(QPainter &p, const QRect &tile);
        void paintEvent(QPaintEvent *) override;
        void keyPressEvent(QKeyEvent *event) override;
        const QString _host;
    };
} // namespace Markdown
