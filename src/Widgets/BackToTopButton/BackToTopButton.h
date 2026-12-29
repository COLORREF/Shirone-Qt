#pragma once

#include <QAbstractButton>
#include <QVariantAnimation>

class QScrollArea;
class QGraphicsDropShadowEffect;

class BackToTopButton final : public QAbstractButton
{
    Q_OBJECT
public:
    explicit BackToTopButton(QScrollArea *area);
    void setSuppressed(bool suppressed);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void paintEvent(QPaintEvent *) override;

private:
    void resizeToViewport();
    void trackScroll(int position);
    void setShown(bool shown);
    void applyFrame(qreal progress);
    void updateShadow();

    QScrollArea *_area;
    bool _suppressed = false;
    QGraphicsDropShadowEffect *_shadow;
    QVariantAnimation _motion;
    QEasingCurve _travel{QEasingCurve::BezierSpline};
    QEasingCurve _fade{QEasingCurve::BezierSpline};
    int _rem = 0;
    int _anchor = 0;
    bool _hiddenOnScroll = false;
    bool _shown = false;
    qreal _opacity = 0;
    qreal _scale = 1;
};
