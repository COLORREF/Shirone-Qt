#pragma once
#include "Core/Defs.h"
#ifdef Q_OS_WASM
#include <emscripten/val.h>
#else
#include <QPointingDevice>
#endif

namespace Interaction
{
    // 触控设备可能使用桌面布局，鼠标也可以操作窄窗口。按主输入设备决定热区。
    inline bool coarsePointer()
    {
#ifdef Q_OS_WASM
        static const bool coarse = emscripten::val::global("window")
                                       .call<emscripten::val>("matchMedia", std::string("(pointer: coarse)"))["matches"]
                                       .as<bool>();
        return coarse;
#else
        return QPointingDevice::primaryPointingDevice()->type() == QInputDevice::DeviceType::TouchScreen;
#endif
    }

    template <typename T> inline T target(T size)
    {
        return coarsePointer() ? qMax(size, T(UiMetrics::Touch::MinimumTarget)) : size;
    }
} // namespace Interaction
