#pragma once

#include "Core/Home/HomeTypes.h"
#include <QAbstractButton>
#include <QVariantAnimation>

namespace ArchiveControls
{
    class Motion final : public QVariantAnimation
    {
    public:
        Motion(QObject *parent, int duration, const std::array<QPointF, 2> &curve);
        void play(qreal from, qreal to);
    };

    struct Scale
    {
        int rem;
        bool narrow;
        int px(int units) const
        {
            return qRound(qreal(units) * rem / UiMetrics::Archive::Unit);
        }
    };

    QAbstractButton *segment(QWidget *parent, Scale scale, const QString &label);
    QAbstractButton *header(QWidget *parent, Scale scale, const QString &title, int count, bool open);
    QAbstractButton *post(QWidget *parent, Scale scale, const Home::PostSummary &data);
    QAbstractButton *indexEntry(QWidget *parent, Scale scale, const Home::TaxonomyItem &item, bool tag);
    QAbstractButton *breadcrumb(QWidget *parent, Scale scale, const QString &value, bool tag);
} // namespace ArchiveControls
