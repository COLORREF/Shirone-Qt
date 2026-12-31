#pragma once
#include "Core/Defs.h"

struct AnimeStatus
{
    QString label;
    UiMetrics::IconKind icon;
    ColorRole background, foreground;
};

// 筛选按钮与卡片共用状态文案和图标，地址栏始终使用原始状态键。
inline AnimeStatus animeStatus(const QString &key)
{
    using Icon = UiMetrics::IconKind;
    using Role = ColorRole;
    if (key == "watching")
        return {QObject::tr("在看"), Icon::Play, Role::PrimaryContainer, Role::OnPrimaryContainer};
    if (key == "completed")
        return {QObject::tr("看完"), Icon::Check, Role::TertiaryContainer, Role::OnTertiaryContainer};
    if (key == "planned")
        return {QObject::tr("想看"), Icon::Bookmark, Role::SecondaryContainer, Role::OnSecondaryContainer};
    if (key == "onHold")
        return {QObject::tr("搁置"), Icon::Pause, Role::SurfaceContainerHighest, Role::OnSurfaceVariant};
    return {QObject::tr("弃番"), Icon::Close, Role::ErrorContainer, Role::OnErrorContainer};
}
