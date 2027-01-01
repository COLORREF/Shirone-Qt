#pragma once

#include "Core/Home/HomeTypes.h"
#include <QAbstractButton>

class TopBarButton final : public QAbstractButton
{
public:
    enum class Role
    {
        Brand,
        Link,
        Action,
        Menu,
        ThemeItem,
        Drawer,
        Child
    };

    TopBarButton(Role role, const QString &label, UiMetrics::IconKind icon, QWidget *parent);
    void setRem(int rem);
    int preferredWidth() const;
    QSize sizeHint() const override
    {
        return _role == Role::Action ? minimumSize() : QSize(preferredWidth(), height());
    }
    void setLink(const Home::NavLink &link);
    void setSymbol(UiMetrics::IconKind icon);
    void setBannerRatio(qreal ratio);
    void setSelected(bool selected);

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void paintEvent(QPaintEvent *) override;

private:
    Role _role;
    UiMetrics::IconKind _icon;
    UiMetrics::IconKind _trailing = UiMetrics::IconKind::Count;
    int _rem = UiMetrics::Viewport::NormalRem;
    qreal _bannerRatio = 0;
    qreal _arrowAngle = 0;
    bool _selected = false;
};
