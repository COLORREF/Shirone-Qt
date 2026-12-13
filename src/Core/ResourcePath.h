//
// Created by TX on 2026/6/25.
//

#ifndef SHIRONE_QT_RESOURCEPATH_H
#define SHIRONE_QT_RESOURCEPATH_H

#include "Defs.h"
#include <QMetaEnum>
#include <QString>
#include <QUrl>

#ifdef Q_OS_WASM
#include <emscripten/val.h>
#include <string>
#endif

// ============================================================
// 资源路径统一声明
//
// 静态资源与本地 qrc 资源路径均集中在此一处维护，
// 配置清单由脚本生成，其他资源路径在此维护，无需在业务代码中搜索硬编码字符串。
// ============================================================

namespace ResourcePath
{
    // ─────────────────────────────────────────────
    // 站点相对路径（WASM 保留页面所在目录，支持 GitHub Pages 项目子路径）
    // ─────────────────────────────────────────────
    namespace Server
    {
        inline QString configPath(ConfigId id)
        {
            const auto meta = QMetaEnum::fromType<ConfigId>();
            return QStringLiteral("config/") + QString::fromLatin1(meta.valueToKey(static_cast<int>(id))) +
                   QStringLiteral(".json");
        }
    } // namespace Server

    // ─────────────────────────────────────────────
    // 本地 Qt 资源（qrc 编译嵌入，通过 :/ 前缀访问）
    // ─────────────────────────────────────────────
    namespace Local
    {
        // 内置动态 SVG 波浪（原始 CSS 提取版用于兼容性测试）。
        inline constexpr auto BannerWave = ":/waves/shirone.svg";
        inline constexpr auto BannerWaveCompact = ":/waves/shirone-compact.svg";
        inline constexpr auto BannerWaveCss = ":/waves/shirone-css.svg";

        // 调色板 JSON 配置
        inline constexpr auto ColorProfile = ":/Profiles/Palette/ColorProfile.json";
        inline constexpr auto ShironeSchemes = ":/Profiles/Palette/ShironeSchemes.json";
    } // namespace Local

    // ─────────────────────────────────────────────
    // 平台基地址
    // ─────────────────────────────────────────────
#ifdef Q_OS_WASM
    inline QString serverBase()
    {
        const auto base = emscripten::val::global("document")["baseURI"].as<std::string>();
        return QUrl(QString::fromStdString(base)).resolved(QUrl(QStringLiteral("."))).toString();
    }
#else
    inline QString serverBase()
    {
        return QStringLiteral("http://localhost:8000/");
    }
#endif

    // 相对路径统一经 QUrl::resolved 拼接：避免手工字符串拼接漏掉斜杠
    inline QUrl resolveServerUrl(const QString &path)
    {
        return QUrl(serverBase()).resolved(QUrl(path));
    }
} // namespace ResourcePath

#endif // SHIRONE_QT_RESOURCEPATH_H
