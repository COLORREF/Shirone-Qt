#include "DiagramTheme.h"
#include <cmath>
#include <array>

namespace Markdown
{
    namespace
    {
        double luminance(QColor color)
        {
            const auto linear = [](double v) { return v <= .03928 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4); };
            return .2126 * linear(color.redF()) + .7152 * linear(color.greenF()) + .0722 * linear(color.blueF());
        }

        // 与 Shirone 的 readableColor 一致，按优先级取第一个达标色，否则取对比度最高者。
        QColor readable(QColor background, std::initializer_list<QColor> candidates, double minimum = 4.5)
        {
            const double base = luminance(background) + .05;
            double best = 0;
            QColor result;
            for (auto color: candidates)
            {
                const double light = luminance(color) + .05;
                const double contrast = qMax(light, base) / qMin(light, base);
                if (contrast >= minimum)
                    return color;
                if (contrast > best)
                {
                    best = contrast;
                    result = color;
                }
            }
            return result;
        }
    } // namespace

    QByteArray themedDiagram(QByteArray svg, const Style &s)
    {
        const auto surfaceText = [&](QColor bg) {
            return readable(bg, {s.text, s.muted, s.inverseText, s.onPrimaryContainer});
        };
        const auto text = surfaceText(s.lowest);
        const auto line = readable(s.lowest, {s.muted, s.text, s.inverseText, s.onPrimaryContainer}, 3);
        const auto set = [&](const QByteArray &role, QColor color) {
            svg.replace("\"@" + role + "@\"", "\"" + color.name().toLatin1() + "\"");
        };
        const auto container = [&](const QByteArray &role, QColor bg, QColor onBg, QColor accent, QColor onAccent) {
            set(role, bg);
            set(role + "Text", readable(bg, {onBg, onAccent, text, s.inverseText}));
            set(role + "Border", readable(bg, {accent, line, s.inverseText}, 3));
        };
        set("canvas", s.lowest);
        set("text", text);
        set("line", line);
        set("primary", s.primary);
        set("onPrimary", s.onPrimary);
        set("low", s.low);
        set("lowText", surfaceText(s.low));
        set("container", s.container);
        set("containerText", surfaceText(s.container));
        set("high", s.high);
        set("highText", surfaceText(s.high));
        set("error", s.error);
        set("errorContainer", s.errorContainer);
        container("node", s.primaryContainer, s.onPrimaryContainer, s.primary, s.onPrimary);
        container("secondary", s.secondaryContainer, s.onSecondaryContainer, s.secondary, s.onSecondary);
        container("note", s.tertiaryContainer, s.onTertiaryContainer, s.tertiary, s.onTertiary);
        // base 主题的 pie4–12 和 git0–7 由容器色做 HSL 偏移得到。
        const auto shift = [](QColor color, int hue, int lightness) {
            return QColor::fromHslF(std::fmod(qMax(0.f, color.hslHueF()) + hue / 360. + 1., 1.), color.hslSaturationF(),
                                    qBound(0., color.lightnessF() + lightness / 100., 1.));
        };
        const std::array bases = {s.primaryContainer, s.secondaryContainer, s.tertiaryContainer};
        if (svg.contains("@pie"))
        {
            constexpr int hues[] = {0, 0, 0, 60, -60, 120, 60, -60, 120};
            constexpr int light[] = {-10, -10, -10, -10, -10, 0, -20, -20, -10};
            for (int i = 0; i < 9; ++i)
                set("pie" + QByteArray::number(i + 4), shift(bases[i < 3 ? i : 0], hues[i], light[i]));
        }
        if (svg.contains("@git"))
        {
            constexpr int hues[] = {0, 0, 0, -30, -60, -90, 60, 120};
            for (int i = 0; i < 8; ++i)
                set("git" + QByteArray::number(i), shift(bases[i < 3 ? i : 0], hues[i], s.dark ? 25 : -25));
        }
        return svg;
    }
} // namespace Markdown
