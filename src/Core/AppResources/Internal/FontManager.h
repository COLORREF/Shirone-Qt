#ifndef SHIRONE_QT_FONTMANAGER_H
#define SHIRONE_QT_FONTMANAGER_H

#include <QObject>
#include <QUrl>

class FontManager final : public QObject
{
    Q_OBJECT

public:
    static FontManager &instance();

    void initialize(const QList<QUrl> &urls);

signals:
    void ready();

    void failed();

private:
    FontManager();

    void applyDefaultFont();

    qsizetype _pending = 0;
};

#endif // SHIRONE_QT_FONTMANAGER_H
