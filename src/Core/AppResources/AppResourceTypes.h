#ifndef SHIRONE_QT_APPRESOURCETYPES_H
#define SHIRONE_QT_APPRESOURCETYPES_H
#include <QList>
#include <QUrl>

struct BannerSources
{
    QList<QUrl> desktopLight;
    QList<QUrl> desktopDark;
    QList<QUrl> mobileLight;
    QList<QUrl> mobileDark;
};

#endif // SHIRONE_QT_APPRESOURCETYPES_H
