//
// Created by TX on 2026/6/25.
//

#ifndef SHIRONE_QT_DEFS_H
#define SHIRONE_QT_DEFS_H

#include <QObject>

enum class Theme
{
    Light,
    Dark
};

enum class ColorGroups
{
    Default, // 默认配色方案：采用 Shirone 配置的默认色相
    Custom   // 自定义配色方案：由用户指定色相（0~359°），亮度和饱和度保持默认
};

enum class Direction
{
    Up,
    Down,
    Left,
    Right
};

// Material roles and application aliases registered in ColorProfile.json.
namespace ColorRoles
{
    Q_NAMESPACE

    enum class ColorRole
    {
        Primary,
        OnPrimary,
        PrimaryContainer,
        OnPrimaryContainer,
        InversePrimary,
        PrimaryFixed,
        PrimaryFixedDim,
        OnPrimaryFixed,
        OnPrimaryFixedVariant,
        Secondary,
        OnSecondary,
        SecondaryContainer,
        OnSecondaryContainer,
        SecondaryFixed,
        SecondaryFixedDim,
        OnSecondaryFixed,
        OnSecondaryFixedVariant,
        Tertiary,
        OnTertiary,
        TertiaryContainer,
        OnTertiaryContainer,
        TertiaryFixed,
        TertiaryFixedDim,
        OnTertiaryFixed,
        OnTertiaryFixedVariant,
        Error,
        OnError,
        ErrorContainer,
        OnErrorContainer,
        Surface,
        SurfaceDim,
        SurfaceBright,
        SurfaceContainerLowest,
        SurfaceContainerLow,
        SurfaceContainer,
        SurfaceContainerHigh,
        SurfaceContainerHighest,
        OnSurface,
        SurfaceVariant,
        OnSurfaceVariant,
        Outline,
        OutlineVariant,
        InverseSurface,
        InverseOnSurface,
        Shadow,
        Scrim,
        SurfaceTint,
        PrimaryDim,
        SecondaryDim,
        TertiaryDim,
        ErrorDim,
        PageBg,
        CardBg,
        FloatPanelBg,
        DeepText,
        TitleActive,
        BtnContent,
        BtnRegularBg,
        BtnRegularBgHover,
        BtnRegularBgActive,
        BtnPlainBgHover,
        BtnPlainBgActive,
        BtnCardBgHover,
        BtnCardBgActive,
        LineDivider,
        LineColor,
        ContentMeta,
        SelectionBg,
        LinkUnderline,
        CardBgTransparent,
        ScrollbarBg,
        BannerText,
        BannerShadow,

        Last
    };

    Q_ENUM_NS(ColorRole)
} // namespace ColorRoles

using ColorRoles::ColorRole;

// 配置枚举成员由 run/server/generate_config_catalog.py 更新。
namespace ResourcePath::Server
{
    Q_NAMESPACE

    enum class ConfigId
    {
        announcement,
        banner,
        calendar,
        categories,
        fonts,
        home_text,
        music,
        posts,
        profile,
        series,
        stats,
        tags,
    };

    Q_ENUM_NS(ConfigId)
} // namespace ResourcePath::Server

#endif // SHIRONE_QT_DEFS_H
