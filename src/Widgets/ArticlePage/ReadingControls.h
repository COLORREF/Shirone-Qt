#pragma once
#include <QWidget>

class CardButton;
class ArticleToc;

// 普通模式使用右侧浮动按钮，专注阅读时切换为底部工具栏。
class ReadingControls final : public QWidget
{
    Q_OBJECT
public:
    ReadingControls(ArticleToc *toc, QWidget *viewport);
    void setArticleVisible(bool visible);
    void leave();
    bool active() const
    {
        return _active;
    }
    int widthRem() const;

signals:
    void modeChanged();

private:
    void setActive(bool active);
    void place();
    bool eventFilter(QObject *watched, QEvent *event) override;
    void paintEvent(QPaintEvent *) override;
    ArticleToc *_toc;
    CardButton *_enter, *_floating, *_contents, *_wide, *_exit;
    bool _article = false, _active = false;
};
