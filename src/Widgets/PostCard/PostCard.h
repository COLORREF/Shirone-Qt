#ifndef SHIRONE_QT_POSTCARD_H
#define SHIRONE_QT_POSTCARD_H
#include "Core/Home/HomeTypes.h"
#include "Widgets/UiMotion.h"
#include "Widgets/ShironeCard/ShironeCard.h"
#include <QAbstractButton>
#include <QUrl>
#include <memory>

class PostCover;

struct PostCardData
{
    QString id; // 稳定文章 id，用于卡片身份校验
    QString title;
    QString date;
    Home::TaxonomyItem category;
    QString wordCount;
    QString description;
    QList<Home::TaxonomyItem> tags;
    QUrl coverUrl; // 卡片自行向 AppResources 请求此封面
    bool pinned = false;
    bool encrypted = false;
    bool hasCover = false;
    bool coverLeft = false;
};

class PostCard : public ShironeCard
{
    Q_OBJECT

public:
    explicit PostCard(const PostCardData &data, QWidget *parent = nullptr);
    ~PostCard() override;

    // 批量替换卡片数据；身份或封面可用性变化时清空旧封面，避免串图。
    void setData(const PostCardData &data);

    [[nodiscard]] const PostCardData &data() const
    {
        return _data;
    }

    void setCover(const QPixmap &cover);

    void clearCover();

    enum class Mode
    {
        List,
        Compact,
        Grid
    };
    void setMode(Mode mode);

    [[nodiscard]] int heightForWidth(int width) const override;

    [[nodiscard]] QSize sizeHint() const override;

signals:
    void activated(const QString &id);
    void appearanceChanged();
    void categoryRequested(const QString &id);
    void tagRequested(const QString &id);

protected:
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

    void paintEvent(QPaintEvent *event) override;

    void resizeEvent(QResizeEvent *event) override;

    void showEvent(QShowEvent *event) override;

    void hideEvent(QHideEvent *event) override;

    bool event(QEvent *event) override;

private:
    struct Layout;
    class PostLink;

    [[nodiscard]] Layout calculateLayout(int width) const;

    void updateLayout();

    void createLinks();
    bool articleTarget(QPoint point) const;
    void requestCover();

    void releaseCover();

    QObject *_coverRequest = nullptr;
    bool _pressed = false;
    Mode _mode = Mode::List;
    PostCardData _data;
    std::unique_ptr<Layout> _layout;
    PostCover *_cover;
    QAbstractButton *_category = nullptr;
    QList<PostLink *> _tags;
    UiMotion _arrow{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Decelerate};
    qreal _shift = 0;
};

#endif // SHIRONE_QT_POSTCARD_H
