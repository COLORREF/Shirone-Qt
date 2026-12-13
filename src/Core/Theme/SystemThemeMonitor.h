#ifndef SHIRONE_QT_SYSTEMTHEMEMONITOR_H
#define SHIRONE_QT_SYSTEMTHEMEMONITOR_H

#include <QObject>
#include "Core/Defs.h"

#ifdef Q_OS_WIN
#include <QColor>
#include <QMap>
#include <QThread>
#include <Windows.h>
#include <array>

#endif

// ── 系统主题监听器 ──
//     WASM:  基于 matchMedia('prefers-color-scheme: dark') 事件，无需线程
//     Win:   基于注册表 RegNotifyChangeKeyValue + QThread 阻塞等待
class SystemThemeMonitor final :
#ifdef Q_OS_WIN
    public QThread
#elif defined(__EMSCRIPTEN__)
    public QObject
#endif
{
    Q_OBJECT

    explicit SystemThemeMonitor(QObject *parent = nullptr);

public:
    static SystemThemeMonitor &monitor();

    [[nodiscard]] static Theme SystemTheme();

    void start();

    void stop();

signals:
    void systemThemeChanged(Theme theme);

#ifdef Q_OS_WIN
    void systemAccentColorsChanged(QMap<SysAccentPalette, QColor> colors);

protected:
    void run() override;

private:
    std::array<HKEY, 2> _regs{};           // 注册表项句柄
    std::array<HANDLE, 3> _hEvent_array{}; // 事件对象数组

#elif defined(__EMSCRIPTEN__)
public:
    // JS → C++ 桥接入口，仅由 _onSystemThemeChange 回调调用
    void onJsThemeChange(bool isDark);

private:
    bool _listening = false;
#endif
};

#endif // SHIRONE_QT_SYSTEMTHEMEMONITOR_H
