#pragma once

#include <QPixmap>
#include <QTextLayout>
#include <QWidget>

class BannerShadow;

namespace Home
{
    struct PostSummary;
}

// 文章页和首页共享轮播图。这个覆盖层只负责文章标题、简介和发布日期。
class ArticleBanner final : public QWidget
{
public:
    explicit ArticleBanner(QWidget *parent);
    void setPost(const Home::PostSummary &post);
    void setScrolling(bool active);

protected:
    void resizeEvent(QResizeEvent *) override;
    void paintEvent(QPaintEvent *) override;

private:
    void arrange();
    void drawScrollingTitle(QPainter &painter, const QRect &dirty, qreal top);

    BannerShadow *_shadow;
    QTextLayout _title;
    QPixmap _scrollTitle;
    QColor _scrollTitleColor;
    bool _scrolling = false;
    QTextLayout _description;
    QString _date;
    qreal _dividerY = 0;
    qreal _dateY = 0;
};
