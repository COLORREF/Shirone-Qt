#pragma once
#include "Style.h"
#include "../ImageViewport.h"
#include <QAbstractButton>
#include <QImage>

namespace Markdown
{
    // 仅提供一个外链操作，不创建播放器或额外的来源按钮。
    class VideoLinkCard final : public QAbstractButton
    {
        Q_OBJECT
    public:
        VideoLinkCard(const QJsonObject &data, const Style &style, QWidget *parent);
        int heightForWidth(int width) const override;
        void setLogo(const QString &url, const QImage &image);

    signals:
        void imageRequested(const QString &url, QObject *request);

    private:
        void paintLogo(QPainter &p, const QRect &tile);
        void paintEvent(QPaintEvent *) override;
        void keyPressEvent(QKeyEvent *event) override;
        const Style &_style;
        const QString _host;
        const QString _logoUrl;
        QImage _logo;
        ImageViewport _viewport;
    };
} // namespace Markdown
