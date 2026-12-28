#pragma once
#include "Widgets/UiMotion.h"
#include <QWidget>

class ScrollArea;
class QLineEdit;
class QVBoxLayout;
class TopBarButton;

class SearchPanel final : public QWidget
{
    Q_OBJECT
public:
    SearchPanel(TopBarButton *anchor, int rem, bool mobile, QWidget *parent);
    bool mobile() const
    {
        return _mobile;
    }
signals:
    void closeRequested();
    void postRequested(const QString &id);

protected:
    void paintEvent(QPaintEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;

private:
    void positionField(int width);
    void search();
    void updateResults();
    void refreshColors();
    bool _mobile;
    int _rem;
    int _side;
    int _resultsTop;
    QWidget *_field;
    QLineEdit *_input;
    TopBarButton *_clear;
    ScrollArea *_results;
    QVBoxLayout *_list;
    UiMotion _expand{this, UiMetrics::TopBar::TransitionMs, UiMetrics::Motion::Emphasized};
};
