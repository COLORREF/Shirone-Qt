#pragma once

#include <QLineEdit>

class CollectionSearch final : public QLineEdit
{
public:
    explicit CollectionSearch(QWidget *parent);
    void applyScale(int rem);

private:
    void refresh();
    void paintEvent(QPaintEvent *event) override;

    int _rem = 0;
};
