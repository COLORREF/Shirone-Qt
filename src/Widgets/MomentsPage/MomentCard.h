#pragma once
#include "Core/Home/HomeTypes.h"
#include "ImageProcessing/ImageRenderCache.h"
#include <QWidget>

class MarkdownHost;

class MomentCard final : public QWidget
{
    Q_OBJECT
public:
    MomentCard(const Home::Moment &item, const Home::Profile &profile, ImageRenderCache &avatar, MarkdownHost &host,
               int rem, QWidget *parent);

signals:
    void linkRequested(const QUrl &url);
    void scrollToPositionRequested(int localY);

private:
    void arrange();
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *event) override;

    int _rem, _padding;
    QString _name, _time, _location;
    QStringList _tags;
    bool _pinned;
    UiMetrics::IconKind _mood;
    // 同一页所有动态的头像和显示尺寸相同，共用一份缩放结果。
    ImageRenderCache &_avatar;
    QRect _identity, _moodBadge, _pinBadge, _place;
    QVector<QRect> _tagRects;
};
