#pragma once
#include "Core/Home/HomeTypes.h"
#include "ImageProcessing/ImageRenderCache.h"
#include <QWidget>

class MarkdownHost;
class MomentGallery;
namespace Markdown
{
    class View;
    struct Style;
}

class MomentCard final : public QWidget
{
    Q_OBJECT
public:
    MomentCard(const Home::Moment &item, const Home::Profile &profile, ImageRenderCache &avatar, MarkdownHost &host,
               const Markdown::Style &style, QWidget *parent);
    void applyStyle(const Markdown::Style &style);

signals:
    void linkRequested(const QUrl &url);
    void scrollToPositionRequested(int localY);

private:
    void arrange();
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *event) override;

    Markdown::View *_view = nullptr;
    MomentGallery *_gallery = nullptr;
    int _rem = 0, _padding = 0;
    QString _name, _time, _location;
    QStringList _tags;
    bool _pinned;
    UiMetrics::IconKind _mood;
    // 同一页所有动态的头像和显示尺寸相同，共用一份缩放结果。
    ImageRenderCache &_avatar;
    QRect _identity, _moodBadge, _pinBadge, _place;
    QVector<QRect> _tagRects;
};
