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
    bool hasEntries() const
    {
        return !_entries.isEmpty();
    }
    void openPopup(QAbstractButton *trigger, QWidget *anchor);
    void placePopup();
    void updateScroll(int y, const Markdown::View *view);

signals:
    void entriesChanged();
    void anchorRequested(const QString &id);

protected:
    void showEvent(QShowEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void updateHeight();
    void closePopup();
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
    QWidget *_popup = nullptr;
    QWidget *_anchor = nullptr;
};
