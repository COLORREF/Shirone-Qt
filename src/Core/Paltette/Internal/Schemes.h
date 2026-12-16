#pragma once

#include "Core/Defs.h"
#include <QStringList>
#include <vector>

namespace PaletteInternal
{
    enum class Style
    {
        TonalSpot,
        Vibrant,
        Content,
        Expressive,
        Rainbow,
        FruitSalad,
        Monochrome,
        Neutral,
        Fidelity
    };
    enum class Spec
    {
        MD3,
        M3E
    };

    inline const QStringList Styles = {"tonalSpot",  "vibrant",    "content", "expressive", "rainbow",
                                       "fruitSalad", "monochrome", "neutral", "fidelity"};
    inline const QStringList Specs = {"2021", "2025"};
    inline constexpr int RoleCount = int(ColorRole::PageBg);

    constexpr int offset(int style, int spec, int hue, Theme theme)
    {
        constexpr int hues = UiMetrics::ThemeColors::HueCount;
        return (((style * 2 + spec) * hues + (hue % hues + hues) % hues) * 2 + int(theme == Theme::Dark)) * RoleCount;
    }

    std::vector<QRgb> generateSchemes();
} // namespace PaletteInternal
