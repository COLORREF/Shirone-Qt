#pragma once

#include "Core/Home/HomeTypes.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include <QTextLayout>
#include <QWidget>

class FooterBar final : public QWidget
{
    Q_OBJECT
public:
    FooterBar(const Home::Footer &data, QWidget *parent);
    void applyLayout(const ResponsiveLayout::Metrics &metrics);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    void rebuildText();
    void layoutText();
    void updateTexture();
    void setHoveredLink(int index);

    Home::Footer _data;
    QTextLayout _text;
    QList<QTextLayout::FormatRange> _links;
    QPixmap _texture;
    int _secondRow = 0;
    int _hovered = -1;
    int _rem = UiMetrics::Viewport::NormalRem;
    int _dividerY = 0;
};
