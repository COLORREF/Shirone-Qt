#pragma once

#include "Core/Home/HomeTypes.h"
#include "Widgets/CardControls/GridEntry.h"
#include "Widgets/CardControls/GridReveal.h"

class CardFlow;

// 项目、设备和游戏共用同一张卡片，封面和页脚链接是独立的键盘焦点。
class ShowcaseCard final : public QWidget, public GridEntry
{
    Q_OBJECT
public:
    ShowcaseCard(const Home::Project &project, int rem, QWidget *parent);
    ShowcaseCard(const Home::Device &device, int rem, QWidget *parent);
    ShowcaseCard(const Home::Game &game, int rem, QWidget *parent);
    int heightForWidth(int width) const override;
    void reveal(int index) override
    {
        _reveal.play(index);
    }

signals:
    void linkRequested(const QUrl &url);
    void layoutChanged();

private:
    class Media;
    struct Fact
    {
        QString text;
        UiMetrics::IconKind icon = UiMetrics::IconKind::Count;
        bool trailing = false;
    };
    enum class Section
    {
        Project,
        Device,
        Game
    };

    ShowcaseCard(Section section, const QString &title, const QString &description, UiMetrics::IconKind icon, int rem,
                 QWidget *parent);
    void addMedia(const QString &url, const QString &alt, const QUrl &link = {});
    void addAction(const QString &label, UiMetrics::IconKind icon, const QUrl &link);
    void setDetails(const QString &featured, const QStringList &tags);
    QRect featuredRect(int width) const;
    int drawFacts(const QList<Fact> &facts, QRect area, bool subtitle, QPainter *p) const;
    int layoutBody(int width, QPainter *p) const;
    int layoutFooter(int width, QPainter *p, bool place) const;
    bool event(QEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    void resizeEvent(QResizeEvent *) override;
    void paintEvent(QPaintEvent *) override;

    const Section _section;
    const QString _title, _description;
    const UiMetrics::IconKind _icon;
    const int _rem;
    GridReveal _reveal{this};
    QString _featured, _specs;
    QList<Fact> _subtitle, _facts, _tags;
    Media *_media = nullptr;
    CardFlow *_actions = nullptr;
    int _actionWidth = 0;
};
