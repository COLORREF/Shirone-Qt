#pragma once
#include "Widgets/SidebarCards/SidebarCards.h"
#include <QJsonArray>

class QAbstractButton;
class ScrollArea;
namespace Markdown
{
    class View;
}

class ArticleToc final : public SidebarCard
{
    Q_OBJECT
public:
    explicit ArticleToc(QWidget *parent = nullptr);
    void setBlocks(const QJsonArray &blocks);
    void attachToViewport(QWidget *viewport);
    void setFloating(bool floating);
    void updateScroll(int y, const Markdown::View *view);

signals:
    void anchorRequested(const QString &id);

protected:
    void showEvent(QShowEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void updateHeight();
    void togglePopup(bool open);
    void placePopup();
    struct Entry
    {
        QString id;
        QAbstractButton *button;
    };
    QList<Entry> _entries;
    ScrollArea *_scroll;
    QAbstractButton *_close;
    QAbstractButton *_toggle = nullptr;
    QLayout *_dock = nullptr;
    bool _popup = false;
};
