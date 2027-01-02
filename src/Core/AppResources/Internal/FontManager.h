#ifndef SHIRONE_QT_FONTMANAGER_H
#define SHIRONE_QT_FONTMANAGER_H

#include <QObject>
#include <QUrl>

class FontManager final : public QObject
{
    Q_OBJECT

public:
    static FontManager &instance();

    void initialize(const QUrl &baseUrl, const QStringList &paths);

signals:
    void ready();

    void failed(const QString &file);

private:
    FontManager();

    void applyDefaultFont();
};

#endif // SHIRONE_QT_FONTMANAGER_H
