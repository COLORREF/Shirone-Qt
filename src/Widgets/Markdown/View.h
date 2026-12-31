#pragma once
#include "Style.h"
#include <QJsonArray>
#include <QWidget>
#include <memory>

namespace Markdown
{
    class Document;
    class VideoCard;
    // 文档只消费静态块和图片，不依赖网络、站点数据模型或主题单例。
    class View final : public QWidget
    {
        Q_OBJECT
    public:
        explicit View(QWidget *parent = nullptr);
        ~View() override;
        // 宿主在 setBlocks 前声明是否能嵌入平台播放器，默认按普通外链处理。
        void setPlatformVideoEmbedding(bool enabled);
        void setDocument(const Document &document);
        void setBlocks(const QJsonArray &blocks);
        void setStyle(const Style &style);
        void setDiagram(const QString &url, const QByteArray &svg);
        enum class AudioState
        {
            Paused,
            Playing,
            Error
        };
        void setAudioState(const QString &url, AudioState state);
        void setRepository(const QString &repo, const QJsonObject &details);
        void setImage(const QString &url, const QImage &image, const QByteArray &animation = {});
        void retainImagesAround(int top, int viewportHeight);
        int blockAt(int y) const;
        int blockTop(int index) const;
        int anchorY(const QString &id) const;
        int revealAnchor(const QString &id);

    signals:
        void videoCardCreated(const QJsonObject &block, VideoCard *card);
        void videoRequested(const QJsonObject &block, VideoCard *card);
        void audioRequested(const QString &url);
        void playbackStopped();
        void repositoryRequested(const QString &repo);
        void diagramRequested(const QString &url);
        void imageRequested(const QString &url, QObject *request);
        void linkActivated(const QString &href);
        void anchorCopyRequested(const QString &id);
        void layoutChanged();

    protected:
        void paintEvent(QPaintEvent *event) override;
        void resizeEvent(QResizeEvent *event) override;
        void mousePressEvent(QMouseEvent *event) override;
        void mouseMoveEvent(QMouseEvent *event) override;
        void mouseReleaseEvent(QMouseEvent *event) override;
        void hideEvent(QHideEvent *) override;
        void leaveEvent(QEvent *event) override;
        void keyPressEvent(QKeyEvent *event) override;

    private:
        friend class NotePopup;
        void renderBlocks(const QJsonArray &blocks);
        class Layout;
        std::unique_ptr<Layout> _layout;
    };
} // namespace Markdown
