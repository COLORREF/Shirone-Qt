#pragma once
#include <QWidget>

class QSlider;
class QAbstractButton;

// 面板只负责展示与编辑，状态及其生存期由 DisplaySettings 管理。
class DisplayPanel final : public QWidget
{
public:
    DisplayPanel(int rem, QWidget *parent);

protected:
    void resizeEvent(QResizeEvent *) override;
    void paintEvent(QPaintEvent *) override;

private:
    void refresh();
    qreal _scale;
    QSlider *_slider;
    QAbstractButton *_reset;
    QAbstractButton *_motion;
    QList<QAbstractButton *> _styles, _textures, _segments;
};
