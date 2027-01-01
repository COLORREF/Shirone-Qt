#include "AboutPage.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "Core/Paltette/Palette.h"
#include "Widgets/Markdown/View.h"
#include "Widgets/ShironeCard/ShironeCard.h"
#include <QTimer>
#include <QVBoxLayout>

AboutPage::AboutPage(const QJsonArray &blocks, QWidget *footer, QWidget *parent) :
    SectionPage(Site::About, footer, parent),
    _blocks(blocks)
{
    connect(&Palette::instance(), &Palette::appColorChange, this, &AboutPage::refresh);
    connect(&DisplaySettings::instance(), &DisplaySettings::motionChanged, this, &AboutPage::refresh);
}

void AboutPage::applyLayout(const ResponsiveLayout::Metrics &metrics)
{
    const bool changed = metrics.compact != _metrics.compact || metrics.stacked != _metrics.stacked ||
                         metrics.narrowArchive != _metrics.narrowArchive ||
                         metrics.singleImageColumn != _metrics.singleImageColumn;
    _metrics = metrics;
    if (changed)
        refresh();
}

void AboutPage::refresh()
{
    if (!_view)
        return;
    const int rem = _metrics.rootFontSize();
    const int padding = _metrics.stacked ? rem * 3 / 2 : 2 * rem;
    card()->layout()->setContentsMargins(padding, padding + rem / 2, padding, padding);
    _view->setStyle(MarkdownHost::style(_metrics));
}

void AboutPage::navigate(const QUrl &url)
{
    _anchor = url.fragment(QUrl::FullyDecoded);
    emit contentRequested();
}

QUrl AboutPage::location() const
{
    return _route.location({});
}

void AboutPage::commitContent()
{
    if (!_view)
    {
        _view = new Markdown::View(card());
        _view->setObjectName("aboutBody");
        card()->layout()->addWidget(_view);
        _host.bindBody(_view, this, [this](const QUrl &url) { emit linkRequested(url); },
                       [this](int y) { emit scrollToPositionRequested(y); });
        refresh();
        _view->setBlocks(_blocks);
    }
    if (!_anchor.isEmpty())
    {
        // 等页面切换和首次排版结束后再定位站内链接指向的章节。
        QTimer::singleShot(0, this, [this, anchor = _anchor] {
            const int y = _view->revealAnchor(anchor);
            if (y >= 0 && isVisible())
                emit scrollToPositionRequested(_view->mapTo(this, QPoint(0, y)).y());
        });
        _anchor.clear();
    }
}
