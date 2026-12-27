#ifndef SHIRONE_QT_POSTCARD_H
#define SHIRONE_QT_POSTCARD_H
#include "ImageProcessing/ImageRenderCache.h"
#include "Widgets/ShironeCard/ShironeCard.h"
#include <QStringList>
#include <QUrl>
#include <memory>

struct PostCardData
{
    QString id; // 稳定文章 id，用于卡片身份校验
    QString title;
    QString date;
    QString category;
    QString wordCount;
    QString description;
    QStringList tags;
    QUrl coverUrl; // 卡片自行向 AppResources 请求此封面
    bool pinned = false;
    bool encrypted = false;
    bool hasCover = false;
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

    void setCompact(bool compact);

    [[nodiscard]] bool isCompact() const
    {
        return _compact;
    }

    [[nodiscard]] int heightForWidth(int width) const override;

    [[nodiscard]] QSize sizeHint() const override;

signals:
    void activated(const QString &id);
    void appearanceChanged();

protected:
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

    [[nodiscard]] Layout calculateLayout(int width) const;

    void updateLayout();

    void requestCover();

    void releaseCover();

    QObject *_coverRequest = nullptr;
    bool _pressed = false;
    bool _compact = false; // 页面传入视口 md 断点，不根据卡片自身宽度推断。
    PostCardData _data;
    std::unique_ptr<Layout> _layout;
    ImageRenderCache _cover;
};

#endif // SHIRONE_QT_POSTCARD_H
