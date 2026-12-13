#ifndef SHIRONE_QT_STICKYREGION_H
#define SHIRONE_QT_STICKYREGION_H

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

    [[nodiscard]] QVBoxLayout *contentLayout() const;

    void setScrollArea(QScrollArea *area);

    void setStickyEnabled(bool enabled);

    void setTopOffset(int offset);

    [[nodiscard]] QSize sizeHint() const override;

    [[nodiscard]] QSize minimumSizeHint() const override;

    [[nodiscard]] int heightForWidth(int width) const override;

    bool eventFilter(QObject *watched, QEvent *event) override;

protected:
    bool event(QEvent *event) override;

private:
    void updateContentGeometry() const;

    void updatePosition() const;

    QWidget *_content;
    QVBoxLayout *_layout;
    QPointer<QScrollArea> _scrollArea;
    bool _stickyEnabled = false;
    int _topOffset = 0;
};

#endif // SHIRONE_QT_STICKYREGION_H
