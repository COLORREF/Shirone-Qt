#pragma once

#include <QPointer>
#include <QVariantAnimation>
#include <QWidget>

class TransitionStackedWidget;

// 复用同一控件的页面可在淡出后提交内容，并按显示顺序提供入场项。
class TransitionPage : public QWidget
{
    Q_OBJECT
public:
    using QWidget::QWidget;

protected:
    struct Item
    {
        QWidget *widget;
        int delayMs;
        bool cacheDuringTransition = false;
    };
    virtual QList<Item> transitionItems() const = 0;
    virtual bool hasPendingContent() const = 0;
    virtual void commitContent() = 0;

signals:
    void contentRequested();

private:
    friend class TransitionStackedWidget;
};

class TransitionStackedWidget final : public QWidget
{
    Q_OBJECT
public:
    explicit TransitionStackedWidget(QWidget *parent = nullptr);
    int addWidget(QWidget *page);
    QWidget *currentWidget() const;
    int currentIndex() const;
    static void invalidateSnapshot(QWidget *widget);

public slots:
    void setCurrentWidget(QWidget *page);
    void setCurrentIndex(int index);

signals:
    void currentChanged(int index);
    void fadingOutChanged(bool active);
    void pageChanged();

private:
    void start(int duration);
    void commit();
    void updateFrame(int elapsed);
    void clearEffects();
    void finish();

    QPointer<QWidget> _current;
    QPointer<QWidget> _pending;
    QVariantAnimation _animation;
    QEasingCurve _fade{QEasingCurve::BezierSpline};
    QEasingCurve _rise{QEasingCurve::BezierSpline};
    struct Layer
    {
        QPointer<QWidget> widget;
        int delayMs;
    };
    QList<Layer> _layers;
    int _savedMinimum = -1;
};
