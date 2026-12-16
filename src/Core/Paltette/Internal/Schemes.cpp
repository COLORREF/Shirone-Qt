// Material Color Utilities 0.4.0 (Google LLC, Apache-2.0, see Material/LICENSE).
// 仅实现 Shirone 使用的 phone 平台、默认对比度，省略运行时动态角色依赖图。
#include "Schemes.h"

#include "Material/cam/hct_solver.h"
#include "Material/dislike/dislike.h"
#include "Material/temperature/temperature_cache.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

namespace PaletteInternal
{
    namespace
    {
        using namespace material_color_utilities;
        using enum Style;
        using enum ColorRole;
        using std::clamp;
        using std::max;
        using std::min;

        struct Ramp
        {
            double hue, chroma;
            QRgb at(double tone, double multiplier = 1) const
            {
                return SolveToInt(hue, chroma * multiplier, tone);
            }
            bool yellow() const
            {
                return hue >= 105 && hue < 125;
            }
            bool cyan() const
            {
                return hue >= 170 && hue < 207;
            }
        };

        // 同一色阶的明度极值可跨风格、规范和明暗模式复用，生成完成即释放缓存。
        class ToneSearch
        {
        public:
            double highest(Ramp ramp)
            {
                return extreme(ramp, true);
            }
            double lowest(Ramp ramp)
            {
                return extreme(ramp, false);
            }

        private:
            std::map<std::tuple<double, double, bool>, int> cache;
            double extreme(Ramp ramp, bool fromLight)
            {
                const auto key = std::make_tuple(ramp.hue, ramp.chroma, fromLight);
                if (auto it = cache.find(key); it != cache.end())
                    return it->second;
                // 从明度端点向内找第一个可达到目标色度的色调；超出色域时取最饱和的候选。
                double best = -1;
                int result = 0;
                for (int i = 0; i <= 100; ++i)
                {
                    int tone = fromLight ? 100 - i : i;
                    double c = CamFromInt(ramp.at(tone)).chroma;
                    if (c > best)
                    {
                        best = c;
                        result = tone;
                    }
                    if (c >= ramp.chroma)
                        break;
                }
                cache.emplace(key, result);
                return result;
            }
        };

        struct Ramps
        {
            Ramp primary, secondary, tertiary, neutral, variant, error = {25, 84};
        };

        template <size_t N> double piecewise(double hue, const int (&bounds)[N], const int (&values)[N])
        {
            size_t i = 0;
            while (i + 1 < N && hue >= bounds[i + 1])
                ++i;
            return values[i];
        }

        template <size_t N> double rotate(double hue, const int (&bounds)[N], const int (&values)[N])
        {
            return SanitizeDegreesDouble(hue + piecewise(hue, bounds, values));
        }

        Ramps classicRamps(Style style, const Hct &seed, TemperatureCache &temperature)
        {
            double h = seed.get_hue(), c = seed.get_chroma();
            switch (style)
            {
                case TonalSpot:
                    return {{h, 36}, {h, 16}, {SanitizeDegreesDouble(h + 60), 24}, {h, 6}, {h, 8}};
                case Rainbow:
                    return {{h, 48}, {h, 16}, {SanitizeDegreesDouble(h + 60), 24}, {h, 0}, {h, 0}};
                case FruitSalad:
                    return {{SanitizeDegreesDouble(h - 50), 48},
                            {SanitizeDegreesDouble(h - 50), 36},
                            {h, 36},
                            {h, 10},
                            {h, 16}};
                case Monochrome:
                    return {{h, 0}, {h, 0}, {h, 0}, {h, 0}, {h, 0}};
                case Neutral:
                    return {{h, 12}, {h, 8}, {h, 16}, {h, 2}, {h, 2}};
                case Content:
                case Fidelity: {
                    auto third = FixIfDisliked(style == Content ? temperature.GetAnalogousColors(3, 6)[2]
                                                                : temperature.GetComplement());
                    return {{h, c},
                            {h, max(c - 32, c * .5)},
                            {third.get_hue(), third.get_chroma()},
                            {h, c / 8},
                            {h, c / 8 + 4}};
                }
                case Expressive: {
                    constexpr int bounds[] = {0, 21, 51, 121, 151, 191, 271, 321};
                    double n = SanitizeDegreesDouble(h + 15);
                    return {{SanitizeDegreesDouble(h + 240), 40},
                            {rotate(h, bounds, {45, 95, 45, 20, 45, 90, 45, 45}), 24},
                            {rotate(h, bounds, {120, 120, 20, 45, 20, 15, 20, 120}), 32},
                            {n, 8},
                            {n, 12}};
                }
                case Vibrant: {
                    constexpr int bounds[] = {0, 41, 61, 101, 131, 181, 251, 301};
                    return {{h, 200},
                            {rotate(h, bounds, {18, 15, 10, 12, 15, 18, 15, 12}), 24},
                            {rotate(h, bounds, {35, 30, 20, 25, 30, 35, 30, 25}), 32},
                            {h, 10},
                            {h, 12}};
                }
            }
            Q_UNREACHABLE();
        }

        Ramps modernRamps(Style style, double h, bool dark)
        {
            double e = piecewise(h, {0, 3, 13, 23, 33, 43, 153, 273}, {12, 22, 32, 12, 22, 32, 22, 12});
            switch (style)
            {
                case Neutral: {
                    bool blue = h >= 250 && h < 270;
                    return {{h, blue ? 12. : 8.},
                            {h, blue ? 6. : 4.},
                            {rotate(h, {0, 38, 105, 161, 204, 278, 333}, {-32, 26, 10, -39, 24, -15, -32}), 20},
                            {h, 1.4},
                            {},
                            {e, 50}};
                }
                case TonalSpot:
                    return {{h, dark ? 26. : 32.},
                            {h, 16},
                            {rotate(h, {0, 20, 71, 161, 333}, {-40, 48, -32, 40, -32}), 28},
                            {h, 5},
                            {},
                            {e, 60}};
                case Expressive: {
                    constexpr int bounds[] = {0, 105, 140, 204, 253, 278, 300, 333};
                    Ramp n{rotate(h, {0, 71, 124, 253, 278, 300}, {10, 0, 10, 0, 10, 0}), 18};
                    if (dark)
                        n.chroma = n.yellow() ? 6 : 14;
                    return {{h, dark ? 36. : 48.},
                            {rotate(h, bounds, {-160, 155, -100, 96, -96, -156, -165, -160}), dark ? 16. : 24.},
                            {rotate(h, bounds, {-165, 160, -105, 101, -101, -160, -170, -165}), 48},
                            n,
                            {},
                            {e, 64}};
                }
                case Vibrant: {
                    double second = rotate(h, {0, 38, 105, 140, 333}, {-14, 10, -14, 10, -14});
                    return {{h, 74},
                            {second, 56},
                            {rotate(h, {0, 38, 71, 105, 140, 161, 253, 333}, {-72, 35, 24, -24, 62, 50, 62, -72}), 56},
                            {second, 28},
                            {},
                            {e, 80}};
                }
                default:
                    Q_UNREACHABLE();
            }
        }

        double contrast(double a, double b)
        {
            double x = YFromLstar(a) + 5, y = YFromLstar(b) + 5;
            return max(x, y) / min(x, y);
        }
        double foreground(double bg, double ratio)
        {
            double y = YFromLstar(bg) + 5;
            double light = min(100., LstarFromY(y * ratio - 5) + .4);
            double dark = max(0., LstarFromY(y / ratio - 5) - .4);
            double l = contrast(bg, light), d = contrast(bg, dark);
            if (std::round(bg) < 60)
                return l >= ratio || l >= d || (std::abs(l - d) < .1 && d < ratio) ? light : dark;
            return d >= ratio || d >= l ? dark : light;
        }
        double ensureContrast(double tone, double bg, double ratio)
        {
            return contrast(tone, bg) >= ratio ? tone : foreground(bg, ratio);
        }

        // 四组强调色的前四个角色和三组固定色在 ColorRole 中各自连续。
        struct Scheme
        {
            QRgb *data;
            QRgb &operator[](ColorRole role)
            {
                return data[int(role)];
            }
            void accent(ColorRole base, Ramp ramp, double color, double onColor, double container, double onContainer)
            {
                auto out = data + int(base);
                out[0] = ramp.at(color);
                out[1] = ramp.at(onColor);
                out[2] = ramp.at(container);
                out[3] = ramp.at(onContainer);
            }
        };

        // 2021 规范中 content / fidelity 的次色容器从标准明度向色域内部搜索。
        double secondaryContainer(Ramp ramp, bool dark)
        {
            double tone = dark ? 30 : 90;
            double peak = Hct(ramp.at(tone)).get_chroma();
            double closest = peak;
            while (closest < ramp.chroma)
            {
                tone += dark ? 1 : -1;
                double next = Hct(ramp.at(tone)).get_chroma();
                if (next < peak || std::abs(next - ramp.chroma) < .4)
                    break;
                if (std::abs(next - ramp.chroma) < std::abs(closest - ramp.chroma))
                    closest = next;
                peak = next;
            }
            return tone;
        }

        void classicScheme(Scheme out, ToneSearch &search, const Ramps &r, Style style, bool dark, double seedTone)
        {
            bool mono = style == Monochrome;
            bool faithful = style == Content || style == Fidelity;
            double color = dark ? 80 : 40, on = dark ? 20 : 100, container = dark ? 30 : 90,
                   onContainer = dark ? 90 : 30;
            auto accent = [&](ColorRole base, ColorRole dim, Ramp ramp, double raw, double dimTarget) {
                double bg = raw;
                double main = color;
                if (faithful)
                {
                    main = dark ? max(main, bg + 10) : min(main, bg - 10);
                    if (bg >= 50 && bg < 60)
                    {
                        bg = dark ? 60 : 49;
                        main = dark ? max(main, bg + 10) : min(main, bg - 10);
                    }
                }
                out.accent(base, ramp, main, on, bg,
                           faithful ? ensureContrast(foreground(raw, 4.5), bg, 4.5) : onContainer);
                out[dim] = ramp.at(dark ? min(95., ensureContrast(dimTarget, 17, 4.5)) : min(35., dimTarget));
            };
            if (mono)
            {
                out.accent(Primary, r.primary, dark ? 100 : 0, dark ? 10 : 90, dark ? 85 : 25, dark ? 0 : 100);
                out.accent(Secondary, r.secondary, color, dark ? 10 : 100, dark ? 30 : 85, dark ? 90 : 10);
                out.accent(Tertiary, r.tertiary, dark ? 90 : 25, dark ? 10 : 90, dark ? 60 : 49, dark ? 0 : 100);
                out[PrimaryDim] = r.primary.at(dark ? 95 : 0);
                out[SecondaryDim] = r.secondary.at(dark ? 90 : 35);
                out[TertiaryDim] = r.tertiary.at(dark ? 95 : 20);
            }
            else
            {
                double third = faithful ? FixIfDisliked(Hct(r.tertiary.at(seedTone))).get_tone() : container;
                accent(Primary, PrimaryDim, r.primary, faithful ? seedTone : container,
                       style == Neutral ? 85 : min(style == TonalSpot ? 90. : 100., search.highest(r.primary)));
                accent(Secondary, SecondaryDim, r.secondary,
                       faithful ? secondaryContainer(r.secondary, dark) : container,
                       style == Neutral ? 85 : min(90., search.highest(r.secondary)));
                accent(Tertiary, TertiaryDim, r.tertiary, third,
                       min(style == TonalSpot ? 90. : 100., search.highest(r.tertiary)));
            }
            out.accent(Error, r.error, color, on, container, mono && !dark ? 10 : onContainer);
            out[ErrorDim] = r.error.at(dark ? foreground(17, 4.5) : 35);
            out[InversePrimary] = r.primary.at(dark ? 40 : 80);
            out[SurfaceTint] = r.primary.at(color);
            if (mono)
            {
                out.accent(PrimaryFixed, r.primary, 40, 30, 100, 90);
                out.accent(SecondaryFixed, r.secondary, 80, 70, 10, 25);
                out.accent(TertiaryFixed, r.tertiary, 40, 30, 100, 90);
            }
            else
            {
                out.accent(PrimaryFixed, r.primary, 90, 80, 10, 30);
                out.accent(SecondaryFixed, r.secondary, 90, 80, 10, 30);
                out.accent(TertiaryFixed, r.tertiary, 90, 80, 10, 30);
            }
            auto n = r.neutral, v = r.variant;
            out[Surface] = n.at(dark ? 6 : 98);
            out[SurfaceDim] = n.at(dark ? 6 : 87);
            out[SurfaceBright] = n.at(dark ? 24 : 98);
            out[SurfaceContainerLowest] = n.at(dark ? 4 : 100);
            out[SurfaceContainerLow] = n.at(dark ? 10 : 96);
            out[SurfaceContainer] = n.at(dark ? 12 : 94);
            out[SurfaceContainerHigh] = n.at(dark ? 17 : 92);
            out[SurfaceContainerHighest] = n.at(dark ? 22 : 90);
            out[OnSurface] = n.at(dark ? 90 : 10);
            out[SurfaceVariant] = v.at(container);
            out[OnSurfaceVariant] = v.at(dark ? 80 : 30);
            out[Outline] = v.at(dark ? 60 : 50);
            out[OutlineVariant] = v.at(dark ? 30 : 80);
            out[InverseSurface] = n.at(dark ? 90 : 20);
            out[InverseOnSurface] = n.at(dark ? 20 : 95);
            out[Shadow] = out[Scrim] = qRgb(0, 0, 0);
        }

        struct SurfaceFactors
        {
            double low, normal, high, highest, edge, text;
        };

        SurfaceFactors factors(Style style, bool yellow, bool dark)
        {
            switch (style)
            {
                case Neutral:
                    return {1.3, 1.6, 1.9, 2.2, 2.5, 2.2};
                case TonalSpot:
                    return {1.25, 1.4, 1.5, 1.7, 1.7, 1.7};
                case Expressive:
                    return yellow ? SurfaceFactors{1.3, 1.6, 1.95, 2.3, 2.7, dark ? 3. : 2.3}
                                  : SurfaceFactors{1.15, 1.3, 1.45, 1.6, 1.75, 1.6};
                case Vibrant:
                    return {1.08, 1.15, 1.22, 1.29, 1.36, 1};
                default:
                    Q_UNREACHABLE();
            }
        }

        struct Background
        {
            double edge, high, inverse;
        };

        Background modernSurfaces(Scheme out, ToneSearch &search, Ramp n, Style style, bool dark)
        {
            bool y = n.yellow(), v = style == Vibrant;
            auto f = factors(style, y, dark);
            double surface = dark ? 4 : y ? 99 : v ? 97 : 98;
            double edge = dark ? 18 : y ? 90 : v ? 85 : 87;
            double high = dark ? 12 : y ? 94 : v ? 90 : 92;
            double inverse = dark ? 98 : 4;
            out[Surface] = n.at(surface);
            out[SurfaceDim] = dark ? out[Surface] : n.at(edge, f.edge);
            out[SurfaceBright] = dark ? n.at(edge, f.edge) : out[Surface];
            out[SurfaceContainerLowest] = n.at(dark ? 0 : 100);
            out[SurfaceContainerLow] = n.at(dark ? 6 : y ? 98 : v ? 95 : 96, f.low);
            out[SurfaceContainer] = n.at(dark ? 9 : y ? 96 : v ? 92 : 94, f.normal);
            out[SurfaceContainerHigh] = n.at(high, f.high);
            out[SurfaceContainerHighest] = n.at(dark ? 15 : y ? 92 : v ? 88 : 90, f.highest);
            out[SurfaceVariant] = out[SurfaceContainerHighest];
            double initial = v ? search.highest(Ramp{n.hue, n.chroma * 1.1}) : edge;
            out[OnSurface] = n.at(ensureContrast(initial, edge, dark ? 11 : 9), f.text);
            out[OnSurfaceVariant] = n.at(foreground(edge, dark ? 6 : 4.5), f.text);
            out[Outline] = n.at(foreground(edge, 3), f.text);
            out[OutlineVariant] = n.at(foreground(edge, 1.5), f.text);
            out[InverseSurface] = n.at(inverse);
            out[InverseOnSurface] = n.at(foreground(inverse, 7));
            out[Shadow] = out[Scrim] = qRgb(0, 0, 0);
            return {edge, high, inverse};
        }

        double backgroundTone(double tone, double bg)
        {
            tone = ensureContrast(tone, bg, 4.5);
            return tone >= 57 ? max(65., tone) : min(49., tone);
        }

        struct AccentTones
        {
            double initial, dim, container, fixed;
        };

        void modernScheme(Scheme out, ToneSearch &search, const Ramps &r, Style style, bool dark)
        {
            auto bg = modernSurfaces(out, search, r.neutral, style, dark);
            auto accent = [&](ColorRole base, ColorRole dim, ColorRole fixed, Ramp ramp, AccentTones t) {
                double main = dark ? max(t.initial, t.container + 5) : min(t.initial, t.container - 5);
                main = backgroundTone(clamp(main, 0., 100.), bg.edge);
                out.accent(base, ramp, main, foreground(main, 6), t.container,
                           foreground(t.container, base == Error ? 4.5 : 6));
                out[dim] = ramp.at(backgroundTone(max(0., min(t.dim, main - 5)), bg.high));
                if (base != Error)
                {
                    double muted = t.fixed - 5;
                    out.accent(fixed, ramp, t.fixed, muted, foreground(muted, 7), foreground(muted, 4.5));
                }
            };
            auto p = r.primary, s = r.secondary, t = r.tertiary, e = r.error;
            double pm = search.highest(p), sm = search.highest(s), tm = search.highest(t), em = search.lowest(e);
            AccentTones primary, secondary, tertiary;
            // 固定色取当前色阶在浅色模式下的容器明度，深色模式也保留当前色度。
            switch (style)
            {
                case Neutral:
                    primary = {dark ? 80. : 40., 85, dark ? 30. : 90., 90};
                    secondary = {dark ? min(search.lowest(s), 98.) : sm, 85, dark ? 25. : 90., 90};
                    tertiary = {min(tm, dark ? 98. : 100.), tm, min(tm, dark ? 93. : 96.), min(tm, 96.)};
                    break;
                case TonalSpot:
                    primary = {dark ? 80. : pm, min(pm, 90.), dark ? clamp(search.lowest(p), 35., 93.) : min(pm, 90.),
                               min(pm, 90.)};
                    secondary = {dark ? 80. : sm, min(sm, 90.), dark ? 25. : 90., 90};
                    tertiary = {min(tm, dark ? 98. : 100.), min(tm, 90.), min(tm, dark ? 93. : 100.), tm};
                    break;
                case Expressive: {
                    double pf = clamp(pm, 78., p.cyan() ? 88. : 90.), sf = clamp(sm, 90., 95.),
                           tf = clamp(tm, 75., t.cyan() ? 88. : 100.);
                    primary = {min(pm, p.yellow() ? 25.
                                       : p.cyan() ? 88.
                                                  : 98.),
                               pm, dark ? clamp(pm, 30., 93.) : pf, pf};
                    secondary = {dark ? 80. : sm, min(sm, 90.), dark ? 15. : sf, sf};
                    tertiary = {min(tm, t.cyan() ? 88. : dark ? 98. : 100.), tm, dark ? min(tf, 93.) : tf, tf};
                    break;
                }
                case Vibrant: {
                    double pf = clamp(pm, 66., p.cyan() ? 88. : 93.), sf = clamp(sm, 84., 90.);
                    primary = {min(pm, p.cyan() ? 88. : 98.), pm, dark ? clamp(search.lowest(p), 66., 93.) : pf, pf};
                    secondary = {min(sm, dark ? 90. : 98.), min(sm, 90.), dark ? clamp(search.lowest(s), 30., 40.) : sf,
                                 sf};
                    tertiary = {min(tm, t.cyan() ? 88.
                                        : dark   ? 98.
                                                 : 100.),
                                tm, dark ? min(tm, 93.) : max(tm, 72.), max(tm, 72.)};
                    break;
                }
                default:
                    Q_UNREACHABLE();
            }
            accent(Primary, PrimaryDim, PrimaryFixed, p, primary);
            accent(Secondary, SecondaryDim, SecondaryFixed, s, secondary);
            accent(Tertiary, TertiaryDim, TertiaryFixed, t, tertiary);
            double errorMax = dark ? 0 : search.highest(e);
            accent(Error, ErrorDim, Last, e,
                   {dark ? min(em, 98.) : errorMax, em, dark ? clamp(em, 30., 93.) : min(errorMax, 90.), 0});
            out[InversePrimary] = p.at(ensureContrast(pm, bg.inverse, 6));
            out[SurfaceTint] = out[Primary];
        }
    } // namespace

    std::vector<QRgb> generateSchemes()
    {
        constexpr int hues = UiMetrics::ThemeColors::HueCount;
        std::vector<QRgb> table(Styles.size() * Specs.size() * hues * 2 * RoleCount);
        ToneSearch search;
        for (int hue = 0; hue < hues; ++hue)
        {
            Hct seed(hue, 60, 50);
            TemperatureCache temperature(seed);
            for (int i = 0; i < Styles.size(); ++i)
            {
                auto style = Style(i);
                auto classic = classicRamps(style, seed, temperature);
                for (Theme theme: {Theme::Light, Theme::Dark})
                {
                    bool dark = theme == Theme::Dark;
                    auto md3 = table.data() + offset(i, int(Spec::MD3), hue, theme);
                    auto m3e = table.data() + offset(i, int(Spec::M3E), hue, theme);
                    classicScheme({md3}, search, classic, style, dark, seed.get_tone());
                    if (style == TonalSpot || style == Neutral || style == Vibrant || style == Expressive)
                        modernScheme({m3e}, search, modernRamps(style, seed.get_hue(), dark), style, dark);
                    else
                        std::copy_n(md3, RoleCount, m3e);
                }
            }
        }
        return table;
    }
} // namespace PaletteInternal
