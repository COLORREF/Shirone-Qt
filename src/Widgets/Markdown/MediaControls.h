#pragma once
#include "Style.h"
#include <QAbstractButton>
#include <QPointer>

namespace Markdown
{
    class MediaButton final : public QAbstractButton
    {
    public:
        MediaButton(QWidget *parent, const Style &style, Icon icon, const QString &label, bool photo = false);
        void setAction(Icon icon, const QString &label);
        void setRevealed(bool revealed);

    private:
        void paintEvent(QPaintEvent *) override;
        const Style &_style;
        Icon _icon;
        bool _photo;
        bool _revealed = true;
    };

    // 在应用窗口内实现模态层，桌面和 WebAssembly 共用焦点与尺寸管理。
    class MediaOverlay : public QWidget
    {
    public:
        explicit MediaOverlay(QWidget *owner);
        void open();

    protected:
        bool eventFilter(QObject *watched, QEvent *event) override;
        bool focusNextPrevChild(bool next) override;
        void keyPressEvent(QKeyEvent *event) override;
        void hideEvent(QHideEvent *event) override;
        void wheelEvent(QWheelEvent *event) override;
        void mousePressEvent(QMouseEvent *event) override;

    private:
        QPointer<QWidget> _previousFocus;
    };
} // namespace Markdown
