#pragma once
#include <QObject>
#include <QRect>
#include <functional>

// 只在有图片或请求时跟踪滚动和布局。独立于网络，正文图集也能按同一视口规则回收单个格子。
class ImageViewport : public QObject
{
public:
    ImageViewport(QWidget *owner, std::function<void(const QRect &)> retain);
    QRect visibleRect() const;
    QObject *watch();
    void stop();
    bool active() const
    {
        return _lifetime != nullptr;
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QRect region(bool retain) const;
    QWidget *_owner;
    std::function<void(const QRect &)> _retain;
    QObject *_lifetime = nullptr;
};
