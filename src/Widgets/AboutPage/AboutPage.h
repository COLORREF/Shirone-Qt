#pragma once

#include "Widgets/CardControls/SectionPage.h"
#include "Widgets/MarkdownHost/MarkdownHost.h"
#include <QJsonArray>

class AboutPage final : public SectionPage
{
    Q_OBJECT
public:
    AboutPage(const QJsonArray &blocks, QWidget *footer, QWidget *parent = nullptr);
    void applyLayout(const ResponsiveLayout::Metrics &metrics) override;
    void navigate(const QUrl &url) override;
    QUrl location() const override;

private:
    bool hasPendingContent() const override
    {
        return !_anchor.isEmpty();
    }
    void commitContent() override;
    void refresh();

    MarkdownHost _host;
    Markdown::View *_view = nullptr;
    const QJsonArray _blocks;
    ResponsiveLayout::Metrics _metrics;
    QString _anchor;
};
