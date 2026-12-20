#pragma once
#include "Core/Home/HomeTypes.h"
#include <QTextLayout>
#include <QWidget>

class ArticleHeader final : public QWidget
{
    Q_OBJECT
public:
    explicit ArticleHeader(QWidget *parent);
    void setPost(const Home::PostSummary &post);
    void setRem(int rem);

signals:
    void linkRequested();
    void categoryRequested(const QString &id);
    void tagRequested(const QString &id);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *) override;

private:
    struct Meta
    {
        UiMetrics::IconKind icon;
        QRect badge, label;
        QString text, id;
    };
    void arrange();
    int hit(QPoint point) const;

    Home::PostSummary _post;
    int _rem = UiMetrics::Viewport::NormalRem;
    QTextLayout _title;
    QRect _accent, _copy;
    QList<Meta> _items;
    int _hover = -1;
    bool _copied = false;
};
