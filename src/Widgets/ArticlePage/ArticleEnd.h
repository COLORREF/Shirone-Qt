#pragma once
#include "Core/Home/HomeTypes.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include <QWidget>

namespace ArticleEnd
{
    // 版内收尾区和卡片外的导航共用排版入口。宽度随文章栏变化，断点跟随视口。
    class Section : public QWidget
    {
        Q_OBJECT
    public:
        explicit Section(QWidget *parent);
        void applyLayout(const ResponsiveLayout::Metrics &metrics);
    signals:
        void linkRequested(const QUrl &url);

    protected:
        virtual int arrange() = 0;
        void resizeEvent(QResizeEvent *event) override;
        ResponsiveLayout::Metrics _metrics;
    };

    struct Context
    {
        Home::PostSummary post;
        Home::ArticleOptions options;
        QString author, avatar, site;
        QUrl url;
    };

    using Posts = QHash<QString, Home::PostSummary>;
    Section *details(QWidget *parent, const Context &context, const Posts &posts);
    Section *navigation(QWidget *parent, const Context &context, const Posts &posts);
    Section *sharing(QWidget *parent, const Context &context);
} // namespace ArticleEnd
