#pragma once
#include "Style.h"
#include "../ImageViewport.h"
#include <QAbstractButton>
#include <QImage>
#include <QJsonObject>

namespace Markdown
{
    class RepositoryCard final : public QAbstractButton
    {
        Q_OBJECT
    public:
        RepositoryCard(const QString &repo, const Style &style, QWidget *parent);
        const QString &repo() const
        {
            return _repo;
        }
        int heightForWidth(int width) const override;
        void setDetails(const QJsonObject &details);
        void setAvatar(const QString &url, const QImage &image);

    signals:
        void requested(const QString &repo);
        void imageRequested(const QString &url, QObject *request);

    private:
        int layoutCard(int width, QPainter *p) const;
        void paintEvent(QPaintEvent *) override;
        const Style &_style;
        const QString _repo;
        QString _description, _avatarUrl;
        QImage _avatar;
        ImageViewport _viewport;
        QList<QPair<Icon, QString>> _stats;
        bool _requested = false;
    };
} // namespace Markdown
