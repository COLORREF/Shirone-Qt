//
// Created by TX on 2026/6/23.
//

#ifndef SHIRONE_QT_SIZEMANAGER_H
#define SHIRONE_QT_SIZEMANAGER_H
#include "Core/Defs.h"
#include <QObject>
#include "ResponsiveLayout.h"

class SizeManager : public QObject
{
    Q_OBJECT

    explicit SizeManager(QObject *parent);

public:
    static SizeManager *manager();

    [[nodiscard]] const ResponsiveLayout::Metrics &metrics() const
    {
        return _metrics;
    }

    void setViewportSize(QSize size);

signals:
    void layoutMetricsChanged(const ResponsiveLayout::Metrics &metrics);

private:
    QSize _viewport;
    ResponsiveLayout::Metrics _metrics =
        layoutForViewport(QSize(UiMetrics::Viewport::InitialWidth, UiMetrics::Viewport::InitialHeight));
};

#endif // SHIRONE_QT_SIZEMANAGER_H
