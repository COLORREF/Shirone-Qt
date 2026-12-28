#pragma once
#include "Core/Home/HomeTypes.h"
#include <QWidget>

class NavigationDrawer final : public QWidget
{
    Q_OBJECT
public:
    NavigationDrawer(const Home::TopBar &data, const QUrl &active, int rem, QWidget *parent);
signals:
    void closeRequested();
    void linkRequested(const QUrl &url);
};
