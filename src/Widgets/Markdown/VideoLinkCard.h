#pragma once
#include "Style.h"
#include <QAbstractButton>

namespace Markdown
{
    // 仅提供一个外链操作，不创建播放器或额外的来源按钮。
    class VideoLinkCard final : public QAbstractButton
    {
        Q_OBJECT
    public:
        VideoLinkCard(const QJsonObject &data, const Style &style, QWidget *parent);
        int heightForWidth(int width) const override;

    private:
        void paintLogo(QPainter &p, const QRect &tile);
        void paintEvent(QPaintEvent *) override;
        void keyPressEvent(QKeyEvent *event) override;
        const Style &_style;
        const QString _host;
    };
} // namespace Markdown
