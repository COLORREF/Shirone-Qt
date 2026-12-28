#ifndef SHIRONE_QT_CARDBUTTON_H
#define SHIRONE_QT_CARDBUTTON_H
#include "Core/Defs.h"
#include <QAbstractButton>
#include "Widgets/SvgIcon/SvgIcon.h"

// 卡片内的纯视觉按钮，导航或媒体行为由调用方决定。
class CardButton : public QAbstractButton
{
public:
    using Style = UiMetrics::ButtonStyle;

    CardButton(SvgIcon::Kind icon, const QString &label, Style style, int size, QWidget *parent = nullptr);

    void setIconKind(SvgIcon::Kind icon);

protected:
    void paintEvent(QPaintEvent *event) override;

    void enterEvent(QEnterEvent *event) override;

    void leaveEvent(QEvent *event) override;

private:
    SvgIcon::Kind _icon;
    Style _style;
};

#endif // SHIRONE_QT_CARDBUTTON_H
