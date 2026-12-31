#pragma once
#include "Core/Home/HomeTypes.h"
#include <QAbstractButton>

namespace ArchiveControls
{
    struct Scale
    {
        int rem;
        bool stacked;
        int px(int units) const
        {
            return qRound(qreal(units) * rem / UiMetrics::Viewport::NormalRem);
        }
    };
    enum class Grouping
    {
        Year,
        Category,
        Tag
    };
    QAbstractButton *segment(QWidget *parent, Scale scale, const QString &label,
                             UiMetrics::IconKind icon = UiMetrics::IconKind::Count);
    QAbstractButton *header(QWidget *parent, Scale scale, const QString &title, int count, bool open);
    QAbstractButton *post(QWidget *parent, Scale scale, const Home::PostSummary &data, Grouping grouping,
                          const QString &group);
    QAbstractButton *indexEntry(QWidget *parent, Scale scale, const Home::TaxonomyItem &item, UiMetrics::IconKind icon);
    QAbstractButton *breadcrumb(QWidget *parent, Scale scale, const QString &title);
} // namespace ArchiveControls
