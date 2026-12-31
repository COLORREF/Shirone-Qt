#pragma once
#include "Core/Home/HomeTypes.h"
#include "ImageProcessing/ImageRenderCache.h"
#include <QWidget>

class MomentCard final : public QWidget
{
    Q_OBJECT
public:
    MomentCard(const Home::Moment &item, const Home::Profile &profile, int rem, QWidget *parent);
    void setAvatar(const QImage &image);

signals:
    void linkRequested(const QUrl &url);

private:
    void arrange();
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *event) override;

    int _rem, _padding;
    QString _name, _time, _location;
    QStringList _tags;
    bool _pinned;
    UiMetrics::IconKind _mood;
    ImageRenderCache _avatar;
    QRect _identity, _moodBadge, _pinBadge, _place;
    QVector<QRect> _tagRects;
};
