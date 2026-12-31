#pragma once
#include <QAbstractButton>
#include "Core/Home/HomeTypes.h"

// 行内按钮共用一套换行测量，标签左对齐，资料链接按行居中。
class CardFlow final : public QWidget
{
public:
    CardFlow(QWidget *parent, int columnGap, int rowGap, Qt::Alignment alignment = Qt::AlignLeft);
    void add(QAbstractButton *button);
    QAbstractButton *addAction(const QString &text, int rem, UiMetrics::IconKind icon);
    QAbstractButton *addFilter(const QString &text, int rem, UiMetrics::IconKind icon = UiMetrics::IconKind::Count);
    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] int heightForWidth(int width) const override;

protected:
    void resizeEvent(QResizeEvent *) override;

private:
    int arrange(int width, bool place) const;
    QList<QAbstractButton *> _buttons;
    int _columnGap, _rowGap;
    Qt::Alignment _alignment;
};

class TagCloud final : public QWidget
{
    Q_OBJECT
public:
    enum class Style
    {
        Sidebar,
        Index
    };
    TagCloud(const QList<Home::TaxonomyItem> &tags, Style style, int rem, QWidget *parent);
signals:
    void tagRequested(const QString &id);
};
