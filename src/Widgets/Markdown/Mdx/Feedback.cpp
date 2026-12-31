#include "Feedback.h"
#include "LoadingShapes.h"
#include <QBasicTimer>
#include <QEasingCurve>
#include <QElapsedTimer>
#include <QPainter>
#include <QPainterPath>
#include <QTimerEvent>
#include <cmath>

namespace Markdown::Mdx
{
    namespace
    {
        using namespace Metrics;
        constexpr int FrameMs = 16, MorphMs = 650, RotationMs = 4666, LinearMs = 1750, ShimmerMs = 1600;
        constexpr int ContainerSize = 48, ActiveSize = 38;
        constexpr double ShimmerOpacity = .07;

        // 由首次可见绘制启动，滚出正文视口后停止，重新进入时从原来的进度继续。
        class Feedback : public Atom
        {
        public:
            Feedback(const QJsonObject &props, QWidget *parent) :
                Atom(parent),
                _props(props)
            {
                setAttribute(Qt::WA_TransparentForMouseEvents);
                if (props["progress"].isDouble())
                    _progress = qBound(0., props["progress"].toDouble(), 1.);
                setAccessibleName(props["label"].toString(tr("正在加载")));
            }

            QSizeF measure(int available, const Style &style) final
            {
                _style = style;
                if (style.reduceMotion)
                    _timer.stop();
                update();
                return extent(available);
            }

        protected:
            const QJsonObject _props;
            Style _style;
            double _progress = -1;

        private:
            virtual QSize extent(int available) const = 0;
            virtual void draw(QPainter &p, qint64 ms) const = 0;

            void hideEvent(QHideEvent *) override
            {
                _timer.stop();
            }

            void timerEvent(QTimerEvent *event) override
            {
                if (!event->matches(_timer))
                    return Atom::timerEvent(event);
                if (visibleRegion().isEmpty())
                    _timer.stop();
                else
                {
                    _elapsed += _clock.restart();
                    update();
                }
            }

            void paintEvent(QPaintEvent *) override
            {
                if (_progress < 0 && !_style.reduceMotion && !_timer.isActive() && !visibleRegion().isEmpty())
                {
                    _clock.start();
                    _timer.start(FrameMs, Qt::PreciseTimer, this);
                }
                QPainter p(this);
                p.setRenderHint(QPainter::Antialiasing);
                p.setPen(Qt::NoPen);
                draw(p, _elapsed);
            }

            QBasicTimer _timer;
            QElapsedTimer _clock;
            qint64 _elapsed = 0;
        };

        // 直接求解单位质量的阻尼弹簧，避免以显示帧率作为积分步长。
        double spring(double seconds)
        {
            constexpr double stiffness = 200., damping = .6;
            const double decay = damping * std::sqrt(stiffness);
            const double frequency = std::sqrt(stiffness - decay * decay);
            const double angle = frequency * seconds;
            return 1 - std::exp(-decay * seconds) * (std::cos(angle) + decay / frequency * std::sin(angle));
        }

        QPainterPath interpolate(LoadingShapes::Morph morph, double t)
        {
            auto point = [t](const LoadingShapes::CubicPair &pair, int i) {
                return QPointF(std::lerp(pair.from[i], pair.to[i], t) - .5,
                               std::lerp(pair.from[i + 1], pair.to[i + 1], t) - .5);
            };
            QPainterPath path(point(morph.back(), 4));
            path.reserve(1 + 3 * static_cast<int>(morph.size()));
            for (const auto &pair: morph)
                path.cubicTo(point(pair, 0), point(pair, 2), point(pair, 4));
            path.closeSubpath();
            return path;
        }

        class Loading final : public Feedback
        {
        public:
            using Feedback::Feedback;

        private:
            QSize extent(int available) const override
            {
                const int size = qMin(available, qBound(1, _props["size"].toInt(ContainerSize), 1024));
                return {size, size};
            }

            void draw(QPainter &p, qint64 ms) const override
            {
                using namespace LoadingShapes;
                const bool contained = _props["contained"].toBool();
                const bool cycling = _progress < 0;
                Morph shape = CircleToSoftBurst;
                double t = _progress, rotation = -180. * t;
                if (cycling && _style.reduceMotion)
                {
                    shape = Cycle[0];
                    t = 1;
                    rotation = 0;
                }
                else if (cycling)
                {
                    const auto phase = ms / MorphMs;
                    shape = Cycle[phase % std::size(Cycle)];
                    t = spring((ms % MorphMs) / 1000.);
                    rotation = 90. * (1 + phase % 4 + t) + 360. * (ms % RotationMs) / RotationMs;
                }
                const double size = qMin(width(), height());
                p.translate(width() / 2., height() / 2.);
                if (contained)
                {
                    p.setBrush(_style.primaryContainer);
                    p.drawEllipse(QPointF(), size / 2., size / 2.);
                }
                const double scale = size * ActiveSize / ContainerSize * (cycling ? Scale : 1.);
                p.scale(scale, scale);
                p.rotate(rotation);
                p.setBrush(contained ? _style.onPrimaryContainer : _style.primary);
                p.drawPath(interpolate(shape, t));
            }
        };

        class LinearProgress final : public Feedback
        {
        public:
            using Feedback::Feedback;

        private:
            QSize extent(int available) const override
            {
                return {available, Bar};
            }

            void draw(QPainter &p, qint64 ms) const override
            {
                const double radius = _props["strokeCap"] == "butt" ? 0. : Bar / 2.;
                auto segment = [&](double start, double end, const QColor &color) {
                    if (end <= start)
                        return;
                    p.setBrush(color);
                    p.drawRoundedRect(QRectF(start, 0, end - start, Bar), radius, radius);
                };
                if (_progress >= 0)
                {
                    const double end = width() * _progress;
                    const double gap = qBound(0., _props["gapSize"].toDouble(Bar), double(width()));
                    segment(end + gap, width(), _style.highest);
                    segment(0, end, _style.primary);
                    if (_progress > 0 && _progress < 1 && _props["showStop"].toBool(true))
                        p.drawEllipse(QPointF(end + gap / 2., Bar / 2.), Bar / 2., Bar / 2.);
                    return;
                }
                // 两条线分别从 0 和 650ms 出发，尾端延迟 250ms。
                segment(0, width(), _style.highest);
                const int time = _style.reduceMotion ? LinearMs / 2 : ms % LinearMs;
                auto sweep = [&](int delay, double duration) {
                    auto x = [&](int t) { return width() * qBound(0., (time - t) / duration, 1.); };
                    segment(x(delay + 250) + Bar / 2., x(delay) - Bar / 2., _style.primary);
                };
                sweep(0, 1000.);
                if (_props["indeterminate"] != "single")
                    sweep(650, 850.);
            }
        };

        class Skeleton final : public Feedback
        {
        public:
            using Feedback::Feedback;

        private:
            int length(const QString &name, int base, int fallback) const
            {
                const auto value = _props[name].toString();
                double pixels = _props[name].toInt(fallback);
                if (value.endsWith("rem"))
                    pixels = value.chopped(3).toDouble() * _style.rem;
                else if (value.endsWith('%'))
                    pixels = value.chopped(1).toDouble() * base / 100.;
                else if (value.endsWith("px"))
                    pixels = value.chopped(2).toDouble();
                return std::isfinite(pixels) ? qRound(qBound(0., pixels, 32768.)) : fallback;
            }

            QSize extent(int available) const override
            {
                const bool circle = _props["variant"] == "circle";
                const int diameter = qRound(2.5 * _style.rem);
                return {qMin(available, length("width", available, circle ? diameter : 4 * _style.rem)),
                        length("height", available, circle ? diameter : _style.rem)};
            }

            void draw(QPainter &p, qint64 ms) const override
            {
                const int edge = qMin(width(), height());
                const int radius = length("radius", edge, _props["variant"] == "circle" ? edge / 2 : Small);
                p.setBrush(_style.high);
                p.drawRoundedRect(rect(), radius, radius);
                if (_style.reduceMotion)
                    return;
                static const auto ease = [] {
                    QEasingCurve curve(QEasingCurve::BezierSpline);
                    curve.addCubicBezierSegment({.25, .1}, {.25, 1}, {1, 1});
                    return curve;
                }();
                const double phase = ease.valueForProgress((ms % ShimmerMs) / double(ShimmerMs));
                const double x = (2 * phase - 1) * width();
                auto color = _style.text;
                QLinearGradient sweep(x, 0, x + width(), 0);
                color.setAlpha(0);
                sweep.setColorAt(0, color);
                sweep.setColorAt(1, color);
                color.setAlphaF(ShimmerOpacity);
                sweep.setColorAt(.5, color);
                p.setBrush(sweep);
                p.drawRoundedRect(rect(), radius, radius);
            }
        };
    } // namespace

    Atom *createFeedback(const QString &kind, const QJsonObject &node, QWidget *parent)
    {
        if (kind == "LoadingIndicator")
            return new Loading(node["props"].toObject(), parent);
        if (kind == "ProgressIndicator")
            return new LinearProgress(node["props"].toObject(), parent);
        if (kind == "Skeleton")
            return new Skeleton(node["props"].toObject(), parent);
        return nullptr;
    }
} // namespace Markdown::Mdx
