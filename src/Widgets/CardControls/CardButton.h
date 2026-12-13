#ifndef SHIRONE_QT_CARDBUTTON_H
#define SHIRONE_QT_CARDBUTTON_H
#include <QAbstractButton>
#include "Widgets/SvgIcon/SvgIcon.h"

// 卡片内的纯视觉按钮，导航或媒体行为由调用方决定。
class CardButton : public QAbstractButton
{
public:
    enum class Style
    {
        Plain,
        Filled,
        TonalText,
        Close,
        Standard
    };

    CardButton(SvgIcon::Kind icon, const QString &label, Style style, int size, QWidget *parent = nullptr);

    void setIconKind(SvgIcon::Kind icon);

    // TonalText 带内联文字：文字或字体变化时同步重算宽度，避免沿用构造时的尺寸把文字裁掉。
    void setLabel(const QString &label);

protected:
    void paintEvent(QPaintEvent *event) override;

    void enterEvent(QEnterEvent *event) override;

    void leaveEvent(QEvent *event) override;

    void changeEvent(QEvent *event) override;

private:
    void updateTextMetrics();

    SvgIcon::Kind _icon;
    Style _style;
};

#endif // SHIRONE_QT_CARDBUTTON_H
