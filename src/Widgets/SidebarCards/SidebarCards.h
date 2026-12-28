#pragma once
#include "Core/Home/HomeTypes.h"
#include "Widgets/ShironeCard/ShironeCard.h"

class QAbstractButton;
class QVBoxLayout;
class QLabel;

// 标题与操作区、正文、可选底部入口分别管理。更新正文不影响另外两区。
class SidebarCard : public ShironeCard
{
public:
    explicit SidebarCard(const QString &title, QWidget *parent = nullptr);

protected:
    void setTitle(const QString &title);
    void setHeaderVisible(bool visible);
    void addHeaderAction(QAbstractButton *button);
    QAbstractButton *addFooter(const QString &label, bool external = false);
    void clearContent();
    QVBoxLayout *contentLayout;

private:
    QWidget *_header;
    QLabel *_title;
};

class DirectoryCard final : public SidebarCard
{
    Q_OBJECT
public:
    enum class Kind
    {
        Categories,
        Series,
        Tags
    };
    DirectoryCard(Kind kind, const QList<Home::TaxonomyItem> &items, int limit, QWidget *parent);
signals:
    void itemActivated(const QString &id);
    void viewAllRequested();
};
