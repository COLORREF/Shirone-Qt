#include "TransitionStackedWidget.h"
#include "Core/Defs.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "Core/Paltette/Palette.h"
#include "Core/SizeManager/ResponsiveLayout.h"

#include <QGraphicsEffect>
#include <QPainter>
#include <QVBoxLayout>
#include <utility>

namespace Transition = UiMetrics::PageTransition;

namespace
{
    // 仅平移绘制结果，列表与双列布局仍负责卡片的真实位置。
    class PageEffect final : public QGraphicsEffect
    {
    public:
        PageEffect(QWidget *widget, bool cache) : _widget(widget), _cache(cache)
        {
            if (_cache)
                connect(&Palette::instance(), &Palette::appColorChange, this, &PageEffect::invalidate);
        }

        void invalidate()
        {
            _snapshot = {};
        }

        void setFrame(qreal opacity, qreal offset)
        {
            if (_opacity == opacity && _offset == offset)
                return;
            _opacity = opacity;
            _offset = offset;
            update();
        }

        QRectF boundingRectFor(const QRectF &source) const override
        {
            return source.adjusted(0, 0, 0, Travel);
        }

    protected:
        void draw(QPainter *painter) override
        {
            if (_opacity <= 0)
                return;
            // 长列表只截取窗口内可能出现的部分。随滚动更新取样位置，保留原来的整组透明度和位移。
            const auto region = snapshotRegion();
            if (region.isEmpty())
                return;
            const auto dpr = painter->device()->devicePixelRatioF();
            if (_snapshot.isNull() || _snapshot.devicePixelRatioF() != dpr || region != _region)
            {
                _region = region;
                if (region == _widget->rect())
                    _snapshot = sourcePixmap(Qt::LogicalCoordinates, nullptr, NoPad);
                else
                {
                    _snapshot = QPixmap(region.size() * dpr);
                    _snapshot.setDevicePixelRatio(dpr);
                    _snapshot.fill(Qt::transparent);
                    _widget->render(&_snapshot, {}, region, QWidget::DrawChildren);
                }
            }
            painter->save();
            painter->setOpacity(_opacity);
            painter->drawPixmap(QPointF(region.topLeft()) + QPointF(0, _offset), _snapshot);
            painter->restore();
            if (!_cache)
                invalidate();
        }

    private:
        static constexpr int Travel = UiMetrics::Viewport::NormalRem * (Transition::FadeRem + 2 * Transition::RiseRem);

        QRect snapshotRegion() const
        {
            auto area = _widget->rect();
            const auto *window = _widget->window();
            if (area.height() > window->height())
            {
                const int top = _widget->mapFrom(window, QPoint()).y();
                // 对齐到 4 个逻辑像素，让常见的 125%、150%、175% 缩放沿用整图的物理像素边界。
                area.setTop(qMax(0, top - Travel) / 4 * 4);
                area.setBottom(qMin(area.bottom(), top + window->height() - 1));
            }
            return area;
        }

        QWidget *const _widget;
        const bool _cache;
        QPixmap _snapshot;
        QRect _region;
        qreal _opacity = 1;
        qreal _offset = 0;
    };
}

void TransitionStackedWidget::invalidateSnapshot(QWidget *widget)
{
    if (auto *effect = dynamic_cast<PageEffect *>(widget->graphicsEffect()))
        effect->invalidate();
}

TransitionStackedWidget::TransitionStackedWidget(QWidget *parent) : QWidget(parent)
{
    // 隐藏页不参与尺寸计算，滚动区域只依据当前页的高度。
    auto *pages = new QVBoxLayout(this);
    pages->setContentsMargins(0, 0, 0, 0);
    pages->setSpacing(0);
    const auto &fade = UiMetrics::Display::LayoutEasing;
    const auto &rise = Transition::RiseEasing;
    _fade.addCubicBezierSegment(fade[0], fade[1], {1, 1});
    _rise.addCubicBezierSegment(rise[0], rise[1], {1, 1});
    _animation.setStartValue(0);
    // 旧页退出时 _pending 尚未提交。取消切换、关闭动效也会触发 Stopped。
    connect(&_animation, &QAbstractAnimation::stateChanged, this, [this](QAbstractAnimation::State state) {
        emit fadingOutChanged(state == QAbstractAnimation::Running && _pending);
    });
    connect(&_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        if (_animation.state() == QAbstractAnimation::Running)
            updateFrame(value.toInt());
    });
    connect(&_animation, &QVariantAnimation::finished, this, [this] {
        if (!_pending)
        {
            finish();
            return;
        }
        clearEffects();
        _savedMinimum = minimumHeight();
        setMinimumHeight(height());
        commit();
        updateFrame(0);
        int duration = UiMetrics::Scrolling::PageDurationMs;
        for (const auto &layer: std::as_const(_layers))
            duration = qMax(duration, layer.delayMs + Transition::RiseMs);
        start(duration);
    });
    connect(&DisplaySettings::instance(), &DisplaySettings::motionChanged, this, &TransitionStackedWidget::finish);
}

int TransitionStackedWidget::addWidget(QWidget *page)
{
    if (!page)
        return -1;
    if (const int index = layout()->indexOf(page); index >= 0)
        return index;
    layout()->addWidget(page);
    if (auto *content = qobject_cast<TransitionPage *>(page))
        connect(content, &TransitionPage::contentRequested, this, [this, page] { setCurrentWidget(page); });
    page->setVisible(!_current);
    if (!_current)
    {
        _current = page;
        emit currentChanged(currentIndex());
    }
    return layout()->indexOf(page);
}

QWidget *TransitionStackedWidget::currentWidget() const { return _current; }

int TransitionStackedWidget::currentIndex() const
{
    return _current ? layout()->indexOf(_current) : -1;
}

void TransitionStackedWidget::setCurrentIndex(int index)
{
    if (auto *item = layout()->itemAt(index))
        setCurrentWidget(item->widget());
}

void TransitionStackedWidget::setCurrentWidget(QWidget *page)
{
    if (!page || layout()->indexOf(page) < 0)
        return;
    auto *content = qobject_cast<TransitionPage *>(page);
    if (page == _current && !(content && content->hasPendingContent()))
    {
        if (_pending)
        {
            _pending.clear();
            finish();
        }
        return;
    }
    if (_pending)
    {
        _pending = page;
        return;
    }
    finish();
    _pending = page;
    if (!isVisible() || !_current || DisplaySettings::instance().options().reduceMotion)
    {
        commit();
        return;
    }
    updateFrame(0);
    start(Transition::FadeMs);
}

void TransitionStackedWidget::start(int duration)
{
    _animation.setDuration(duration);
    _animation.setEndValue(duration);
    _animation.start();
}

void TransitionStackedWidget::commit()
{
    const bool switched = _current != _pending;
    if (switched && _current)
        _current->hide();
    _current = _pending;
    _pending.clear();
    if (auto *content = qobject_cast<TransitionPage *>(_current.data()))
        content->commitContent();
    if (switched)
    {
        _current->show();
        emit currentChanged(currentIndex());
    }
    emit pageChanged();
}

void TransitionStackedWidget::clearEffects()
{
    for (const auto &layer: std::as_const(_layers))
        if (layer.widget && dynamic_cast<PageEffect *>(layer.widget->graphicsEffect()))
            layer.widget->setGraphicsEffect(nullptr);
    _layers.clear();
}

void TransitionStackedWidget::finish()
{
    _animation.stop();
    clearEffects();
    if (_pending)
        commit();
    if (_savedMinimum >= 0)
        setMinimumHeight(std::exchange(_savedMinimum, -1));
}

void TransitionStackedWidget::updateFrame(int elapsed)
{
    if (_layers.isEmpty() && _current)
    {
        auto *page = qobject_cast<TransitionPage *>(_current.data());
        const auto items = page ? page->transitionItems() : QList<TransitionPage::Item>{{_current.data(), 0}};
        for (const auto &item: items)
        {
            if (item.widget->graphicsEffect())
                continue;
            item.widget->setGraphicsEffect(new PageEffect(item.widget, item.cacheDuringTransition));
            _layers.append({item.widget, item.delayMs});
        }
    }
    const int rem = ResponsiveLayout::forWidth(window()->width()).rootFontSize();
    const auto progress = [elapsed](const QEasingCurve &curve, int duration, int delay = 0) {
        return curve.valueForProgress(qBound(0., qreal(elapsed - delay) / duration, 1.));
    };
    const qreal fade = progress(_fade, Transition::FadeMs);
    const qreal group = _pending ? 1 - fade : fade;
    const qreal wrapper = _pending ? 1 : progress(_rise, Transition::RiseMs);
    // 嵌套的容器、内容层和卡片透明度相乘，位移相加。
    for (const auto &layer: std::as_const(_layers))
    {
        if (!layer.widget)
            continue;
        if (!_pending && elapsed >= layer.delayMs + Transition::RiseMs)
        {
            // 已到终点的项恢复普通绘制，不等待最后一个错峰动画。
            if (dynamic_cast<PageEffect *>(layer.widget->graphicsEffect()))
                layer.widget->setGraphicsEffect(nullptr);
            continue;
        }
        const qreal rise = _pending ? 1 : progress(_rise, Transition::RiseMs, layer.delayMs);
        const qreal offset = (1 - group) * Transition::FadeRem + (2 - wrapper - rise) * Transition::RiseRem;
        if (auto *effect = dynamic_cast<PageEffect *>(layer.widget->graphicsEffect()))
            effect->setFrame(group * wrapper * rise, rem * offset);
    }
}
