//
// Created by TX on 2026/6/23.
//

#include "SizeManager.h"
#include <QApplication>
#include <QWidget>

SizeManager::SizeManager(QObject *parent) :
    QObject(parent)
{}

SizeManager *SizeManager::manager()
{
    static auto *m = new SizeManager(qApp);
    return m;
}

void SizeManager::setViewportSize(QSize size)
{
    if (size == _viewport)
        return;
    _viewport = size;
    _metrics = layoutForViewport(size);
    emit layoutMetricsChanged(_metrics);
}
