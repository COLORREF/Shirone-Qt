#pragma once
#include "ImageViewport.h"
#include <QImage>
#include <QUrl>

// 控件持有显示结果。相同来源在同一次可见期间只请求一次，包括失败的情况。
class ViewportImage final : public ImageViewport
{
public:
    using Ready = std::function<void(const QImage &, const QByteArray &)>;
    ViewportImage(QWidget *owner, Ready ready, std::function<void()> clear);
    void setSource(const QUrl &url);
    void release();

private:
    bool eventFilter(QObject *watched, QEvent *event) override;
    Ready _ready;
    std::function<void()> _clear;
    QUrl _url;
};
