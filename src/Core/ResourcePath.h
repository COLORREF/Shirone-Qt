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
// 固定路径与配置枚举见 Defs.h，此处负责构造资源地址。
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
        return QString::fromLatin1(ResourceDefaults::PreviewUrl);
    }
#endif

    // 相对路径统一经 QUrl::resolved 拼接：避免手工字符串拼接漏掉斜杠
    inline QUrl resolveServerUrl(const QString &path)
    {
        return QUrl(serverBase()).resolved(QUrl(path));
    }
} // namespace ResourcePath

#endif // SHIRONE_QT_RESOURCEPATH_H
