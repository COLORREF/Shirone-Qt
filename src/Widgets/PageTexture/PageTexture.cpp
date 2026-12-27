#include "PageTexture.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "Core/Paltette/Palette.h"
#include "Widgets/ShironeCard/ShironeCard.h"
#include <QApplication>
#include <QEasingCurve>
#include <QPainter>
#include <QSvgRenderer>
#include <QWidget>
#include <utility>

namespace M = UiMetrics::Display;

namespace
{
    // CSS ease-in-out，而非正弦近似。位移始终保留小数部分。
    qreal easeInOut(qreal t)
    {
        static const auto curve = [] {
            QEasingCurve easing(QEasingCurve::BezierSpline);
            easing.addCubicBezierSegment({.42, 0}, {.58, 1}, {1, 1});
            return easing;
        }();
        return curve.valueForProgress(t);
    }

    // Qt 的光栅画刷会把纯平移取整。只在小蒙版上做双线性采样，四个邻点均周期回绕。
    QImage shiftedMask(const QImage &mask, QPointF offset)
    {
        if (offset.isNull())
            return mask;
        const int w = mask.width(), h = mask.height();
        const int x0 = qFloor(-offset.x()), y0 = qFloor(-offset.y());
        constexpr int scale = 256;
        const int fx = qRound((-offset.x() - x0) * scale);
        const int fy = qRound((-offset.y() - y0) * scale);
        QImage result(mask.size(), QImage::Format_Alpha8);
        for (int y = 0; y < h; ++y)
        {
            const int sy = (y + y0 + h) % h;
            const auto *a = mask.constScanLine(sy);
            const auto *b = mask.constScanLine((sy + 1) % h);
            auto *dst = result.scanLine(y);
            int left = (x0 + w) % w;
            int prev = a[left] * (scale - fy) + b[left] * fy;
            for (int x = 0; x < w; ++x)
            {
                const int right = left + 1 == w ? 0 : left + 1;
                const int next = a[right] * (scale - fy) + b[right] * fy;
                dst[x] = (prev * (scale - fx) + next * fx + scale * scale / 2) / (scale * scale);
                prev = next;
                left = right;
            }
        }
        return result;
    }

    // 横轴是视口渐变的位置，纵轴是 SVG 蒙版的 256 级覆盖率。
    // 把透明度和底色一次合成到查找表，动画只需为有图案的像素查色。
    QImage colorTable(const Home::DisplayOptions &options, QSize size)
    {
        const auto &colors = Palette::instance();
        const auto primary = colors[ColorRole::Primary];
        const auto secondary = colors[ColorRole::Secondary];
        const auto tertiary = colors[ColorRole::Tertiary];
        const auto &name = options.texture;
        const bool topo = name == "topography";
        const int length = topo ? size.height() : size.width() + size.height();
        QImage table(length, 256, QImage::Format_ARGB32_Premultiplied);
        QPainter p(&table);
        QLinearGradient gradient(0, 0, length, 0);
        gradient.setColorAt(0, topo || name == "sakura" ? secondary : primary);
        if (name == "starlight")
            gradient.setColorAt(.5, secondary);
        gradient.setColorAt(1, name == "cyber-dots" ? secondary : name == "sakura" ? primary : tertiary);
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.fillRect(table.rect(), gradient);
        QLinearGradient coverage(0, .5, 0, 255.5);
        coverage.setColorAt(0, Qt::transparent);
        coverage.setColorAt(1, QColor::fromRgbF(0, 0, 0, options.textureOpacity));
        p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        p.fillRect(table.rect(), coverage);
        p.setCompositionMode(QPainter::CompositionMode_DestinationOver);
        p.fillRect(table.rect(), colors[ColorRole::PageBg]);
        return table;
    }
} // namespace

PageTexture::PageTexture(QWidget *page) :
    QObject(page),
    _page(page),
    _viewport(page->window())
{
    auto &settings = DisplaySettings::instance();
    connect(&settings, &DisplaySettings::textureChanged, this, &PageTexture::configure);
    connect(&settings, &DisplaySettings::motionChanged, this, &PageTexture::updatePlayback);
    connect(qApp, &QGuiApplication::applicationStateChanged, this, &PageTexture::updatePlayback);
    connect(&Palette::instance(), &Palette::appColorChange, this, [this] {
        _frame = {};
        _page->update();
    });
    connect(&_timer, &QTimer::timeout, this, &PageTexture::advance);
    _page->installEventFilter(this);
    configure();
}

void PageTexture::setViewport(QWidget *viewport)
{
    _viewport = viewport;
}

void PageTexture::setScrolling(bool scrolling)
{
    if (_scrolling == scrolling)
        return;
    _scrolling = scrolling;
    // 位置仍相对视口固定。保留动画相位，滚动结束或被打断时从原位置继续。
    updatePlayback();
}

void PageTexture::setFadingOut(bool active)
{
    if (_fadingOut == active)
        return;
    _fadingOut = active;
    // 淡出只需要更新转场区域。此时推进纹理会把两侧静止的背景也并入每帧重绘。
    updatePlayback();
}

void PageTexture::setCards(const QList<ShironeCard *> &cards)
{
    _cards = cards;
}

bool PageTexture::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Show || event->type() == QEvent::Hide)
        updatePlayback();
    return QObject::eventFilter(watched, event);
}

void PageTexture::configure()
{
    const auto &name = DisplaySettings::instance().options().texture;
    _period = name == "starlight"    ? M::StarlightMs
              : name == "topography" ? M::TopographyMs
              : name == "sakura"     ? M::SakuraMs
                                     : 0;
    _mask = {};
    _frame = {};
    _colors = {};
    _offset = {};
    _timer.stop();
    _phaseMs = 0;
    updatePlayback();
    _page->update();
}

void PageTexture::updatePlayback()
{
    const auto &options = DisplaySettings::instance().options();
    if (_timer.isActive())
    {
        _phaseMs = (_phaseMs + _elapsed.elapsed()) % _period;
        _timer.stop();
    }
    if (options.reduceMotion)
        _phaseMs = 0;
    if (options.reduceMotion && !_offset.isNull())
    {
        _offset = {};
        _frame = {};
        _page->update();
    }
    if (!_scrolling && !_fadingOut && _period && options.textureOpacity && !options.reduceMotion &&
        _page->isVisible() && qApp->applicationState() == Qt::ApplicationActive)
    {
        _elapsed.start();
        _timer.start(1000 / M::TextureFps);
    }
}

void PageTexture::advance()
{
    if (_frame.isNull())
        return;
    const auto &name = DisplaySettings::instance().options().texture;
    const qreal t = qreal((_elapsed.elapsed() + _phaseMs) % _period) / _period;
    QPointF offset;
    if (name == "starlight")
        offset = M::StarlightTravel * (_dpr * easeInOut(1 - qAbs(2 * t - 1)));
    else
        offset = {t * _mask.width(), name == "sakura" ? t * _mask.height() : 0};
    if ((offset - _offset).manhattanLength() < M::TextureMinStep)
        return;

    compose(offset);
    refreshBackground();
}

void PageTexture::refreshBackground()
{
    if (_frame.isNull())
        return;
    QRegion exposed = _page->visibleRegion();
    for (auto *card: std::as_const(_cards))
    {
        // 翻页时卡片会淡出并偏离布局位置，不能再按原矩形剔除背景。
        if (!card->isVisible() || card->graphicsEffect())
            continue;
        const QRect bounds(card->mapTo(_page, QPoint()), card->size());
        if (!exposed.intersects(bounds))
            continue;
        const int r = card->cornerRadius();
        exposed -= bounds.adjusted(0, r, 0, -r);
        exposed -= bounds.adjusted(r, 0, -r, 0);
    }
    _page->update(exposed);
}

void PageTexture::rebuild(QSize size, qreal dpr)
{
    const auto &options = DisplaySettings::instance().options();
    if (_mask.isNull() || dpr != _dpr)
    {
        _dpr = dpr;
        QSvgRenderer svg(QString(ResourcePath::Local::Texture).arg(options.texture));
        // SVG、平铺与采样均在物理像素空间完成。只在向 QWidget 输出时应用 DPR。
        QImage tile(svg.defaultSize() * dpr, QImage::Format_ARGB32_Premultiplied);
        tile.fill(Qt::transparent);
        QPainter p(&tile);
        svg.render(&p, QRectF(tile.rect()));
        p.end();
        _mask = tile.convertToFormat(QImage::Format_Alpha8);
        _offset = {};
    }
    _colors = colorTable(options, size);
#ifdef Q_OS_WASM
    // WASM 窗口缓冲使用 RGBA 字节序。颜色表已合成不透明底色，只需在重建时转换一次。
    _colors = _colors.convertToFormat(QImage::Format_RGBA8888);
    _frame = QImage(size, QImage::Format_RGBA8888);
#else
    _frame = QImage(size, QImage::Format_RGB32);
#endif
    compose(_offset);
    if (!_period)
        _colors = {};
}

void PageTexture::compose(QPointF offset)
{
    _offset = offset;
    const QImage tile = shiftedMask(_mask, offset);
    const bool vertical = DisplaySettings::instance().options().texture == "topography";
    const int w = _frame.width(), h = _frame.height();
    _frame.fill(Palette::instance()[ColorRole::PageBg]);
    // 先跳过蒙版中的透明像素，再复制同一覆盖率的重复点。135° 梯度坐标为 x+y。
    for (int sy = 0; sy < tile.height(); ++sy)
    {
        const auto *row = tile.constScanLine(sy);
        for (int y = sy; y < h; y += tile.height())
        {
            auto *dst = reinterpret_cast<QRgb *>(_frame.scanLine(y));
            for (int sx = 0; sx < tile.width(); ++sx)
            {
                const int alpha = row[sx];
                if (!alpha)
                    continue;
                const auto *ramp = reinterpret_cast<const QRgb *>(_colors.constScanLine(alpha));
                for (int x = sx; x < w; x += tile.width())
                    dst[x] = ramp[vertical ? y : x + y];
            }
        }
    }
}

void PageTexture::paint(QPainter &p, const QRect &area)
{
    if (area.isEmpty())
        return;
    const auto &options = DisplaySettings::instance().options();
    if (options.texture == "none" || !options.textureOpacity)
    {
        p.fillRect(area, Palette::instance()[ColorRole::PageBg]);
        return;
    }
    const auto dpr = _page->devicePixelRatioF();
    const QSize size = _viewport->size() * dpr;
    if (_frame.size() != size || _dpr != dpr)
        rebuild(size, dpr);
    const QPoint origin = _page->mapFrom(_viewport, QPoint());
    // 缓存已经是物理尺寸，抵消设备缩放以便光栅引擎直接复制像素。
    p.save();
    p.setClipRect(area, Qt::IntersectClip);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.scale(1 / dpr, 1 / dpr);
    p.drawImage(QPointF(origin) * dpr, _frame);
    p.restore();
}
