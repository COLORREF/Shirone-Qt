#ifndef SHIRONE_QT_WIDGET_H
#define SHIRONE_QT_WIDGET_H

#include "index/BasicFramework.h"

class SizeManager;
class QLabel;

class Widget : public BasicFramework
{
    Q_OBJECT

public:
    explicit Widget(QWidget *parent = nullptr);

    ~Widget() override;

protected:
    void resizeEvent(QResizeEvent *event) override;
};

#endif // SHIRONE_QT_WIDGET_H
