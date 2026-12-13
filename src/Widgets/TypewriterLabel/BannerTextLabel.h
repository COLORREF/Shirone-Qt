#ifndef SHIRONE_QT_BANNERTEXTLABEL_H
#define SHIRONE_QT_BANNERTEXTLABEL_H
#include <QEvent>
#include <QLabel>
#include <QPainter>
#include <QTextLayout>
#include <QtMath>

// Banner 标题和副标题共用的文本绘制：按指定行高排版，不依赖字体自然行距。
class BannerTextLabel : public QLabel
{
public:
    using QLabel::QLabel;

    [[nodiscard]] qreal lineHeight() const
    {
        return _lineHeight;
    }

    void setLineHeight(qreal height)
    {
        _lineHeight = height;
        updateTextHeight();
        update();
    }

protected:
    qreal layoutText(QTextLayout &layout) const
    {
        QTextOption option;
        option.setAlignment(alignment() & Qt::AlignHorizontal_Mask);
        option.setWrapMode(wordWrap() ? QTextOption::WrapAtWordBoundaryOrAnywhere : QTextOption::NoWrap);
        layout.setTextOption(option);
        qreal y = 0;
        layout.beginLayout();
        while (true)
        {
            auto line = layout.createLine();
            if (!line.isValid())
                break;
            line.setLineWidth(qMax(1, contentsRect().width()));
            const auto height = _lineHeight > 0 ? _lineHeight : line.height();
            line.setPosition(QPointF(0, y + (height - line.height()) / 2));
            y += height;
        }
        layout.endLayout();
        return y > 0 ? y : (_lineHeight > 0 ? _lineHeight : fontMetrics().height());
    }

    [[nodiscard]] qreal textHeight(const QString &text) const
    {
        QTextLayout layout(text, font(), this);
        return layoutText(layout);
    }

    virtual void updateTextHeight()
    {
        setFixedHeight(qCeil(textHeight(text())) + contentsMargins().top() + contentsMargins().bottom());
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setPen(palette().color(QPalette::WindowText));
        QTextLayout layout(text(), font(), this);
        const auto height = layoutText(layout);
        const auto rect = contentsRect();
        const auto y = alignment().testFlag(Qt::AlignVCenter) ? (rect.height() - height) / 2 : 0;
        layout.draw(&painter, QPointF(rect.left(), rect.top() + y));
    }

    void resizeEvent(QResizeEvent *event) override
    {
        QLabel::resizeEvent(event);
        updateTextHeight();
    }

    void changeEvent(QEvent *event) override
    {
        QLabel::changeEvent(event);
        if (event->type() == QEvent::FontChange)
            updateTextHeight();
    }

private:
    qreal _lineHeight = 0;
};

#endif // SHIRONE_QT_BANNERTEXTLABEL_H
