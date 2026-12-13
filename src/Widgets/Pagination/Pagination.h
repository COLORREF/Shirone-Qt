#ifndef SHIRONE_QT_PAGINATION_H
#define SHIRONE_QT_PAGINATION_H
#include "Core/Defs.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include <QWidget>

class QAbstractButton;
class QHBoxLayout;
class QLineEdit;
class QIntValidator;
class QStackedWidget;

// 只展示页码并发出切页意图，文章筛选和分页由 ContentWidget 处理。
class Pagination : public QWidget
{
    Q_OBJECT

public:
    explicit Pagination(QWidget *parent = nullptr);

    void setPage(int current, int total);

    void applyLayout(const ResponsiveLayout::Metrics &metrics);

    [[nodiscard]] int currentPage() const
    {
        return _current;
    }

    [[nodiscard]] int totalPages() const
    {
        return _total;
    }

    bool eventFilter(QObject *object, QEvent *event) override;

signals:
    void pageRequested(int page);

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    void updateControls();

    void updateMode();

    void cancelEdit();

    QAbstractButton *_previous;
    QAbstractButton *_next;
    QAbstractButton *_jump;
    QLineEdit *_editor;
    QIntValidator *_validator;
    QStackedWidget *_center;
    QStackedWidget *_jumpStack;
    QWidget *_numbers;
    QHBoxLayout *_numberLayout;
    int _current = 1;
    int _total = 0;
    int _rem = UiMetrics::Viewport::NormalRem;
};

#endif // SHIRONE_QT_PAGINATION_H
