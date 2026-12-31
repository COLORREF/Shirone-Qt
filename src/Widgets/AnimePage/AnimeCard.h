#pragma once

#include "Core/Home/HomeTypes.h"
#include <QWidget>

class WavyProgress;

class AnimeCard final : public QWidget
{
    Q_OBJECT
public:
    AnimeCard(const Home::AnimeItem &item, int rem, QWidget *parent);
    void setListMode(bool list);
    int heightForWidth(int width) const override;

signals:
    void linkRequested(const QUrl &url);

private:
    class Cover;
    void paintTrack(QPainter &p, QRect area) const;
    QRect coverRect(int width) const;
    int layoutContent(int width, QPainter *painter) const;
    void resizeEvent(QResizeEvent *) override;
    void paintEvent(QPaintEvent *) override;

    const Home::AnimeItem _item;
    const int _rem;
    Cover *_cover;
    QString _meta, _progress;
    WavyProgress *_wave = nullptr;
    bool _list = false;
};
