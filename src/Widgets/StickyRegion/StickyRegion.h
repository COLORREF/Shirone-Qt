#ifndef MIZUKI_QT_STICKYREGION_H
#define MIZUKI_QT_STICKYREGION_H

#include <QPointer>
#include <QWidget>

class QScrollArea;
class QVBoxLayout;

// 占据侧栏的剩余高度；内容保留自然尺寸，只在这个区域内部移动。
// 不改变页面高度、不重设父对象，也不要求内容继承特定的卡片基类。
class StickyRegion : public QWidget
{
    Q_OBJECT
public:
    explicit StickyRegion(QWidget *parent = nullptr);
    QVBoxLayout *contentLayout() const;
    void setScrollArea(QScrollArea *area);
    void setStickyEnabled(bool enabled);
    void setTopOffset(int offset);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    int heightForWidth(int width) const override;

protected:
    bool event(QEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void updateContentGeometry();
    void updatePosition();
    QWidget *_content;
    QVBoxLayout *_layout;
    QPointer<QScrollArea> _scrollArea;
    bool _stickyEnabled = false;
    int _topOffset = 0;
};

#endif // MIZUKI_QT_STICKYREGION_H
