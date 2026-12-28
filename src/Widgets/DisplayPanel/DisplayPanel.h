#pragma once
#include <QPointer>
#include <QWidget>

class QAbstractButton;
class ScrollArea;
class DisplaySection;

// 标题、分类与页脚保持固定，短视口只滚动当前分类的选项。
class DisplayPanel final : public QWidget
{
    Q_OBJECT
public:
    DisplayPanel(int rem, int tab, QWidget *parent);
    [[nodiscard]] int tab() const
    {
        return _tab;
    }
    [[nodiscard]] bool sheet() const
    {
        return _sheet;
    }
    [[nodiscard]] QRect panelGeometry() const;
    [[nodiscard]] QWidget *confirmation() const
    {
        return _confirmation;
    }
    void cancelReset();

signals:
    void geometryChanged();
    void closeRequested();

protected:
    void resizeEvent(QResizeEvent *) override;
    void paintEvent(QPaintEvent *) override;
    bool focusNextPrevChild(bool next) override;
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    int px(int value) const;
    void selectTab(int tab);
    void refresh();
    void askReset();

    int _rem, _tab;
    bool _sheet;
    int _headerHeight, _tabsHeight, _bodyTop, _footerHeight;
    QAbstractButton *_close, *_reset;
    QList<QAbstractButton *> _tabs;
    ScrollArea *_scroll;
    QList<QList<DisplaySection *>> _pages;
    QPointer<QWidget> _confirmation;
};
