#pragma once
#include "Core/Home/HomeTypes.h"
#include "Widgets/CardControls/PanelButton.h"

namespace ArchiveControls
{
    using Scale = PanelButton::Scale;
    enum class Grouping
    {
        Year,
        Category,
        Tag
    };
    QAbstractButton *header(QWidget *parent, Scale scale, const QString &title, int count, bool open);
    QAbstractButton *post(QWidget *parent, Scale scale, const Home::PostSummary &data, Grouping grouping,
                          const QString &group);
    QAbstractButton *indexEntry(QWidget *parent, Scale scale, const Home::TaxonomyItem &item, UiMetrics::IconKind icon);
    QAbstractButton *breadcrumb(QWidget *parent, Scale scale, const QString &title);
} // namespace ArchiveControls
